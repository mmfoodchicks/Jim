// AQRCharacter: held-item pose, the hotbar swap visual, the tool swing and
// harvest yield granting (2026-12-18). Split from QRCharacter.cpp to keep
// that file navigable; these are ordinary AQRCharacter members.

#include "QRCharacter.h"
#include "Prologue/QRAssessmentTarget.h"
#include "QRAimRules.h"
#include "QRArmoryIds.h"
#include "QRFPViewComponent.h"
#include "QRHotbarComponent.h"
#include "QRInventoryComponent.h"
#include "QRItemInstance.h"
#include "QRItemDefinition.h"
#include "QRItemCatalog.h"
#include "QRHarvestableBase.h"
#include "QRHarvestRules.h"
#include "QRMineralNode.h"
#include "QRWorkTools.h"
#include "QRGameplayTags.h"
#include "QRWeaponComponent.h"
#include "QRCombatRules.h"
#include "QRSurvivalComponent.h"
#include "QRNPCActor.h"
#include "QRRaidPartyAI.h"
#include "QRBuildModeComponent.h"
#include "QRWildlifeBase.h"
#include "QRWildlifeAIController.h"
#include "QRWorldItem.h"
#include "QRUISound.h"
#include "QRMeshFacing.h"
#include "QRMountHusbandryComponent.h"
#include "QRDragSled.h"
#include "Camera/CameraComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Engine/World.h"
#include "GameFramework/DamageType.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"

namespace QRToolSwingDetail
{
	// Client_ToolSwingResult kinds.
	enum EKind : uint8
	{
		SwingMiss = 0,
		SwingProgress,    // contact, work added, nothing yet
		SwingYield,       // a charge came off
		SwingFelled,      // the tree came down
		SwingWrongTool,
		SwingDepleted,
		SwingCreature,
		SwingSolid,       // a wall, the ground, a rock with nothing to take
		SwingBroken,
	};

	// Multicast_ToolSwingImpact surface codes for "flesh" and for a swing
	// that met nothing.
	constexpr uint8 SurfaceCreature = 255;
	constexpr uint8 SurfaceAir      = 254;

	USoundBase* WhooshCue()
	{
		// Unrooted, so weak: reloaded if collected, and one failed load
		// (pack not installed) is not retried.
		static TWeakObjectPtr<USoundBase> Cached;
		static bool bMissing = false;
		if (!Cached.IsValid() && !bMissing)
		{
			USoundBase* Loaded = LoadObject<USoundBase>(nullptr,
				TEXT("/Game/Free_Sounds_Pack/cue/Whoosh_1-1_Cue.Whoosh_1-1_Cue"), nullptr, LOAD_NoWarn | LOAD_Quiet);
			Cached = Loaded;
			bMissing = (Loaded == nullptr);
		}
		return Cached.Get();
	}

	float Smooth(float X)
	{
		X = FMath::Clamp(X, 0.0f, 1.0f);
		return X * X * (3.0f - 2.0f * X);
	}
}

// ── Swap state + menu guard ─────────────────────────────────────

bool AQRCharacter::IsToolSwapping() const
{
	return Hotbar && Hotbar->IsSwapping();
}

bool AQRCharacter::IsMenuBlockingHotbar() const
{
	if (GetTopOpenModal()) return true;
	// Menus the modal list doesn't track (death screen, a Blueprint menu)
	// still turn the cursor on: no hotbar switching while it is up.
	const APlayerController* PC = Cast<APlayerController>(GetController());
	return PC && PC->bShowMouseCursor;
}

void AQRCharacter::HandleStowedWithoutRoom(UQRItemInstance* Item)
{
	if (!IsLocallyControlled() || !Item || !Item->Definition) return;
	const FText Name = Item->Definition->DisplayName.IsEmpty()
		? FText::FromName(Item->Definition->ItemId) : Item->Definition->DisplayName;
	NotifyHUD(FText::Format(NSLOCTEXT("QR", "StowNoRoom",
		"No room to stow the {0}. It is still with you, under Needs space in the inventory (I)."), Name));
}

// ── Held pose ───────────────────────────────────────────────────

