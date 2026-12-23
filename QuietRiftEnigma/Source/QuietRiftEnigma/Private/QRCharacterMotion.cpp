#include "QRCharacter.h"
#include "QRBiomeProfile.h"
#include "QRCodexSubsystem.h"
#include "QRDragSled.h"
#include "QRExposureComponent.h"
#include "QRFootRules.h"
#include "QRFPViewComponent.h"
#include "QRInventoryComponent.h"
#include "QRItemDefinition.h"
#include "QRItemInstance.h"
#include "QRMath.h"
#include "QRMountHusbandryComponent.h"
#include "QRNoise.h"
#include "QRProneRules.h"
#include "QRSurvivalComponent.h"
#include "QRUISound.h"
#include "QRVaultComponent.h"
#include "QRWorldEdge.h"
#include "QRWorldGenSubsystem.h"
#include "Prologue/QRPrologueSubsystem.h"
#include "Wildlife/QREliteRules.h"
#include "Components/AudioComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"

// How the player moves and what the ground does to them: sprint and breath,
// crouch, jump and vault, the load's drag, footsteps, and the biome's air and
// ambience. Rules in QRSurvivalRules.h and QRFootRules.h; a sled on the rope
// answers for itself (AQRDragSled).

// ── Sprint and breath ────────────────────────────────────────────

void AQRCharacter::StartSprint()
{
	bSprintHeld = true;
	// Shift from a crouch stands up and runs.
	if (bIsCrouched && !ShiftsStance() && !AreControlsLocked()) UnCrouch();
}

void AQRCharacter::StopSprint()
{
	bSprintHeld = false;
}

void AQRCharacter::SetSprinting(bool bSprint)
{
	bIsSprinting = bSprint;
	RefreshMovementSpeed();
}

void AQRCharacter::ApplySprint(bool bSprint)
{
	if (bSprint != bIsSprinting) SetSprinting(bSprint);   // the host hears of it in RefreshMovementSpeed
}

void AQRCharacter::Server_Pace_Implementation(bool bRuns, uint8 Share)
{
	PaceJudge.Hear({bRuns, Share});
	RefreshMovementSpeed();
}

void AQRCharacter::Client_Overruled_Implementation(bool bMayRun, uint8 Share)
{
	const UWorld* W = GetWorld();
	PaceWalker.Overruled({bMayRun, Share}, W ? W->GetTimeSeconds() : 0.0);
	RefreshMovementSpeed();
}

void AQRCharacter::UpdateSprint(float DeltaTime)
{
	if (!IsLocallyControlled()) return;
	if (Survival && Survival->bIsDead)
	{
		bSprintHeld = false;
		Breath = QRSurvivalRules::FBreath();
	}
	// The key's release never arrives while a menu has the input.
	if (bSprintHeld && IsMenuBlockingHotbar()) bSprintHeld = false;

	const float Load = LoadRatio();
	const bool bAsk = bSprintHeld && !AreControlsLocked();
	if (UQRMountHusbandryComponent::RiddenBy(this))
	{
		// In the saddle Shift is the animal's run, on its own stamina.
		ApplySprint(bAsk);
		Breath.Tick(false, Load, DeltaTime);
		return;
	}

	// Forward, or forward and to one side; never backwards or on the spot.
	const FVector Wish = GetLastMovementInputVector();
	const bool bForward = !Wish.IsNearlyZero()
		&& FVector::DotProduct(Wish, GetActorForwardVector()) > 0.5 * Wish.Size();
	if (ProneShiftEnds > 0.0 && !ShiftsStance())
	{
		ProneShiftEnds = 0.0;
		RefreshMovementSpeed();
	}
	ApplySprint(bAsk && bForward && !bIsCrouched && !ShiftsStance() && !(CachedView && CachedView->IsADS())
		&& CanSprint() && Breath.CanRun() && PaceWalker.MayRun(GetWorld()->GetTimeSeconds()));
	Breath.Tick(bIsSprinting && GetVelocity().Size2D() > WalkSpeed * 0.5f, Load, DeltaTime);
}

