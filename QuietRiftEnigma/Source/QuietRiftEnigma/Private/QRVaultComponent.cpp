#include "QRVaultComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/HitResult.h"
#include "Engine/World.h"
#include "DrawDebugHelpers.h"

UQRVaultComponent::UQRVaultComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UQRVaultComponent::BeginPlay()
{
	Super::BeginPlay();
	OwnerCharacter = Cast<ACharacter>(GetOwner());
}

bool UQRVaultComponent::IsOnCooldown() const
{
	const UWorld* W = GetWorld();
	if (!W) return false;
	return (W->GetTimeSeconds() - LastVaultTimeSeconds) < VaultCooldown;
}

bool UQRVaultComponent::TryVault()
{
	if (!OwnerCharacter || IsOnCooldown()) return false;

	UCharacterMovementComponent* Move = OwnerCharacter->GetCharacterMovement();
	if (!Move) return false;

	// Falling/swimming/flying — don't vault.
	if (Move->IsFalling() || Move->IsSwimming() || Move->IsFlying()) return false;

	if (bBlockWhileSprinting)
	{
		const FBoolProperty* Prop = FindFProperty<FBoolProperty>(OwnerCharacter->GetClass(), TEXT("bIsSprinting"));
		if (Prop && Prop->GetPropertyValue_InContainer(OwnerCharacter)) return false;
	}

	FVector LandSpot;
	float ObstacleHeight = 0.0f;
	float FaceDistance = 0.0f;
	if (!DetectVault(LandSpot, ObstacleHeight, FaceDistance)) return false;

	// Up speed: enough to put the feet ~25 cm over the top at the apex.
	// The flat 480 cm/s used before peaks at ~118 cm, so 118-140 cm
	// obstacles were accepted and then face-planted. VaultLaunchUp stays
	// the floor so low vaults keep their old feel.
	const float G = FMath::Max(1.0f, FMath::Abs(Move->GetGravityZ()));
	const float NeededUp = FMath::Sqrt(2.0f * G * (ObstacleHeight + 25.0f));
	const float Vz = FMath::Clamp(NeededUp, VaultLaunchUp, 1200.0f);

	// Forward speed: arrive at the face only once the feet are above the
	// top (+5 cm). Time to rise h+5 at Vz under gravity G is
	// t = (Vz - sqrt(Vz^2 - 2G(h+5))) / G. A flat 420 cm/s reached the
	// face in ~0.13 s, ~55 cm up, so tall obstacles were hit square on.
	const float Disc = FMath::Max(0.0f, Vz * Vz - 2.0f * G * (ObstacleHeight + 5.0f));
	const float RiseTime = FMath::Max(0.05f, (Vz - FMath::Sqrt(Disc)) / G);
	const float Vxy = FMath::Clamp(FaceDistance / RiseTime, FMath::Min(120.0f, VaultLaunchForward), VaultLaunchForward);

	const FVector Forward = OwnerCharacter->GetActorForwardVector();
	const FVector LaunchVel = Forward * Vxy + FVector(0, 0, Vz);
	OwnerCharacter->LaunchCharacter(LaunchVel, /*bXYOverride*/ true, /*bZOverride*/ true);

	LastVaultTimeSeconds = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0f;
	OnVaultStarted.Broadcast();
	return true;
}