bool AQRCharacter::SwingPose(float T, FVector& OutLoc, FRotator& OutRot) const
{
	OutLoc = FVector::ZeroVector;
	OutRot = FRotator::ZeroRotator;
	const float Cycle   = FMath::Max(SwingCycleSeconds, 0.2f);
	const float Contact = FMath::Clamp(SwingContactSeconds, 0.1f, Cycle - 0.05f);
	if (T < 0.0f || T >= Cycle) return false;

	// Wind up (raise and cock back), strike down to full reach exactly at
	// contact, then recover to rest. Camera-local: +X fwd, +Y right, +Z up.
	const FVector  UpLoc(-6.0f, 4.0f, 10.0f);
	const FRotator UpRot(32.0f, 10.0f, -12.0f);
	const FVector  HitLoc(16.0f, -7.0f, -15.0f);
	const FRotator HitRot(-52.0f, -14.0f, 10.0f);
	const float StrikeStart = FMath::Max(Contact - 0.1f, 0.05f);
	if (T < StrikeStart)
	{
		const float E = QRToolSwingDetail::Smooth(T / StrikeStart);
		OutLoc = UpLoc * E;
		OutRot = UpRot * E;
	}
	else if (T < Contact)
	{
		const float U = (T - StrikeStart) / FMath::Max(Contact - StrikeStart, 0.01f);
		const float E = U * U;   // accelerating into the blow
		OutLoc = FMath::Lerp(UpLoc, HitLoc, E);
		OutRot = FMath::Lerp(UpRot, HitRot, E);
	}
	else
	{
		const float E = QRToolSwingDetail::Smooth((T - Contact) / FMath::Max(Cycle - Contact, 0.05f));
		OutLoc = FMath::Lerp(HitLoc, FVector::ZeroVector, E);
		OutRot = FMath::Lerp(HitRot, FRotator::ZeroRotator, E);
	}
	return true;
}

// ── Aiming ──────────────────────────────────────────────────────

void AQRCharacter::PickAimHold(const UQRItemDefinition* Def, const UStaticMesh* HeldModel)
{
	bHeldHasAim = false;
	bHeldAimSights = false;
	// Only something you shoot brings the view closer.
	HeldAimZoom = (Def && Def->Category == EQRItemCategory::Weapon && Weapon && Weapon->UsesAmmo()) ? 0.0f : 1.0f;
	HeldAimAnchor = HeldHandAnchor;
	HeldAimTurn = HeldHandRotation;
	// Only real-size models have sights where the numbers say they are.
	if (!Def || !HeldModel || !bHeldUsesGripSocket || Def->Category != EQRItemCategory::Weapon) return;

	const std::string Id = QRRuleId(Def->ItemId);
	QRAimRules::FHold Hold;
	QRAimRules::FSight Sight;
	bool bSights = QRAimRules::SightFor(Id, Sight);
	const UStaticMeshSocket* Rear  = HeldModel->FindSocket(TEXT("SightRear"));
	const UStaticMeshSocket* Front = HeldModel->FindSocket(TEXT("SightFront"));
	if (Rear && Front)
	{
		// A model that brings its own sight points needs no numbers in code.
		const FVector R = Rear->RelativeLocation - HeldGripOffset, F = Front->RelativeLocation - HeldGripOffset;
		Sight.RearX  = float(R.X);
		Sight.RearZ  = float(R.Z);
		Sight.FrontX = float(F.X);
		Sight.FrontZ = float(F.Z);
		bSights = true;
	}
	if (bSights) Hold = QRAimRules::HoldFor(Sight);
	else if (QRAimRules::RaisedHoldFor(Id, float(HeldModel->GetBoundingBox().Max.Z - HeldGripOffset.Z), Hold)) HeldAimZoom = QRAimRules::RaisedZoom(Id);
	else if (Weapon && Weapon->WeaponType == EQRWeaponType::Melee)
	{
		Hold = QRAimRules::GuardHold();
	}
	else return;

	bHeldHasAim = true;
	bHeldAimSights = bSights;
	HeldAimAnchor = FVector(Hold.X, Hold.Y, Hold.Z);
	HeldAimTurn = FRotator(Hold.Pitch, Hold.Yaw, Hold.Roll);
}

void AQRCharacter::StopAiming()
{
	bUseStartedADS = false;
	if (CachedView) CachedView->SetADS(false);
}

// Getting on or off an animal and taking a sled's rope need both hands: what
// was raised comes down. Read from the state itself, so it holds on the
// server and on the rider's own machine, however it came about.
void AQRCharacter::LowerForHands()
{
	const bool bRides = UQRMountHusbandryComponent::RiddenBy(this) != nullptr;
	const bool bTurned = bRides != bWasRiding;
	bWasRiding = bRides;
	if (!CachedView || !CachedView->IsADS()) return;
	if (bTurned || AQRDragSled::DraggedBy(this)) StopAiming();
}

float AQRCharacter::GuardedDamage(float Incoming, const AActor* Attacker)
{
	const UWorld* W = GetWorld();
	if (Incoming <= 0.0f || !Attacker || !W || !Weapon || Weapon->bIsShield || Weapon->WeaponType != EQRWeaponType::Melee
		|| Weapon->WeaponState == EQRWeaponState::Holstered || !CachedView || !CachedView->IsAimSteady()) return Incoming;
	if (W->GetTimeSeconds() < ServerNextSwingTime) return Incoming;   // still in its own swing
	// Only a blow from a body can be turned: a bullet arrives with the shooter
	// as its cause, however close they stand.
	if (!Attacker->IsA<APawn>()) return Incoming;
	const UQRWeaponComponent* Theirs = Attacker->FindComponentByClass<UQRWeaponComponent>();
	if (Theirs && Theirs->UsesAmmo()) return Incoming;
	UQRItemInstance* Held = Inventory ? Inventory->HandSlot.Get() : nullptr;
	if (!Held || !Held->IsValid() || Held->IsBroken()) return Incoming;
	const FVector To = Attacker->GetActorLocation() - GetActorLocation();
	if (To.Size2D() > QRAimRules::GuardReachCm
		|| FVector::DotProduct(GetActorForwardVector(), To.GetSafeNormal2D()) < 0.4) return Incoming;
	const float Stopped = Incoming * QRAimRules::GuardStops(QRRuleId(Held->Definition->ItemId));
	WearProtection(Held, Stopped);
	return Incoming - Stopped;
}