float AQRCharacter::LoadRatio() const
{
	return Inventory
		? UQRMath::EncumbranceRatio(Inventory->GetCurrentWeightKg(), Inventory->MaxCarryWeightKg) : 0.0f;
}

bool AQRCharacter::CanSprint() const
{
	// Survival owns exhausted / suffocating / broken leg; the pack owns the
	// weight (0.85 of what you can carry) and its volume. Nobody runs with a
	// sled on the rope.
	return !bIsOverEncumbered && !(Inventory && Inventory->IsSprintBlocked())
		&& !AQRDragSled::DraggedBy(this) && !bEnsnared
		&& !(Survival && Survival->IsSprintBlockedByCondition());
}

void AQRCharacter::RefreshMovementSpeed()
{
	UCharacterMovementComponent* CMC = GetCharacterMovement();
	if (!CMC) return;
	float Mult = QRSurvivalRules::LoadSpeed(LoadRatio());
	if (bIsOverEncumbered) Mult = FMath::Min(Mult, 0.5f);   // too bulky counts as well as too heavy
	Mult = AQRDragSled::PaceFor(this, Mult);
	// Fractures, severe bleeding, exhaustion, suffocation.
	if (Survival) Mult *= Survival->GetMovementSpeedMultiplier();
	if (bEnsnared) Mult *= float(QRElites::BindSpeed);

	// A guest's body moves on two machines: agree on one pace (QRPaceRules.h).
	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	if (!HasAuthority() && IsLocallyControlled())
	{
		bool bSay = false;
		const QRPace::FPace Pace = PaceWalker.Settle({bIsSprinting, QRPace::Pack(Mult)}, Now, bSay);
		bIsSprinting = Pace.bRuns;
		Mult = QRPace::Unpack(Pace.Share);
		if (bSay) Server_Pace(Pace.bRuns, Pace.Share);
	}
	else if (HasAuthority() && IsPlayerControlled() && !IsLocallyControlled())
	{
		bool bTell = false;
		const bool bMayRun = CanSprint() || UQRMountHusbandryComponent::RiddenBy(this);
		const QRPace::FPace Pace = PaceJudge.Settle({bMayRun, QRPace::Pack(Mult)}, Now, bTell);
		bIsSprinting = Pace.bRuns;
		Mult = QRPace::Unpack(Pace.Share);
		if (bTell) Client_Overruled(bMayRun, Pace.Share);
	}
	CMC->MaxWalkSpeed         = (bIsSprinting ? SprintSpeed : WalkSpeed) * Mult;
	if (ShiftsStance()) Mult *= QRProne::ShiftSpeed;
	CMC->MaxWalkSpeedCrouched = (bProne ? QRProne::SpeedCm : CrouchSpeed) * Mult;   // crouched movement reads this, not MaxWalkSpeed
}

bool AQRCharacter::Ensnare(float Seconds)
{
	if (!HasAuthority() || Seconds <= 0.0f || bHeldForWorldBuild || UQRMountHusbandryComponent::RiddenBy(this)) return false;
	if (Survival && Survival->bIsDead) return false;
	bEnsnared = true;
	OnRep_Ensnared();
	GetWorldTimerManager().SetTimer(SnareTimer, this, &AQRCharacter::ShakeOffSnare, Seconds, false);
	return true;
}

void AQRCharacter::ShakeOffSnare()
{
	if (!bEnsnared) return;
	GetWorldTimerManager().ClearTimer(SnareTimer);
	bEnsnared = false;
	OnRep_Ensnared();
}

void AQRCharacter::OnRep_Ensnared()
{
	if (bEnsnared && bIsSprinting) SetSprinting(false);
	RefreshMovementSpeed();
}


// ── Crouch, jump, vault ──────────────────────────────────────────

