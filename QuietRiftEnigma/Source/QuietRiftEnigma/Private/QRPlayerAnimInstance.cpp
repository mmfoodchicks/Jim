#include "QRPlayerAnimInstance.h"
#include "QRCharacter.h"
#include "QRSurvivalComponent.h"
#include "QRWeaponComponent.h"
#include "QRFPViewComponent.h"
#include "QRItemDefinition.h"
#include "QRItemInstance.h"
#include "QRInventoryComponent.h"
#include "GameFramework/CharacterMovementComponent.h"

void UQRPlayerAnimInstance::NativeInitializeAnimation()
{
	Super::NativeInitializeAnimation();
	OwnerCharacter = Cast<AQRCharacter>(TryGetPawnOwner());
}

void UQRPlayerAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
	Super::NativeUpdateAnimation(DeltaSeconds);

	if (!OwnerCharacter)
	{
		OwnerCharacter = Cast<AQRCharacter>(TryGetPawnOwner());
		if (!OwnerCharacter) return;
	}

	if (!CachedWeapon) CachedWeapon = OwnerCharacter->FindComponentByClass<UQRWeaponComponent>();
	if (!CachedView)   CachedView   = OwnerCharacter->FindComponentByClass<UQRFPViewComponent>();

	// Locomotion ─────────────────────────────────
	FVector Vel = OwnerCharacter->GetVelocity();
	Vel.Z = 0.0f;
	Speed = Vel.Size();

	// Direction = signed angle (degrees, -180..180) from the facing to the
	// velocity: 0 forward, +90 strafe right, -90 strafe left, ±180 back.
	// Same convention as the engine's CalculateDirection (which lives in
	// AnimGraphRuntime -- not a module dependency here). The old
	// dot*sign(cross) value was 0 for both pure strafes and -1 for
	// backward-right, so a strafe blend space couldn't tell them apart.
	const FRotator Facing = OwnerCharacter->GetActorRotation();
	const FVector  Forward = FRotationMatrix(Facing).GetUnitAxis(EAxis::X);
	const FVector  Right   = FRotationMatrix(Facing).GetUnitAxis(EAxis::Y);
	const FVector  VelDir  = Vel.GetSafeNormal();
	Direction = (Speed > 1.0f)
		? FMath::RadiansToDegrees(FMath::Atan2(FVector::DotProduct(Right, VelDir), FVector::DotProduct(Forward, VelDir)))
		: 0.0f;

	if (UCharacterMovementComponent* CMC = OwnerCharacter->GetCharacterMovement())
	{
		bIsFalling  = CMC->IsFalling();
		bIsCrouched = CMC->IsCrouching();
	}
	bIsSprinting = OwnerCharacter->bIsSprinting;

	// Combat ─────────────────────────────────────
	if (CachedWeapon)
	{
		bIsReloading = (CachedWeapon->WeaponState == EQRWeaponState::Reloading);
		bIsJammed    = CachedWeapon->bIsJammed;
	}
	else
	{
		bIsReloading = false;
		bIsJammed    = false;
	}

	bIsAiming = CachedView ? CachedView->IsADS() : false;

	// WeaponAlpha — 1 if the player is actually holding a ranged weapon.
	WeaponAlpha = 0.0f;
	if (OwnerCharacter->Inventory && OwnerCharacter->Inventory->HandSlot)
	{
		const UQRItemInstance*  Held = OwnerCharacter->Inventory->HandSlot;
		const UQRItemDefinition* Def = Held ? Held->Definition : nullptr;
		if (Def && Def->Category == EQRItemCategory::Weapon)
		{
			WeaponAlpha = 1.0f;
		}
	}

	// Survival ───────────────────────────────────
	if (UQRSurvivalComponent* Surv = OwnerCharacter->Survival)
	{
		bIsDead   = Surv->bIsDead;
		HealthPct = (Surv->MaxHealth > 0.0f) ? FMath::Clamp(Surv->Health / Surv->MaxHealth, 0.0f, 1.0f) : 0.0f;
	}

	// View ───────────────────────────────────────
	LeanAlpha = CachedView ? CachedView->GetCurrentLean() : 0.0f;
}