void AQRCharacter::UpdateHeldPose(float DeltaTime)
{
	const UWorld* W = GetWorld();
	const double Now = W ? W->GetTimeSeconds() : 0.0;
	const bool bLocal = IsLocallyControlled();
	LowerForHands();

	// Hold LMB with a tool to keep working. A release that happened inside
	// a menu never reaches the game, so a menu clears the held state.
	if (bLocal && bFireHeld && IsMenuBlockingHotbar()) bFireHeld = false;
	if (bLocal && bFireHeld && WantsToolSwing()) TryToolSwing();

	bool bDirty = false;

	// Weapon recoil decays back to rest.
	if (bLocal && (!WeaponRecoilRot.IsNearlyZero(0.02f) || !WeaponRecoilLoc.IsNearlyZero(0.02f)))
	{
		WeaponRecoilRot = FMath::RInterpTo(WeaponRecoilRot, FRotator::ZeroRotator,
			DeltaTime, WeaponRecoilRecoverySpeed);
		WeaponRecoilLoc = FMath::VInterpTo(WeaponRecoilLoc, FVector::ZeroVector,
			DeltaTime, WeaponRecoilRecoverySpeed);
		bDirty = true;
	}

	// A short reach for F gathering.
	FVector GatherOffset = FVector::ZeroVector;
	if (GatherTimeLeft > 0.0f)
	{
		GatherTimeLeft = FMath::Max(0.0f, GatherTimeLeft - DeltaTime);
		GatherOffset = FVector(7.0f, 0.0f, -4.0f) * FMath::Sin(PI * GatherTimeLeft / 0.34f);
		bDirty = true;
	}

	// Hotbar swap: 0 up, 1 lowered out of view (the stow / draw point).
	const float Lower = Hotbar ? Hotbar->GetLowerAlpha() : 0.0f;
	const float E = QRToolSwingDetail::Smooth(Lower);

	FVector  SwingLoc;
	FRotator SwingRot;
	const bool bSwinging = SwingPose(float(Now - SwingVisStart), SwingLoc, SwingRot);

	// Raised to the eye. A gun keeps step with the view, so its sights are on
	// the middle of the screen exactly when the view has finished narrowing; a
	// guard drops for a swing and comes back after it.
	const float Raised = (CachedView && bHeldHasAim) ? QRAimRules::Smooth(CachedView->GetAimAlpha()) : 0.0f;
	HeldAimBlend = bHeldAimSights ? Raised
		: FMath::FInterpTo(HeldAimBlend, bSwinging ? 0.0f : Raised, DeltaTime, 14.0f);
	const bool bScopedIn = bLocal && CachedView && CachedView->IsScopedIn();
	if (bLocal && CachedView)
	{
		const bool bAims = Raised > 0.0f && Weapon && Weapon->UsesAmmo();
		CachedView->SetSwayDegrees(bAims ? QRAimRules::SwayDegrees(Weapon->GetOpticZoom(), bIsCrouched,
			float(GetVelocity().Size2D()), Breath.Left / QRSurvivalRules::BreathMax, bProne) : 0.0f);
	}

	const bool bOffset = E > 0.0f || bSwinging || HeldAimBlend > 0.0f;
	if (bOffset || bHeldPoseOffset) bDirty = true;   // one more write to settle at rest
	bHeldPoseOffset = bOffset;

	if (bLocal && bDirty)
	{
		// Down and away to the lower right, tipping forward, like setting
		// a tool down at the hip; the draw is the same path reversed.
		const FVector  LowerLoc(-10.0f * E, 7.0f * E, -44.0f * E);
		const FRotator LowerRot(-55.0f * E, 0.0f, 25.0f * E);
		if (HeldItemMesh && HeldItemMesh->GetAttachParent() == FirstPersonCamera.Get())
		{
			// Shouldered, the kick goes into the view, not into the gun: the
			// sights stay near the middle through a burst.
			const float KickTurn = 1.0f - 0.75f * HeldAimBlend, KickBack = 1.0f - 0.5f * HeldAimBlend;
			HeldItemMesh->SetRelativeLocationAndRotation(
				FMath::Lerp(HeldItemBaseLocation, HeldAimLocation, HeldAimBlend)
					+ WeaponRecoilLoc * KickBack + GatherOffset + SwingLoc + LowerLoc,
				FMath::Lerp(HeldItemBaseRotation, HeldAimRotation, HeldAimBlend)
					+ WeaponRecoilRot * KickTurn + SwingRot + LowerRot);
		}
		if (ArmsMesh)
		{
			if (!bArmsRestCaptured)
			{
				ArmsRestLocation = ArmsMesh->GetRelativeLocation();
				bArmsRestCaptured = true;
			}
			ArmsMesh->SetRelativeLocation(ArmsRestLocation + GatherOffset + LowerLoc + SwingLoc * 0.6f);
		}
		// Fully stowed: hidden, so the old item never flashes as the new
		// mesh is set at the midpoint. Behind a scope: hidden, the eye is
		// looking through it.
		if (HeldItemMesh) HeldItemMesh->SetHiddenInGame(E > 0.97f || bScopedIn);
	}

	// Third person, for everyone else: the item tips down out of the hand
	// and is put away, the new one comes up; swings arc forward.
	if (HeldItemMeshTP && HeldItemMeshTP->GetStaticMesh())
	{
		float SwingPitch = 0.0f;
		if (bSwinging)
		{
			const float T = float(Now - SwingVisStart);
			const float Contact = FMath::Max(SwingContactSeconds, 0.1f);
			SwingPitch = (T < Contact)
				? FMath::Lerp(35.0f, -65.0f, FMath::Square(T / Contact))
				: FMath::Lerp(-65.0f, 0.0f, QRToolSwingDetail::Smooth((T - Contact) / FMath::Max(SwingCycleSeconds - Contact, 0.05f)));
		}
		const bool bTPOffset = E > 0.0f || bSwinging;
		if (bTPOffset || bTPPoseOffset)
		{
			const FQuat Q = TPHoldQuat * FRotator(-75.0f * E + SwingPitch, 0.0f, 0.0f).Quaternion();
			HeldItemMeshTP->SetRelativeLocationAndRotation(-Q.RotateVector(TPGrip * TPScale), Q);
			HeldItemMeshTP->SetHiddenInGame(E > 0.9f);
		}
		bTPPoseOffset = bTPOffset;
	}
}