bool AQRCharacter::AreControlsLocked() const
{
	const UWorld* W = GetWorld();
	const UQRPrologueSubsystem* Scene = W ? W->GetSubsystem<UQRPrologueSubsystem>() : nullptr;
	return Scene && Scene->IsInputLocked();
}

bool AQRCharacter::IsWatchingScene() const
{
	const APlayerController* Eyes = Cast<APlayerController>(GetController());
	return Eyes && Eyes->GetViewTarget() != this && AreControlsLocked();
}

void AQRCharacter::HandleCrouchPressed()
{
	if (AreControlsLocked()) return;
	if (bProne)
	{
		LieFlat(false);
		return;
	}
	if (bIsCrouched)
	{
		UnCrouch();
		return;
	}
	bSprintHeld = false;
	Crouch();
}

// ── Flat on the ground ───────────────────────────────────────────

bool AQRCharacter::ShiftsStance() const
{
	const UWorld* W = GetWorld();
	return W && W->GetTimeSeconds() < ProneShiftEnds;
}

bool AQRCharacter::MayLieFlat() const
{
	const UCharacterMovementComponent* CMC = GetCharacterMovement();
	return CMC && CMC->IsMovingOnGround() && !bEnsnared && !bHeldForWorldBuild
		&& !(Survival && Survival->bIsDead)
		&& !UQRMountHusbandryComponent::RiddenBy(this) && !AQRDragSled::DraggedBy(this);
}

void AQRCharacter::HandlePronePressed()
{
	if (AreControlsLocked() || ShiftsStance()) return;
	if (bProne)
	{
		LieFlat(false);
		return;
	}
	if (AQRDragSled::DraggedBy(this))
	{
		NotifyHUD(NSLOCTEXT("QR", "ProneRoped", "Not with the rope in hand. F lets go."), EQRNote::Refused);
		return;
	}
	if (!MayLieFlat()) return;
	bSprintHeld = false;
	LieFlat(true);
}

void AQRCharacter::LieFlat(bool bDown)
{
	SetProne(bDown);
	if (!HasAuthority() && IsLocallyControlled()) Server_Prone(bDown);
}

void AQRCharacter::Server_Prone_Implementation(bool bDown)
{
	if (!bDown || MayLieFlat()) SetProne(bDown);
}

void AQRCharacter::SetProne(bool bDown)
{
	UCharacterMovementComponent* CMC = GetCharacterMovement();
	const UCapsuleComponent* Cap = GetCapsuleComponent();
	if (!CMC || !Cap || bDown == bProne) return;
	CMC->SetCrouchedHalfHeight(bDown ? QRProne::HalfHeightCm : QRProne::CrouchHalfCm);
	if (bIsCrouched)
	{
		// Already low: the engine only changes the height, and only with room for it.
		CMC->Crouch(false);
		if (!bDown && Cap->GetUnscaledCapsuleHalfHeight() < QRProne::CrouchHalfCm - 1.0f)
		{
			CMC->SetCrouchedHalfHeight(QRProne::HalfHeightCm);
			if (IsLocallyControlled()) NotifyHUD(NSLOCTEXT("QR", "ProneNoRoom", "Too low to get up here."), EQRNote::Refused);
			return;
		}
	}
	else if (bDown) Crouch();
	bProne = bDown;
	if (const UWorld* W = GetWorld()) ProneShiftEnds = W->GetTimeSeconds() + QRProne::ShiftSeconds;
	RefreshMovementSpeed();
}

void AQRCharacter::OnRep_Prone()
{
	// Somebody else's body: their crouch may have come a moment before or after.
	UCharacterMovementComponent* CMC = GetCharacterMovement();
	if (!CMC) return;
	CMC->SetCrouchedHalfHeight(bProne ? QRProne::HalfHeightCm : QRProne::CrouchHalfCm);
	if (bIsCrouched) CMC->Crouch(true);
}

