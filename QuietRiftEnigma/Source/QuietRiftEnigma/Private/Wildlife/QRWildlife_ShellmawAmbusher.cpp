#include "Wildlife/QRWildlife_ShellmawAmbusher.h"
#include "Net/UnrealNetwork.h"
#include "Engine/World.h"
#include "GameFramework/Controller.h"
#include "Kismet/GameplayStatics.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "TimerManager.h"

AQRWildlife_ShellmawAmbusher::AQRWildlife_ShellmawAmbusher()
{
	SpeciesId          = FName("PRD_SHELLMAW_AMBUSHER");
	SpeciesDisplayName = FText::FromString("Shellmaw Ambusher");
	BehaviorRole       = EQRWildlifeBehaviorRole::Predator;
	MaxHealth          = 380.0f;
	MassKg             = 700.0f;
	MoveSpeedWalk      = 120.0f;
	MoveSpeedFlee      = 200.0f;
	ThreatDetectionRadius = BuriedDetectionRadius;
	NoiseFactor        = 0.05f;

	// Real-world size + attack tuning (burrowing armoured ambusher)
	BodyLengthMeters   = 3.6f;
	BodyHeightMeters   = 1.7f;
	AttackDamage       = 38.0f;
	bArmoredHead       = true;   // armoured shell -- weak spot is the underside

	DeathDrops.Add({ FName("FOD_SHELLMAW_MEAT"),   3, 5, 1.0f });
	DeathDrops.Add({ FName("MAT_SHELLMAW_PLATE"),   2, 3, 0.9f });
	DeathDrops.Add({ FName("MAT_MINERAL_CRUST"),    2, 4, 0.7f });
}

void AQRWildlife_ShellmawAmbusher::Emerge()
{
	if (!bIsBuried) return;
	bIsBuried = false;
	SurfacedAt = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.;
	ThreatDetectionRadius = SurfacedDetectionRadius;
	ShowBuried(false);
}

void AQRWildlife_ShellmawAmbusher::Rebury()
{
	if (bIsBuried) return;
	bIsBuried = true;
	ThreatDetectionRadius = BuriedDetectionRadius;
	ShowBuried(true);
}

void AQRWildlife_ShellmawAmbusher::OnRep_Buried()
{
	ShowBuried(bIsBuried);
}

void AQRWildlife_ShellmawAmbusher::BeginPlay()
{
	Super::BeginPlay();
	// The body is sized now; a guest may have had the flag before that.
	ShowBuried(bIsBuried);
}

void AQRWildlife_ShellmawAmbusher::OnDied_Implementation(AActor* Killer)
{
	// A body left under the ground could not be found or butchered.
	Emerge();
	SinkBody(0.0f);
	Super::OnDied_Implementation(Killer);
}

void AQRWildlife_ShellmawAmbusher::SinkBody(float Share, float Seconds)
{
	const USkeletalMeshComponent* Body = GetMesh();
	if (!Body || !GetWorld() || !HasActorBegunPlay()) return;
	if (!bSurfaceKnown)
	{
		// First call, straight after sizing: this is how it stands. Nobody
		// is to see it sink on the spot where it appears.
		bSurfaceKnown = true;
		SurfaceBody = Body->GetRelativeLocation();
		SurfaceTurn = Body->GetRelativeRotation();
		Seconds = 0.0f;
	}
	SinkToCm = BodyHeightMeters * 100.0f * FMath::Clamp(Share, 0.0f, 1.0f);
	const float Way = FMath::Abs(SinkToCm - SunkCm);
	if (Seconds > 0.0f && Way >= 1.0f)
	{
		SinkRateCm = Way / Seconds;
		GetWorldTimerManager().SetTimer(SinkTimer, this, &AQRWildlife_ShellmawAmbusher::StepSink, 1.0f / 60.0f, true);
		return;
	}
	GetWorldTimerManager().ClearTimer(SinkTimer);
	SunkCm = SinkToCm;
	PlaceSunk();
}

void AQRWildlife_ShellmawAmbusher::StepSink()
{
	SunkCm = FMath::FInterpConstantTo(SunkCm, SinkToCm, 1.0f / 60.0f, SinkRateCm);
	if (FMath::Abs(SunkCm - SinkToCm) < 0.1f)
	{
		SunkCm = SinkToCm;
		GetWorldTimerManager().ClearTimer(SinkTimer);
	}
	PlaceSunk();
}

void AQRWildlife_ShellmawAmbusher::PlaceSunk()
{
	if (USkeletalMeshComponent* Body = GetMesh())
	{
		const FVector At = SurfaceBody - FVector(0.0, 0.0, double(SunkCm));
		Body->SetRelativeLocation(At);
		// A guest's movement smoothing writes the cached offset back every
		// frame, so without this the body stood on the surface there.
		CacheInitialMeshOffset(At, SurfaceTurn);
	}
	// By the difference: a dead placeholder body has been toppled by now.
	if (FallbackMesh) FallbackMesh->AddRelativeLocation(FVector(0.0, 0.0, double(HullSunkCm - SunkCm)));
	HullSunkCm = SunkCm;
}

void AQRWildlife_ShellmawAmbusher::TriggerMawSnap(AActor* Target)
{
	if (!Target) return;
	UGameplayStatics::ApplyDamage(Target, MawSnapDamage, GetController(), this, nullptr);
	// Grab/bleed loop handled by BT task or Blueprint event
}

void AQRWildlife_ShellmawAmbusher::OnThreatDetected_Implementation(AActor* Threat)
{
	// Herd alerts can report threats far outside snap reach — a buried
	// ambusher stays hidden for those instead of surfacing and landing
	// an any-range maw snap.
	const bool bInSnapRange = Threat &&
		FVector::Dist(Threat->GetActorLocation(), GetActorLocation()) <= BuriedDetectionRadius * 2.0f;
	if (bIsBuried)
	{
		if (!bInSnapRange || (GetController() && !GetController()->LineOfSightTo(Threat))) return;
		const FVector Facing = (Threat->GetActorLocation()-GetActorLocation()).GetSafeNormal2D();
		if (!Facing.IsNearlyZero()) SetActorRotation(Facing.Rotation());
		Emerge();
		TriggerMawSnap(Threat);
	}
	SetAIState(EQRWildlifeAIState::Attacking);
}

void AQRWildlife_ShellmawAmbusher::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AQRWildlife_ShellmawAmbusher, bIsBuried);
}