void AQRCharacter::RefreshThirdPersonHeld(UStaticMesh* ItemMesh, float Scale)
{
	if (!HeldItemMeshTP) return;
	USkeletalMeshComponent* Body = GetMesh();
	const bool bHasHand = Body && Body->GetSkeletalMeshAsset() && Body->DoesSocketExist(ThirdPersonHandBone);
	if (!ItemMesh || !bHasHand)
	{
		HeldItemMeshTP->SetStaticMesh(nullptr);
		HeldItemMeshTP->SetVisibility(false);
		return;
	}
	if (HeldItemMeshTP->GetAttachParent() != Body || HeldItemMeshTP->GetAttachSocketName() != ThirdPersonHandBone)
	{
		HeldItemMeshTP->AttachToComponent(Body, FAttachmentTransformRules::KeepRelativeTransform, ThirdPersonHandBone);
	}

	// Grip: the photoreal "Grip" socket, else the middle of the mesh.
	const UStaticMeshSocket* Grip = ItemMesh->FindSocket(TEXT("Grip"));
	TPGrip  = Grip ? Grip->RelativeLocation : ItemMesh->GetBoundingBox().GetCenter();
	TPScale = FMath::Max(Scale, 0.01f);

	// Point the item's +X (head / muzzle) forward and up from the body, as
	// the hand is right now; it then follows the hand as the body moves.
	float FwdYaw = 0.0f;
	if (!QRMeshFacing::ForwardYaw(Body->GetSkeletalMeshAsset(), FwdYaw)) FwdYaw = -90.0f;   // mannequin: +Y
	const FQuat Want = FRotator(ThirdPersonHoldPitch, -FwdYaw, 0.0f).Quaternion();
	const FTransform Hand = Body->GetSocketTransform(ThirdPersonHandBone, RTS_Component);
	TPHoldQuat = Hand.GetRotation().Inverse() * Want;

	// Apply the current swap pose straight away: the new item arrives at the
	// swap's midpoint, fully lowered, and must not flash at rest for a frame.
	const float E = QRToolSwingDetail::Smooth(Hotbar ? Hotbar->GetLowerAlpha() : 0.0f);
	const FQuat Q = TPHoldQuat * FRotator(-75.0f * E, 0.0f, 0.0f).Quaternion();
	HeldItemMeshTP->SetStaticMesh(ItemMesh);
	HeldItemMeshTP->SetRelativeScale3D(FVector(TPScale));
	HeldItemMeshTP->SetRelativeLocationAndRotation(-Q.RotateVector(TPGrip * TPScale), Q);
	HeldItemMeshTP->SetHiddenInGame(E > 0.9f);
	HeldItemMeshTP->SetVisibility(true);
	bTPPoseOffset = true;
}

// ── Tool swing ──────────────────────────────────────────────────