void AQRCharacter::OnStartCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust)
{
	Super::OnStartCrouch(HalfHeightAdjust, ScaledHalfHeightAdjust);
	bProneShown = false;   // the engine has just put the figure back on its feet
}

void AQRCharacter::OnEndCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust)
{
	Super::OnEndCrouch(HalfHeightAdjust, ScaledHalfHeightAdjust);
	// Whatever stood them up (Shift, a saddle, dying) ends the lying as well.
	if (UCharacterMovementComponent* CMC = GetCharacterMovement()) CMC->SetCrouchedHalfHeight(QRProne::CrouchHalfCm);
	if (!bProne || GetLocalRole() == ROLE_SimulatedProxy) return;
	bProne = false;
	if (const UWorld* W = GetWorld()) ProneShiftEnds = W->GetTimeSeconds() + QRProne::ShiftSeconds;
	RefreshMovementSpeed();
}

void AQRCharacter::ShowProne()
{
	USkeletalMeshComponent* Figure = GetMesh();
	const UCapsuleComponent* Cap = GetCapsuleComponent();
	if (!Figure || !Cap || (Survival && Survival->bIsDead)) return;
	bProneShown = bProne;
	FVector At = MeshBaseRelLocation;
	FRotator Turned = MeshBaseRelRotation;
	if (bProne)
	{
		// Face down, the head forward: the standing figure tipped over its toes.
		At = FVector(-QRProne::BodyBehindCm, 0.0f, QRProne::BodyOverGround - Cap->GetUnscaledCapsuleHalfHeight());
		Turned = (FRotator(-90.0f, 0.0f, 0.0f).Quaternion() * MeshBaseRelRotation.Quaternion()).Rotator();
	}
	else if (bIsCrouched) At.Z += GetDefaultHalfHeight() - Cap->GetUnscaledCapsuleHalfHeight();
	Figure->SetRelativeLocationAndRotation(At, Turned);
	// Between two updates from the host the figure is smoothed about this place.
	CacheInitialMeshOffset(At, Turned);
}

void AQRCharacter::HandleJumpPressed()
{
	if (AreControlsLocked() || UQRMountHusbandryComponent::RiddenBy(this)) return;
	if (Survival && Survival->bIsDead) return;   // a dead body has no collision: a launch falls out of the world
	if (bEnsnared) return;
	if (AQRDragSled::DraggedBy(this))
	{
		if (bIsCrouched) UnCrouch();
		else NotifyHUD(NSLOCTEXT("QR", "JumpRoped", "Not with the rope in hand. F lets go."), EQRNote::Refused);
		return;
	}
	if (bProne || ShiftsStance())
	{
		if (bProne && !ShiftsStance()) LieFlat(false);
		return;
	}
	// Try a vault first; fall through to a jump only if nothing is in the way.
	if (Vault && Vault->TryVault())
	{
		StopAiming();   // over it goes with both hands
		Breath.Spend(QRSurvivalRules::BreathVaultCost);
		// A launch only this machine knows about is corrected by the server.
		if (!HasAuthority()) Server_Vault();
		return;
	}
	if (bIsCrouched)
	{
		UnCrouch();
		return;
	}
	if (CanJump())
	{
		Breath.Spend(QRSurvivalRules::BreathJumpCost);
		PlayStep(EQRFootGait::Jump, 0.8f);
	}
	Jump();
}

void AQRCharacter::Server_Vault_Implementation()
{
	if (Vault && CanAct() && !AQRDragSled::DraggedBy(this) && Vault->TryVault()) StopAiming();
}


// ── Footsteps ────────────────────────────────────────────────────