bool UQRVaultComponent::DetectVault(FVector& OutLandSpot, float& OutObstacleHeight, float& OutFaceDistance) const
{
	UWorld* World = GetWorld();
	if (!World || !OwnerCharacter) return false;

	const UCapsuleComponent* Capsule = OwnerCharacter->GetCapsuleComponent();
	if (!Capsule) return false;

	const float HalfHeight = Capsule->GetScaledCapsuleHalfHeight();
	const float Radius     = Capsule->GetScaledCapsuleRadius();
	const FVector ActorLoc = OwnerCharacter->GetActorLocation();
	// Feet Z = actor center - half height (since capsule center is actor location).
	const float FeetZ      = ActorLoc.Z - HalfHeight;
	const FVector Forward  = OwnerCharacter->GetActorForwardVector();

	FCollisionQueryParams Params(SCENE_QUERY_STAT(QRVaultDetect), false);
	Params.AddIgnoredActor(OwnerCharacter);

	// ── Step 1: forward traces at chest height and just above step height ──
	// The chest trace starts at the capsule centre (~88 cm up), so on its
	// own it never saw anything lower -- crates, sandbags, low walls. The
	// low trace sits just above MaxStepHeight: anything under that the
	// movement component simply walks up, so Space there should jump.
	const UCharacterMovementComponent* Move = OwnerCharacter->GetCharacterMovement();
	const float StepH = Move ? Move->MaxStepHeight : 45.0f;
	const float LowZ  = FeetZ + FMath::Max(StepH, VaultMinObstacleHeight) + 5.0f;

	const FVector ChestStart = ActorLoc; // capsule center ≈ chest
	const FVector ChestEnd   = ChestStart + Forward * VaultForwardReach;
	const FVector LowStart(ActorLoc.X, ActorLoc.Y, FMath::Min(LowZ, ActorLoc.Z));
	const FVector LowEnd     = LowStart + Forward * VaultForwardReach;

	FHitResult ChestHit, LowHit;
	const bool bHitChest = World->LineTraceSingleByChannel(
		ChestHit, ChestStart, ChestEnd, ECC_Visibility, Params);
	const bool bHitLow = World->LineTraceSingleByChannel(
		LowHit, LowStart, LowEnd, ECC_Visibility, Params);

	if (bDrawDebug)
	{
		DrawDebugLine(World, ChestStart, ChestEnd,
			bHitChest ? FColor::Red : FColor::Green, false, 1.5f, 0, 1.0f);
		DrawDebugLine(World, LowStart, LowEnd,
			bHitLow ? FColor::Red : FColor::Green, false, 1.5f, 0, 1.0f);
	}
	if (!bHitChest && !bHitLow) return false;

	// Nearer face wins.
	const FHitResult& FaceHit = (bHitChest && (!bHitLow || ChestHit.Distance <= LowHit.Distance))
		? ChestHit : LowHit;
	// A walkable slope isn't a vault face -- the low trace would otherwise
	// turn Space on a steep hillside into a vault.
	if (Move && FaceHit.ImpactNormal.Z >= Move->GetWalkableFloorZ()) return false;

	// ── Step 2: trace down from above the hit to find obstacle top ──
	const FVector HitPoint = FaceHit.ImpactPoint;
	// Push the start just past the face so we hit the TOP not the front.
	// Step into the face along its normal (not the view direction, which
	// is oblique on an angled approach) and only by a few cm: the old
	// radius+4 (~38 cm) offset overshot any fence or wall thinner than
	// that, hit the ground behind it, and rejected the vault.
	FVector IntoFace = -FVector(FaceHit.ImpactNormal.X, FaceHit.ImpactNormal.Y, 0.0f);
	if (!IntoFace.Normalize()) IntoFace = Forward;
	const FVector OverheadStart(
		HitPoint.X + IntoFace.X * 4.0f,
		HitPoint.Y + IntoFace.Y * 4.0f,
		FeetZ + VaultMaxObstacleHeight + 10.0f);
	const FVector OverheadEnd(OverheadStart.X, OverheadStart.Y, FeetZ);

	FHitResult TopHit;
	const bool bHitTop = World->LineTraceSingleByChannel(
		TopHit, OverheadStart, OverheadEnd, ECC_Visibility, Params);

	if (bDrawDebug)
	{
		DrawDebugLine(World, OverheadStart, OverheadEnd,
			bHitTop ? FColor::Yellow : FColor::Magenta, false, 1.5f, 0, 1.0f);
	}
	if (!bHitTop) return false; // open void past the wall — too tall to vault

	const float ObstacleHeight = TopHit.ImpactPoint.Z - FeetZ;
	if (ObstacleHeight < VaultMinObstacleHeight) return false;
	if (ObstacleHeight > VaultMaxObstacleHeight) return false;

	// ── Step 3: capsule sweep at landing spot to confirm we fit ──────
	const FVector LandSpot(
		TopHit.ImpactPoint.X + Forward.X * VaultLandOffsetForward,
		TopHit.ImpactPoint.Y + Forward.Y * VaultLandOffsetForward,
		TopHit.ImpactPoint.Z + HalfHeight + 2.0f);

	FCollisionShape CapShape = FCollisionShape::MakeCapsule(Radius, HalfHeight);
	FHitResult ClearHit;
	const bool bBlocked = World->SweepSingleByChannel(
		ClearHit, LandSpot, LandSpot + FVector(0, 0, 1), FQuat::Identity,
		ECC_Visibility, CapShape, Params);

	if (bDrawDebug)
	{
		DrawDebugCapsule(World, LandSpot, HalfHeight, Radius, FQuat::Identity,
			bBlocked ? FColor::Red : FColor::Green, false, 1.5f, 0, 1.0f);
	}
	if (bBlocked) return false;

	// Also need a bit of vertical clearance above the obstacle top.
	if (VaultRequiredClearance > 0.0f)
	{
		const FVector ClearStart(TopHit.ImpactPoint.X, TopHit.ImpactPoint.Y,
			TopHit.ImpactPoint.Z + 2.0f);
		const FVector ClearEnd(ClearStart.X, ClearStart.Y, ClearStart.Z + VaultRequiredClearance);
		FHitResult OverheadObstruction;
		if (World->LineTraceSingleByChannel(OverheadObstruction, ClearStart, ClearEnd,
			ECC_Visibility, Params))
		{
			return false;
		}
	}

	OutLandSpot = LandSpot;
	OutObstacleHeight = ObstacleHeight;
	// The traces start at the capsule centre, so the gap the capsule has
	// to close is the hit distance minus its radius.
	OutFaceDistance = FMath::Max(0.0f, FaceHit.Distance - Radius);
	return true;
}