bool AQRCharacter::WantsToolSwing() const
{
	if (Build && Build->bBuildModeActive) return false;
	const UQRItemInstance* Held = Inventory ? Inventory->HandSlot.Get() : nullptr;
	const UQRItemDefinition* Def = (Held && Held->IsValid()) ? Held->Definition.Get() : nullptr;
	if (!Def) return false;
	// A blade, club or spear swings like a tool: the same arc and contact,
	// so it wears, harvests what its edge can, and is seen by other players.
	// (It used to fire like a gun: an instant hit with no swing at all.)
	if (Def->Category == EQRItemCategory::Weapon)
	{
		// Type and shield flag replicate, so a co-op guest decides the same.
		return Weapon && Weapon->WeaponType == EQRWeaponType::Melee && !Weapon->bIsShield;
	}
	if (Def->Category != EQRItemCategory::Tool) return false;
	// A canteen or a lamp is a Tool by category but nothing you swing.
	TArray<FGameplayTag> ToolTags;
	QRHeldToolTags(Def, ToolTags);
	return ToolTags.Num() > 0 || (Def->MaxDurability > 0.0f && !Def->ItemId.ToString().StartsWith(TEXT("EQP_")));
}

void AQRCharacter::StartSwingVisual()
{
	if (const UWorld* W = GetWorld()) SwingVisStart = W->GetTimeSeconds();
}

void AQRCharacter::OnRep_SwingSerial()
{
	StartSwingVisual();   // other players replay the third-person arc
}

void AQRCharacter::TryToolSwing()
{
	const UWorld* W = GetWorld();
	if (!W || IsToolSwapping() || !WantsToolSwing()) return;
	const double Now = W->GetTimeSeconds();
	if (Now < NextSwingTime) return;
	NextSwingTime = Now + FMath::Max(SwingCycleSeconds, 0.2f);
	if (bProne)
	{
		if (IsLocallyControlled()) NotifyHUD(NSLOCTEXT("QR", "SwingProne", "There is no room to swing it down here."), EQRNote::Refused);
		return;
	}
	if (IsLocallyControlled()) StartSwingVisual();
	if (!HasAuthority())
	{
		Server_ToolSwing();
		return;
	}
	BeginToolSwing();
}

void AQRCharacter::Server_ToolSwing_Implementation()
{
	BeginToolSwing();
}

void AQRCharacter::BeginToolSwing()
{
	UWorld* W = GetWorld();
	if (!W || !Inventory || bProne || IsToolSwapping() || !CanAct() || !WantsToolSwing()) return;
	const double Now = W->GetTimeSeconds();
	// Server cadence, with a little slack for network jitter.
	if (Now < ServerNextSwingTime) return;
	ServerNextSwingTime = Now + FMath::Max(SwingCycleSeconds, 0.2f) * 0.85f;

	Inventory->BreakReach(false);   // the hand was in the pack
	SwingItem = Inventory->HandSlot.Get();
	if (Survival && !Survival->bIsDead)
	{
		Survival->Fatigue = FMath::Max(0.0f, Survival->Fatigue - QRCombatRules::SwingFatigueCost);
	}
	++SwingSerial;
	if (!IsLocallyControlled()) StartSwingVisual();   // the host sees a client's swing
	W->GetTimerManager().SetTimer(SwingTimer, this, &AQRCharacter::ResolveToolSwing,
		FMath::Max(SwingContactSeconds, 0.05f), false);
}