void AQRCharacter::TickFootsteps(float DeltaTime)
{
	if (GetNetMode() == NM_DedicatedServer) return;
	const UCharacterMovementComponent* CMC = GetCharacterMovement();
	const float Speed = float(GetVelocity().Size2D());
	const bool bStepping = CMC && CMC->IsMovingOnGround() && Speed >= FootstepSpeedThreshold
		&& !(Survival && Survival->bIsDead) && !UQRMountHusbandryComponent::RiddenBy(this);
	if (!bStepping)
	{
		// The first step falls a moment after setting off, not at once.
		FootstepTimer = 0.2f;
		return;
	}
	FootstepTimer -= DeltaTime;
	if (FootstepTimer > 0.0f) return;
	FootstepTimer = QRFootRules::StepSeconds(Speed, WalkSpeed, SprintSpeed,
		WalkSpeed * FootstepWalkInterval, SprintSpeed * FootstepSprintInterval);

	// 0 at a walk, 1 at a sprint.
	const float Pace = FMath::Clamp((Speed - WalkSpeed) / FMath::Max(SprintSpeed - WalkSpeed, 1.0f), 0.0f, 1.0f);
	const EQRFootGait Gait = Pace > 0.66f ? EQRFootGait::Run : Pace > 0.33f ? EQRFootGait::Jog : EQRFootGait::Walk;
	PlayStep(Gait, FMath::Lerp(0.6f, 1.0f, Pace) * (bProne ? 0.2f : bIsCrouched ? 0.35f : 1.0f));
}

void AQRCharacter::PlayStep(EQRFootGait Gait, float Volume)
{
	const UWorld* W = GetWorld();
	if (!W || GetNetMode() == NM_DedicatedServer) return;
	if (!IsLocallyControlled())
	{
		// Another player's step: the pack's cues have no falloff of their own.
		const APlayerController* Ears = W->GetFirstPlayerController();
		const APawn* Listener = Ears ? Ears->GetPawn() : nullptr;
		if (!Listener) return;
		Volume *= QRFootRules::Heard(float(FVector::Dist(Listener->GetActorLocation(), GetActorLocation())));
	}
	Volume *= FootstepVolumeMult;
	if (Volume <= 0.01f) return;
	FVector Feet = GetActorLocation();
	Feet.Z -= GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	QRUISound::PlayFootstep(this, Feet, SurfaceUnderFoot(), Gait, Volume);
}

EQRFootSurface AQRCharacter::SurfaceUnderFoot() const
{
	return QRNoise::SurfaceUnder(*this);   // the animals' ears and the HUD read the same ground
}


// ── Biome: air, ambience, Codex ──────────────────────────────────

bool AQRCharacter::WearsRespirator() const
{
	const UQRItemInstance* Mask = Inventory ? Inventory->GetEquippedArmour(EQRArmourSlot::Helm) : nullptr;
	return Mask && Mask->IsValid() && !Mask->IsBroken()
		&& Mask->Definition->ItemId == FName(TEXT("EQP_RESPIRATOR"));
}

void AQRCharacter::SetAirDrain(float PerSecond)
{
	BiomeAirDrain = PerSecond;
	RefreshAir();
}

void AQRCharacter::RefreshAir()
{
	if (!Survival) return;
	Survival->OxygenDrainPerSecond = WearsRespirator() ? 0.0f
		: FMath::Max(BiomeAirDrain * float(QREdge::Air(EdgeDepth)), Exposure ? Exposure->AirDrain() : 0.0f);
}