void AQRCharacter::ResolveToolSwing()
{

	UQRItemInstance* Tool = SwingItem.Get();
	SwingItem.Reset();
	UWorld* W = GetWorld();
	// Swapped away, dropped or started a swap mid-swing: no blow lands.
	if (!W || !Inventory || !Tool || Inventory->HandSlot.Get() != Tool || !Tool->IsValid() || IsToolSwapping()) return;

	const FVector Eye = FirstPersonCamera ? FirstPersonCamera->GetComponentLocation()
		: GetActorLocation() + FVector(0.0f, 0.0f, BaseEyeHeight);
	const FVector Dir = GetBaseAimRotation().Vector();
	// A melee weapon brings its own reach and a wider head.
	const bool bMeleeWeapon = Tool->Definition && Tool->Definition->Category == EQRItemCategory::Weapon
		&& Weapon && Weapon->WeaponType == EQRWeaponType::Melee;
	const float Reach = bMeleeWeapon ? FMath::Clamp(Weapon->MaxRangeMeters * 100.0f, 150.0f, 350.0f) : SwingReachCm;
	const FVector End = Eye + Dir * Reach;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(QRToolSwing), false, this);
	Params.bReturnPhysicalMaterial = true;
	const FCollisionShape Head = FCollisionShape::MakeSphere(
		bMeleeWeapon ? FMath::Max(9.0f, Weapon->MeleeSweepRadius * 0.5f) : 9.0f);

	// Solid things (trunks, rocks, animals, walls) block Visibility; small
	// gatherables answer only the interact channel. The nearer one wins,
	// so nothing is cut through a wall.
	FHitResult Hit;
	bool bHit = W->SweepSingleByChannel(Hit, Eye, End, FQuat::Identity, ECC_Visibility, Head, Params);
	FHitResult NodeHit;
	// Standing next to a node puts the eye inside its interact sphere: that
	// sweep starts in it and reports distance 0. What the swing is aimed at
	// (another trunk, an animal) wins over that.
	const auto StandingInside = [&]()
	{
		return NodeHit.bStartPenetrating && bHit && Hit.GetActor() != NodeHit.GetActor()
			&& (Cast<AQRHarvestableBase>(Hit.GetActor()) || Cast<APawn>(Hit.GetActor()));
	};
	if (W->SweepSingleByChannel(NodeHit, Eye, End, FQuat::Identity,
			AQRHarvestableBase::InteractTraceChannel, Head, Params)
		&& Cast<AQRHarvestableBase>(NodeHit.GetActor())
		&& (!bHit || NodeHit.Distance <= Hit.Distance + 1.0f)
		&& !StandingInside())
	{
		Hit = NodeHit;
		bHit = true;
	}

	uint8  Kind = QRToolSwingDetail::SwingMiss;
	FText  Msg;
	float  Wear = 0.0f;
	uint8  Surface = uint8(EQRFootSurface::Gravel);
	bool   bChop = false;
	const UQRItemDefinition* Def = Tool->Definition.Get();
	const FText ToolName = (Def && !Def->DisplayName.IsEmpty()) ? Def->DisplayName
		: NSLOCTEXT("QR", "SwingToolFallback", "tool");
	AActor* HitActor = bHit ? Hit.GetActor() : nullptr;

	if (!bHit)
	{
		Kind = QRToolSwingDetail::SwingMiss;
	}
	else if (AQRHarvestableBase* Node = Cast<AQRHarvestableBase>(HitActor))
	{
		const bool bTree = QRIsTreeNode(Node);
		if (bTree) QRGateTreeYields(Node);
		const AQRMineralNode* Rock = Cast<AQRMineralNode>(Node);
		const bool bWood = bTree || (Rock && Rock->Kind == EQRNodeKind::Sticks);
		Surface = uint8(bWood ? EQRFootSurface::Wood
			: (Rock && Rock->Kind != EQRNodeKind::Fiber) ? EQRFootSurface::Gravel : EQRFootSurface::Leaves);

		TArray<FGameplayTag> ToolTags;
		if (!Tool->IsBroken()) QRHeldToolTags(Def, ToolTags);

		// Which held tool works here? On a tree the axe fells; a blade strips.
		FGameplayTag Use, Missing;
		bool bFelling = false;
		for (const FQRHarvestYield& Y : Node->HarvestYields)
		{
			if (!Y.RequiredToolTag.IsValid()) continue;
			FGameplayTag Match;
			for (const FGameplayTag& T : ToolTags)
			{
				if (T.MatchesTag(Y.RequiredToolTag)) { Match = T; break; }
			}
			const bool bAxeYield = QRIsAxeTag(Y.RequiredToolTag);
			if (Match.IsValid() && (!Use.IsValid() || (bTree && bAxeYield && !bFelling)))
			{
				Use = Match;
				bFelling = bTree && bAxeYield;
			}
			else if (!Match.IsValid() && !Missing.IsValid())
			{
				Missing = Y.RequiredToolTag;
			}
		}

		if (!Node->CanBeHarvested())
		{
			Kind = QRToolSwingDetail::SwingDepleted;
			Wear = 0.25f * ToolWearPerHit;
			Msg  = NSLOCTEXT("QR", "SwingDepleted", "Nothing left on it. It will grow back.");
		}
		else if (Tool->IsBroken())
		{
			Kind = QRToolSwingDetail::SwingBroken;
			Msg  = FText::Format(NSLOCTEXT("QR", "SwingBroken", "The {0} is broken. Repair it or make another."), ToolName);
		}
		else if (!Use.IsValid())
		{
			Kind = QRToolSwingDetail::SwingWrongTool;
			Wear = 0.25f * ToolWearPerHit;
			const FString Need = Missing.IsValid() ? Missing.ToString().RightChop(5) : FString();
			Msg = Need == TEXT("Axe")     ? NSLOCTEXT("QR", "SwingNeedAxe", "Wrong tool. Logs need an axe.") :
			      Need == TEXT("Pickaxe") ? NSLOCTEXT("QR", "SwingNeedPick", "Wrong tool. Stone and ore need a pick.") :
			      Need == TEXT("Knife")   ? NSLOCTEXT("QR", "SwingNeedKnife", "Wrong tool. This needs a cutting edge.") :
			      !Need.IsEmpty()         ? FText::Format(NSLOCTEXT("QR", "SwingNeedTool", "Wrong tool. Needs: {0}."), FText::FromString(Need)) :
			                                NSLOCTEXT("QR", "SwingByHand", "Nothing to cut. Gather it by hand (F).");
		}
		else
		{
			Wear  = ToolWearPerHit;
			bChop = bWood;
			TArray<FQRHarvestYield> Got;
			if (bFelling)
			{
				// Each axe blow bites in; the tree falls once, away from you.
				const bool bHeavy = ToolTags.Contains(FGameplayTag(QRGameplayTags::Tool_HeavyAxe));
				const int32 Done = Node->AddWork(bHeavy ? 2 : 1);
				const int32 Need = Node->GetWorkToFell();
				if (Done >= Need)
				{
					Got  = Node->Fell(Use, Node->GetActorLocation() - GetActorLocation());
					Kind = QRToolSwingDetail::SwingFelled;
				}
				else
				{
					Kind = QRToolSwingDetail::SwingProgress;
					Msg  = FText::Format(NSLOCTEXT("QR", "SwingChop", "Chopping  {0} / {1}"),
						FText::AsNumber(Done), FText::AsNumber(Need));
				}
			}
			else if (bTree)
			{
				// A blade strips bark and resin a stroke at a time. It shares
				// the tree's charges with the axe but not its chopping
				// progress, and the last charge is the trunk itself.
				if (Node->RemainingCharges > 1)
				{
					Got  = Node->Harvest(Use, 1.0f);
					Kind = QRToolSwingDetail::SwingYield;
					if (Got.Num() > 0) Node->OnHarvest(this);
				}
				else
				{
					Kind = QRToolSwingDetail::SwingWrongTool;
					Wear = 0.25f * ToolWearPerHit;
					Msg  = NSLOCTEXT("QR", "SwingStripped", "Stripped bare. Only an axe gets more from it.");
				}
			}
			else
			{
				// Picks chip a few blows per chunk; blades and sickles cut
				// one piece per stroke.
				const bool bPick = Use.MatchesTag(FGameplayTag(QRGameplayTags::Tool_Pickaxe));
				const int32 Need = bPick ? FMath::Max(Node->WorkPerYield, 1) : 1;
				const int32 Done = Node->AddWork(1);
				if (Done >= Need)
				{
					Node->ResetWork();
					Got  = Node->Harvest(Use, 1.0f);
					Kind = QRToolSwingDetail::SwingYield;
					if (Got.Num() > 0) Node->OnHarvest(this);
				}
				else
				{
					Kind = QRToolSwingDetail::SwingProgress;
					Msg  = FText::Format(NSLOCTEXT("QR", "SwingChip", "Chipping  {0} / {1}"),
						FText::AsNumber(Done), FText::AsNumber(Need));
				}
			}

			if (Kind == QRToolSwingDetail::SwingFelled || Kind == QRToolSwingDetail::SwingYield)
			{
				TArray<FString> Received;
				int32 Dropped = 0;
				const int32 Gathered = GrantHarvestYields(Node, Got, bTree, Received, Dropped);
				FString Line = FString::Join(Received, TEXT("   /   "));
				if (Dropped > 0)
					Line += FString::Printf(TEXT("%sPack full: %d at your feet."), Line.IsEmpty() ? TEXT("") : TEXT("   /   "), Dropped);
				if (Kind == QRToolSwingDetail::SwingFelled)
					Msg = FText::FromString(FString(TEXT("Timber!")) + (Line.IsEmpty() ? FString() : FString(TEXT("   ")) + Line));
				else if (Gathered > 0 || Dropped > 0)
					Msg = FText::FromString(Line);
				else
					Msg = NSLOCTEXT("QR", "SwingNothing", "Nothing usable this time.");
			}
			// Work is loud: chopping carries further than picking berries.
			AQRWildlifeAIController::ReportDisturbance(W, this, Node->GetActorLocation(),
				bTree ? 1800.0f : 900.0f, false);
		}
	}
	else if (Cast<AQRWildlifeBase>(HitActor)
		|| Cast<AQRNPCActor>(HitActor) || Cast<AQRCharacter>(HitActor))
	{
		// Animals and raiders are hurt. Villagers and other players only
		// take the thud: a careless swing at the woodpile wounds nobody.
		Kind = QRToolSwingDetail::SwingCreature;
		Wear = ToolWearPerHit;
		Surface = QRToolSwingDetail::SurfaceCreature;
		const bool bPerson = Cast<AQRNPCActor>(HitActor) || Cast<AQRCharacter>(HitActor);
		const bool bFoe = !bPerson || HitActor->FindComponentByClass<UQRRaidPartyAI>() != nullptr;
		if (Tool->IsBroken())
		{
			Kind = QRToolSwingDetail::SwingBroken;
			Wear = 0.0f;
			Msg  = FText::Format(NSLOCTEXT("QR", "SwingBroken", "The {0} is broken. Repair it or make another."), ToolName);
		}
		else if (bFoe)
		{
			TArray<FGameplayTag> EdgeTags;
			QRHeldToolTags(Def, EdgeTags);
			const float HitDamage = bMeleeWeapon ? Weapon->BaseDamage : QRCombatRules::ToolSwingDamage(
				EdgeTags.Contains(FGameplayTag(QRGameplayTags::Tool_Axe)) || EdgeTags.Contains(FGameplayTag(QRGameplayTags::Tool_HeavyAxe)),
				EdgeTags.Contains(FGameplayTag(QRGameplayTags::Tool_Pickaxe)),
				EdgeTags.Contains(FGameplayTag(QRGameplayTags::Tool_Knife)), ToolHitDamage);
			// People carry a survival component and are told who hit them;
			// animals keep their own health and crit zones in TakeDamage.
			if (UQRSurvivalComponent* TheirVitals = HitActor->FindComponentByClass<UQRSurvivalComponent>())
			{
				TheirVitals->ApplyDamage(HitDamage, EQRInjuryType::Bleeding, this);
			}
			else
			{
				UGameplayStatics::ApplyPointDamage(HitActor, HitDamage, Dir, Hit, GetController(), this,
					UDamageType::StaticClass());
			}
		}
	}
	else
	{
		Kind = QRToolSwingDetail::SwingSolid;
		Wear = 0.25f * ToolWearPerHit;
		Surface = uint8(QRUISound::SurfaceFromPhysMat(uint8(UGameplayStatics::GetSurfaceType(Hit))));
		bChop = Surface == uint8(EQRFootSurface::Wood);
		// The panel on the ship that has to be hit three times.
		if (AQRStrikePad* Pad = Cast<AQRStrikePad>(HitActor)) Pad->NotifyHit();
	}

	// Wear on contact. A tool that breaks says so once.
	if (Wear > 0.0f && Tool->Durability >= 0.0f && !Tool->IsBroken())
	{
		Tool->ApplyDurabilityDamage(Wear);
		if (Tool->IsBroken())
		{
			Msg = FText::Format(NSLOCTEXT("QR", "SwingToolBroke", "The {0} broke."), ToolName);
		}
		if (Hotbar) Hotbar->OnSlotChanged.Broadcast(-1, nullptr);
	}

	if (Kind != QRToolSwingDetail::SwingMiss) Multicast_ToolSwingImpact(Hit.ImpactPoint, Surface, bChop);
	else Multicast_ToolSwingImpact(End, QRToolSwingDetail::SurfaceAir, false);   // a miss is heard too
	Client_ToolSwingResult(Kind, Msg);
}

void AQRCharacter::Multicast_ToolSwingImpact_Implementation(FVector_NetQuantize Point, uint8 Surface, bool bChop)
{
	if (Surface == QRToolSwingDetail::SurfaceAir)
	{
		if (USoundBase* Whoosh = QRToolSwingDetail::WhooshCue())
		{
			UGameplayStatics::PlaySoundAtLocation(this, Whoosh, Point, 0.7f);
		}
		return;
	}
	if (Surface == QRToolSwingDetail::SurfaceCreature)
	{
		QRUISound::PlayHitImpact(this, Point);
		return;
	}
	QRUISound::PlayGather(this, Point, static_cast<EQRFootSurface>(Surface), bChop);
}

void AQRCharacter::Client_ToolSwingResult_Implementation(uint8 Kind, const FText& Message)
{
	if (Kind != QRToolSwingDetail::SwingMiss)
	{
		// The blow lands: the tool jars back in the hand. Hard surfaces
		// and the wrong tool kick more.
		const bool bHard = Kind == QRToolSwingDetail::SwingSolid || Kind == QRToolSwingDetail::SwingWrongTool || Kind == QRToolSwingDetail::SwingDepleted || Kind == QRToolSwingDetail::SwingBroken;
		WeaponRecoilRot.Pitch += bHard ? 7.0f : 3.5f;
		WeaponRecoilLoc.X     -= bHard ? 3.0f : 1.5f;
	}
	if (!Message.IsEmpty()) NotifyHUD(Message);

	RedrawBarSoon();   // wear shows on the bar
}