void AQRCharacter::TickEdge()
{
	const QREdge::FRim Rim = QRWorldEdge::RimOf(this);
	const double Out = QRWorldEdge::OutM(GetActorLocation());
	EdgeDepth = float(QREdge::Depth(Rim, Out));
	if (HasAuthority() && Rim.Exists())
	{
		AActor* Mounted = GetAttachParentActor();
		QRWorldEdge::KeepIn(Mounted ? *Mounted : *this);
		MindTheGround();
	}
	if (!IsLocallyControlled() || bHeldForWorldBuild) return;
	if (QREdge::Forgets(Rim, Out)) EdgeSaid = 0;
	const QREdge::EWord Word = QREdge::WordAt(Rim, Out);
	if (uint8(Word) <= EdgeSaid) return;
	EdgeSaid = uint8(Word);
	if (Word == QREdge::EWord::Ahead)
	{
		NotifyHUD(FText::FromString(FString::Printf(TEXT("Dust ahead, to the %s. The wind only gets stronger out there%s."),
			*QRWorldEdge::WayOut(GetActorLocation()), WearsRespirator() ? TEXT("") : TEXT(", and nobody can breathe that air"))));
	}
	else if (Word == QREdge::EWord::Deep) NotifyHUD(FText::FromString(TEXT("The wind tears at you. There is nothing out here but dust.")));
	else NotifyHUD(FText::FromString(TEXT("You can't get any further. Nobody comes through this storm.")));
}

void AQRCharacter::MindTheGround()
{
	const UCharacterMovementComponent* CMC = GetCharacterMovement();
	if (!CMC || bHeldForWorldBuild || !Survival || Survival->bIsDead || GetAttachParentActor()) return;
	const FVector Here = GetActorLocation();
	if (CMC->IsMovingOnGround())
	{
		FirmGround = Here;
		return;
	}
	FVector Below;
	if (!CMC->IsFalling() || FirmGround.IsZero() || Here.Z > FirmGround.Z - QREdge::FellCm
		|| QRWorldEdge::GroundBelow(*this, Here, QREdge::NothingCm, Below)) return;
	BackOnGround();
}

bool AQRCharacter::BackOnGround()
{
	if (FirmGround.IsZero()) return false;
	UE_LOG(LogTemp, Warning, TEXT("[QREdge] %s had no ground at %s: back to %s"), *GetName(), *GetActorLocation().ToCompactString(),
		*FirmGround.ToCompactString());
	if (UCharacterMovementComponent* CMC = GetCharacterMovement()) CMC->StopMovementImmediately();
	TeleportTo(FirmGround + FVector(0.0, 0.0, 20.0), GetActorRotation(), false, true);
	NotifyHUD(FText::FromString(TEXT("There was no ground there. You are back where you last stood.")));
	return true;
}

void AQRCharacter::FellOutOfWorld(const UDamageType& DamageType)
{
	// With the pawn would go the pack and everything on the screen. A dead
	// one waits here for its respawn.
	if (HasAuthority() && ((Survival && Survival->bIsDead) || BackOnGround())) return;
	Super::FellOutOfWorld(DamageType);
}

void AQRCharacter::TickBiome(float DeltaTime)
{
	// Vitals run on the server, so the server has to know a guest's biome.
	if (!IsLocallyControlled() && !HasAuthority()) return;
	BiomePollAccum += DeltaTime;
	if (BiomePollAccum < 1.0f) return;
	BiomePollAccum = 0.0f;
	TickEdge();

	const UWorld* W = GetWorld();
	const UQRWorldGenSubsystem* Land = W ? W->GetSubsystem<UQRWorldGenSubsystem>() : nullptr;
	if (ActiveBiomeStack.Num() > 0)
	{
		// A placed zone decides. Its overlap can come before the controller.
		if (IsLocallyControlled() && ActiveBiomeName.IsNone()) ReapplyBestBiomeZone();
	}
	else if (Land && Land->bGenerated)
	{
		const FName Biome = Land->GetBiomeAt(GetActorLocation());
		if (Biome != LastPolledCellBiome)
		{
			// Noted first, so a biome with no BP_ asset isn't retried every second.
			LastPolledCellBiome = Biome;
			float Drain = Biome == FName(TEXT("HazardBelt")) ? HazardBeltOxygenDrainPerSecond : 0.0f;
			const FString AssetPath = FString::Printf(TEXT("/Game/QuietRift/Data/Biomes/BP_%s.BP_%s"),
				*Biome.ToString(), *Biome.ToString());
			if (UQRBiomeProfile* Profile = LoadObject<UQRBiomeProfile>(nullptr, *AssetPath, nullptr,
				LOAD_NoWarn | LOAD_Quiet))
			{
				ApplyBiomeProfile(Profile);
				Drain = FMath::Max(Drain, Profile->OxygenDrainPerSecond);
			}
			BiomeAirDrain = Drain;
		}
	}
	// Every second, so a respirator put on or taken off counts.
	SetAirDrain(BiomeAirDrain);
	if (HasAuthority() && Exposure) Exposure->MindTheAir(BiomeAirDrain * float(QREdge::Air(EdgeDepth)) > Exposure->AirDrain());
	if (HasAuthority() && Exposure && BiomeAirDrain > 0.0f) Exposure->WearFilter(float(QREdge::Air(EdgeDepth)));
}