// ── Yields ──────────────────────────────────────────────────────

int32 AQRCharacter::GrantHarvestYields(AQRHarvestableBase* Node, const TArray<FQRHarvestYield>& Got,
	bool bLoud, TArray<FString>& OutReceived, int32& OutDropped)
{
	int32 Gathered = 0;
	OutDropped = 0;
	UWorld* W = GetWorld();
	for (const FQRHarvestYield& Y : Got)
	{
		const int32 Qty = Y.MinQuantity;
		if (Qty <= 0) continue;
		const UQRItemDefinition* Def = UQRItemDefinition::FindById(Y.ItemId);
		if (!Def)
		{
			UE_LOG(LogTemp, Warning, TEXT("[QRCharacter] Harvest yield '%s' has no item definition"),
				*Y.ItemId.ToString());
			continue;
		}
		const int32 Remainder = GiveOrDrop(Def, Qty);
		OutDropped += Remainder;
		Gathered += Qty - Remainder;
		if (Qty > Remainder && OutReceived.Num() < 3)
			OutReceived.Add(FString::Printf(TEXT("+%d %s"), Qty - Remainder,
				*FQRItemCatalog::DisplayNameOf(Y.ItemId).ToString()));
	}

	if (HasAuthority() && (Gathered > 0 || OutDropped > 0) && Node)
		AQRWildlifeAIController::ReportDisturbance(W, this, GetActorLocation(), bLoud ? 2400.0f : 750.0f, false);
	return Gathered;
}