void AQRCharacter::ApplyBiomeProfile(UQRBiomeProfile* Profile)
{
	if (!Profile) return;
	SetAirDrain(Profile->OxygenDrainPerSecond);
	// Ambience and the Codex belong to whoever plays this pawn: the host used
	// to hear every guest's biome on top of their own.
	if (!IsLocallyControlled() || !BiomeAmbient) return;
	if (Profile->BiomeTag == ActiveBiomeName) return;
	ActiveBiomeName = Profile->BiomeTag;

	USoundBase* Sound = Profile->AmbientLoop.LoadSynchronous();
	BiomeAmbient->Stop();
	if (Sound)
	{
		BiomeAmbient->SetSound(Sound);
		BiomeAmbient->Play();
	}

	// Codex: record biome on first contact.
	if (UWorld* W = GetWorld())
	{
		if (UQRCodexSubsystem* Codex = W->GetSubsystem<UQRCodexSubsystem>())
		{
			Codex->Record(Profile->BiomeTag, TEXT("Biome"), Profile->DisplayName,
				EQRCodexDiscoveryState::Observed);
		}
	}
}

void AQRCharacter::OnBiomeZoneEnter(UQRBiomeProfile* Profile, int32 Priority)
{
	if (!Profile) return;
	ActiveBiomeStack.Add(Profile);
	ActiveBiomeStackPriorities.Add(Priority);
	ReapplyBestBiomeZone();
}

void AQRCharacter::ReapplyBestBiomeZone()
{
	// Highest-priority active zone wins.
	int32 BestIdx = INDEX_NONE;
	int32 BestPriority = TNumericLimits<int32>::Min();
	for (int32 i = 0; i < ActiveBiomeStack.Num(); ++i)
	{
		if (ActiveBiomeStack[i].IsValid() && ActiveBiomeStackPriorities[i] > BestPriority)
		{
			BestPriority = ActiveBiomeStackPriorities[i];
			BestIdx = i;
		}
	}
	if (BestIdx != INDEX_NONE) ApplyBiomeProfile(ActiveBiomeStack[BestIdx].Get());
}

void AQRCharacter::OnBiomeZoneExit(UQRBiomeProfile* Profile, int32 Priority)
{
	for (int32 i = ActiveBiomeStack.Num() - 1; i >= 0; --i)
	{
		if (ActiveBiomeStack[i].Get() == Profile && ActiveBiomeStackPriorities[i] == Priority)
		{
			ActiveBiomeStack.RemoveAt(i);
			ActiveBiomeStackPriorities.RemoveAt(i);
			break;
		}
	}

	if (ActiveBiomeStack.Num() > 0)
	{
		// Still inside another zone: it takes over (the zone just left
		// used to keep playing).
		ReapplyBestBiomeZone();
	}
	else
	{
		// Fall back to the worldgen biome at our position (1 Hz poll).
		ActiveBiomeName     = NAME_None;
		LastPolledCellBiome = NAME_None;
		SetAirDrain(0.0f);
	}
}

bool AQRCharacter::HasBiomeAmbience() const
{
	return BiomeAmbient && BiomeAmbient->IsPlaying();
}
