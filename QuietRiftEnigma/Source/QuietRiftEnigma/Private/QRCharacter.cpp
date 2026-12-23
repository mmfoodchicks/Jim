#include "QRCharacter.h"
#include "QRLocomotion.h"
#include "QRGameState.h"
#include "QRRemnantSite.h"
#include "QRInventoryComponent.h"
#include "QRFirstCome.h"
#include "QRItemInstance.h"
#include "QRItemDefinition.h"
#include "QRSurvivalComponent.h"
#include "QRExposureComponent.h"
#include "QRWeaponComponent.h"
#include "QRCombatRules.h"
#include "QRFactionComponent.h"
#include "QRDialogueComponent.h"
#include "QRLootContainerComponent.h"
#include "QRVaultComponent.h"
#include "QRHotbarComponent.h"
#include "QRPlayerLook.h"
#include "QREyepieceComponent.h"
#include "QRCreatorWidget.h"
#include "QRWashStand.h"
#include "QRWorldItem.h"
#include "QRHarvestableBase.h"
#include "Engine/AssetManager.h"
#include "QRCrashSiteActor.h"
#include "QRArmoryRackActor.h"
#include "QRColonyBoardComponent.h"
#include "QRFarmPlotActor.h"
#include "QRInteractable.h"
#include "QRMountHusbandryComponent.h"
#include "QRHUD.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimSingleNodeInstance.h"
#include "Engine/SkeletalMesh.h"
#include "QRWildlifeActor.h"
#include "QRWildlifeBase.h"
#include "QRWildlifeAIController.h"
#include "UObject/UObjectHash.h"
#include "QRBuildModeComponent.h"
#include "QRInputDefaults.h"
#include "QRGameplayTags.h"
#include "QRWorkTools.h"
#include "QRHarvestRules.h"
#include "QRAimRules.h"
#include "QRFPViewComponent.h"
#include "QRHotbarHUDWidget.h"
#include "QRCreativeBrowserWidget.h"
#include "QRVitalsHUDWidget.h"
#include "QRAmmoHUDWidget.h"
#include "QRPauseMenuWidget.h"
#include "QRSettingsWidget.h"
#include "QRCraftingWidget.h"
#include "QRCraftingBench.h"
#include "QRCraftingComponent.h"
#include "QRResearchComponent.h"
#include "QRTechNode.h"
#include "GameFramework/GameStateBase.h"
#include "QRWaterSource.h"
#include "QRFieldShelter.h"
#include "QRFramePiece.h"
#include "QRSettlementWidget.h"
#include "QRDepotActor.h"
#include "QRDragSled.h"
#include "QRPowerPiece.h"
#include "QRPowerSheetWidget.h"
#include "QRNoise.h"
#include "QRCampFood.h"
#include "QRMineralNode.h"
#include "QRItemCatalog.h"
#include "QRDialogueWidget.h"
#include "QRColonistTalkWidget.h"
#include "QRNPCColonist.h"
#include "QRNPCActor.h"
#include "QRRaidPartyAI.h"
#include "QRBuildPieceSelectorWidget.h"
#include "QRResearchWidget.h"
#include "QRInventoryGridWidget.h"
#include "QRBiomeProfile.h"
#include "QRWorldEdge.h"
#include "QRWorldGenSubsystem.h"
#include "QRCodexSubsystem.h"
#include "QRCodexWidget.h"
#include "QRMapWidget.h"
#include "QRMapDirector.h"
#include "QRVeraSubsystem.h"
#include "QRScopeOverlayWidget.h"
#include "QRMissionHUDWidget.h"
#include "QRMissionDirector.h"
#include "Components/AudioComponent.h"
#include "Sound/SoundBase.h"
#include "AudioDevice.h"
#include "QRGameMode.h"
#include "QRUISound.h"
#include "QRUIInput.h"
#include "QRBootLog.h"
#include "Kismet/GameplayStatics.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Blueprint/UserWidget.h"
#include "QRDeathScreenWidget.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "Components/CapsuleComponent.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "NavigationInvokerComponent.h"
#include "Net/UnrealNetwork.h"
#include "Misc/ConfigCacheIni.h"
#include "DrawDebugHelpers.h"
#include "Engine/HitResult.h"
#include "Engine/DamageEvents.h"
#include "PhysicalMaterials/PhysicalMaterial.h"

AQRCharacter::AQRCharacter()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;

	// First-person camera on root
	FirstPersonCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FirstPersonCamera"));
	FirstPersonCamera->SetupAttachment(GetCapsuleComponent());
	FirstPersonCamera->SetRelativeLocation(FVector(-10.0f, 0.0f, 60.0f));
	FirstPersonCamera->bUsePawnControlRotation = true;

	// LOCK exposure on the camera itself so the view can never blow out to
	// white regardless of which PostProcessVolume / auto-exposure the level
	// happens to have. Histogram auto-exposure with min == max pins the
	// camera at a constant EV (no adaptation). This lives on the camera (not
	// a level PPV) so it's always applied and survives map re-dressing.
	// Tune live in PIE with the QR_Exposure console exec.
	QR_Exposure(LockedExposureEV);

	// Arm mesh (visible only to local player)
	ArmsMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("ArmsMesh"));
	ArmsMesh->SetupAttachment(FirstPersonCamera);
	ArmsMesh->SetOnlyOwnerSee(true);
	ArmsMesh->SetCastShadow(false);
	ArmsMesh->SetRelativeLocation(FVector(-30.0f, 0.0f, -150.0f));

	// Held-item mesh: attached directly to the first-person camera so it's
	// visible without needing an authored arms skeletal mesh. Offsets place
	// it in classic first-person held-weapon position (forward, slightly
	// right and down). Once you author a proper arms skeleton with a
	// SOCKET_GripPoint, reattach this to ArmsMesh in a Blueprint subclass.
	HeldItemMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("HeldItemMesh"));
	HeldItemMesh->SetupAttachment(FirstPersonCamera);
	HeldItemMesh->SetOnlyOwnerSee(true);
	HeldItemMesh->SetCastShadow(false);
	HeldItemMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	HeldItemMesh->SetVisibility(false);
	// Held weapon transform in camera-local space. The previous offset
	// pushed the gun ~18 cm right of centre which read as "floating off
	// to the side"; bringing it in closer and dropping it slightly makes
	// it sit in the lower-right where FPS hands normally hold a gun.
	HeldItemBaseLocation = FVector(38.0f, 9.0f, -14.0f);
	HeldItemBaseRotation = FRotator(-2.0f, -3.0f, 0.0f);
	HeldItemMesh->SetRelativeLocation(HeldItemBaseLocation);
	HeldItemMesh->SetRelativeRotation(HeldItemBaseRotation);
	HeldItemMesh->SetRelativeScale3D(FVector(1.0f));

	// UI defaults — local C++ widgets unless overridden in BP.
	HotbarHUDClass        = UQRHotbarHUDWidget::StaticClass();
	CreativeBrowserClass  = UQRCreativeBrowserWidget::StaticClass();
	VitalsHUDClass        = UQRVitalsHUDWidget::StaticClass();
	PauseMenuClass        = UQRPauseMenuWidget::StaticClass();
	SettingsWidgetClass   = UQRSettingsWidget::StaticClass();
	CraftingWidgetClass   = UQRCraftingWidget::StaticClass();
	ResearchWidgetClass   = UQRResearchWidget::StaticClass();
	DialogueWidgetClass   = UQRDialogueWidget::StaticClass();
	BuildPieceSelectorClass = UQRBuildPieceSelectorWidget::StaticClass();
	InventoryGridClass    = UQRInventoryGridWidget::StaticClass();
	CodexWidgetClass      = UQRCodexWidget::StaticClass();
	MapWidgetClass        = UQRMapWidget::StaticClass();
	ScopeOverlayClass     = UQRScopeOverlayWidget::StaticClass();
	AmmoHUDClass          = UQRAmmoHUDWidget::StaticClass();
	MissionHUDClass       = UQRMissionHUDWidget::StaticClass();

	// Third-person mesh hidden from self
	GetMesh()->SetOwnerNoSee(true);

	// What the third-person body holds (co-op view, own shadow).
	HeldItemMeshTP = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("HeldItemMeshTP"));
	HeldItemMeshTP->SetupAttachment(GetMesh(), ThirdPersonHandBone);
	HeldItemMeshTP->SetOwnerNoSee(true);
	HeldItemMeshTP->SetCastHiddenShadow(true);
	HeldItemMeshTP->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	HeldItemMeshTP->SetCanEverAffectNavigation(false);
	HeldItemMeshTP->SetGenerateOverlapEvents(false);
	HeldItemMeshTP->SetVisibility(false);

	// Movement
	GetCharacterMovement()->MaxWalkSpeed = WalkSpeed;
	GetCharacterMovement()->bCanWalkOffLedges = true;
	GetCharacterMovement()->bUseFlatBaseForFloorChecks = true;
	// Climb steeper terrain before sliding. The default ~45° was letting
	// the player slide back down the lower (steeper) part of dome hills
	// they ought to be able to walk up. 52° + a higher step height makes
	// the rolling hills climbable.
	GetCharacterMovement()->SetWalkableFloorAngle(52.0f);
	GetCharacterMovement()->MaxStepHeight = 55.0f;
	// Crouch was mapped (Ctrl/C) but the movement component never allowed
	// it, and no input binding existed — completely inert until now.
	GetCharacterMovement()->NavAgentProps.bCanCrouch = true;
	GetCharacterMovement()->MaxWalkSpeedCrouched = CrouchSpeed;

	// Survival Components
	Inventory = CreateDefaultSubobject<UQRInventoryComponent>(TEXT("Inventory"));
	Survival  = CreateDefaultSubobject<UQRSurvivalComponent>(TEXT("Survival"));
	Weapon    = CreateDefaultSubobject<UQRWeaponComponent>(TEXT("Weapon"));
	Faction   = CreateDefaultSubobject<UQRFactionComponent>(TEXT("Faction"));
	Vault         = CreateDefaultSubobject<UQRVaultComponent>(TEXT("Vault"));
	Hotbar        = CreateDefaultSubobject<UQRHotbarComponent>(TEXT("Hotbar"));
	LookComp      = CreateDefaultSubobject<UQRLookComponent>(TEXT("LookComp"));
	Eyepiece      = CreateDefaultSubobject<UQREyepieceComponent>(TEXT("Eyepiece"));
	Build         = CreateDefaultSubobject<UQRBuildModeComponent>(TEXT("Build"));
	HandCrafting  = CreateDefaultSubobject<UQRCraftingComponent>(TEXT("HandCrafting"));
	Exposure      = CreateDefaultSubobject<UQRExposureComponent>(TEXT("Exposure"));
	// Carries this player's orders at a desk or a depot to the server.
	CreateDefaultSubobject<UQRColonyRelayComponent>(TEXT("ColonyRelay"));
	HandCrafting->ResearchPointsPerCraft      = 1.0f;
	HandCrafting->MaxBoundInventoryDistanceCm = 0.0f;   // the pack is on the crafter
	// First-person view driver. Owns ADS state + FOV interpolation. Without
	// this component RMB toggling ADS was a no-op (FindComponentByClass
	// returned null), so the weapon's spread function never knew you were
	// aiming and hipfire spread stayed maxed.
	FPView        = CreateDefaultSubobject<UQRFPViewComponent>(TEXT("FPView"));

	// Dynamic-nav invoker: nav tiles generate around the player at
	// runtime (the world populates at play time, so editor-built static
	// navmesh can never cover it).
	NavInvoker = CreateDefaultSubobject<UNavigationInvokerComponent>(TEXT("NavInvoker"));
	NavInvoker->SetGenerationRadii(9000.0f, 11000.0f);
	BiomeAmbient  = CreateDefaultSubobject<UAudioComponent>(TEXT("BiomeAmbient"));
	if (BiomeAmbient)
	{
		BiomeAmbient->SetupAttachment(RootComponent);
		BiomeAmbient->bAutoActivate = false;
		BiomeAmbient->VolumeMultiplier = 0.5f;
	}

	WildlifeActorClass = AQRWildlifeActor::StaticClass();

	SurvivorId = FName("PLR_0001");
}

void AQRCharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(AQRCharacter, bIsSprinting, COND_SkipOwner);   // the owner's machine decides
	DOREPLIFETIME_CONDITION(AQRCharacter, bIsOverEncumbered, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(AQRCharacter, bEnsnared, COND_OwnerOnly);
	DOREPLIFETIME(AQRCharacter, bLiesDown);
	DOREPLIFETIME_CONDITION(AQRCharacter, bAgreesToNight, COND_OwnerOnly);
	DOREPLIFETIME(AQRCharacter, PlayerIdentity);
	DOREPLIFETIME_CONDITION(AQRCharacter, SwingSerial, COND_SkipOwner);
}

void AQRCharacter::PawnClientRestart()
{
	Super::PawnClientRestart();

	APlayerController* PC = Cast<APlayerController>(GetController());
	if (!PC || !PC->IsLocalController()) return;

	// Input after travel / possession. ClientRestart already reset the
	// ignore-input counters; do it again in case a modal close path or a
	// cutscene stacked them on the old pawn. ReturnToGame keeps a QR modal
	// that is open (GameAndUI + cursor), else GameOnly with the cursor hidden.
	PC->ResetIgnoreInputFlags();
	QRUIInput::ReturnToGame(PC);
	QRBoot::Mark(FString::Printf(TEXT("local pawn %s possessed by %s -- input mode restored to game"),
		*GetName(), *PC->GetName()));

	// Still behind the loading screen: the reset above cleared the hold's
	// ignore flags.
	if (bHeldForWorldBuild)
	{
		ApplyWorldBuildHoldState();
	}
}

void AQRCharacter::SetHeldForWorldBuild(bool bHeld)
{
	if (bHeld == bHeldForWorldBuild)
	{
		// Re-apply: BeginPlay re-enables component ticks, possession
		// restores the default movement mode and input flags.
		if (bHeld) ApplyWorldBuildHoldState();
		return;
	}
	bHeldForWorldBuild = bHeld;

	if (bHeld)
	{
		bCanBeDamagedBeforeHold = CanBeDamaged();
		ApplyWorldBuildHoldState();
		QRBoot::Mark(FString::Printf(TEXT("pawn %s held for the world build"), *GetName()));
		return;
	}

	// Release: fall onto the (now built) ground, vitals and damage back on.
	if (UCharacterMovementComponent* CMC = GetCharacterMovement())
	{
		if (CMC->MovementMode == MOVE_None)
		{
			CMC->SetMovementMode(MOVE_Falling);
		}
	}
	if (Survival)
	{
		Survival->SetComponentTickEnabled(true);
	}
	SetCanBeDamaged(bCanBeDamagedBeforeHold);
	if (APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		if (PC->IsLocalController())
		{
			PC->ResetIgnoreInputFlags();
			EnableInput(PC);
			QRUIInput::ReturnToGame(PC);
		}
	}
	QRBoot::Mark(FString::Printf(TEXT("pawn %s released from the world-build hold"), *GetName()));
}

void AQRCharacter::ApplyWorldBuildHoldState()
{
	if (UCharacterMovementComponent* CMC = GetCharacterMovement())
	{
		CMC->StopMovementImmediately();
		CMC->DisableMovement();   // MOVE_None: no gravity, no input movement
	}
	if (Survival)
	{
		// Hunger / thirst / O2 / injuries all run from the survival tick.
		Survival->SetComponentTickEnabled(false);
	}
	SetCanBeDamaged(false);

	if (APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		if (PC->IsLocalController())
		{
			// Ignore flags are counters: set each once, never stack them.
			if (!PC->IsMoveInputIgnored()) PC->SetIgnoreMoveInput(true);
			if (!PC->IsLookInputIgnored()) PC->SetIgnoreLookInput(true);
			// Pawn input component out of the input stack (inventory,
			// hotbar, interact... every action bound on the pawn).
			DisableInput(PC);
		}
	}
}

void AQRCharacter::BeginPlay()
{
	Super::BeginPlay();

	// Re-apply the exposure bias with the SERIALIZED property value — the
	// constructor call ran before property init, so an editor-tuned
	// LockedExposureEV never actually reached the camera.
	QR_Exposure(LockedExposureEV);

	// BP/editor-tuned CrouchSpeed lands after the constructor too.
	GetCharacterMovement()->MaxWalkSpeedCrouched = CrouchSpeed;

	// Bind death delegate
	if (Survival)
	{
		Survival->OnDeath.AddDynamic(this, &AQRCharacter::OnDied);

		// Shield block + hit feedback for EVERY damage source. Weapons,
		// raiders and hazards call Survival->ApplyDamage directly, so the
		// shield used to work only on the TakeDamage path.
		TWeakObjectPtr<AQRCharacter> WeakThis(this);
		Survival->PreDamageFilter = [WeakThis](float Amount, AActor* Causer) -> float
		{
			AQRCharacter* Self = WeakThis.Get();
			return Self ? Self->FilterIncomingDamage(Amount, Causer) : Amount;
		};
	}
	RefreshMovementSpeed();

	// Hand crafting: Station.Hand recipes, from and into the pack. Set
	// here, not in the ctor: native gameplay tags register after CDOs.
	if (HandCrafting)
	{
		HandCrafting->StationTag      = FGameplayTag(QRGameplayTags::Station_Hand);
		HandCrafting->InputInventory  = Inventory;
		HandCrafting->OutputInventory = Inventory;
		if (HasAuthority())
		{
			HandCrafting->OnCompleted.AddUniqueDynamic(this,&AQRCharacter::HandleFieldCraft);
			HandCrafting->OnOverflow.AddWeakLambda(this,[this](FName ItemId,int32 Quantity)
			{
				const auto* Def=UQRItemDefinition::FindById(ItemId);
				if (!Def || Quantity<=0) return;
				FActorSpawnParameters Params;
				Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
				FVector At=GetActorLocation()+GetActorForwardVector()*85.f;
				FHitResult Ground;
				FCollisionQueryParams Query(SCENE_QUERY_STAT(QRFieldOverflow),false,this);
				if (GetWorld()->LineTraceSingleByObjectType(Ground,At,At-FVector(0,0,220),
					FCollisionObjectQueryParams(ECC_WorldStatic),Query))
					At=Ground.ImpactPoint+FVector(0,0,15);
				if (auto* Drop=GetWorld()->SpawnActor<AQRWorldItem>(AQRWorldItem::StaticClass(),At,FRotator::ZeroRotator,Params))
				{
					Drop->InitializeFrom(Def,Quantity);
					NotifyHUD(FText::FromString(FString::Printf(TEXT("Pack full. %s dropped nearby."),*Def->DisplayName.ToString())));
				}
			});
		}
	}

	// Remember the mesh's resting pose so Revive can undo a death ragdoll.
	if (USkeletalMeshComponent* M = GetMesh())
	{
		MeshBaseRelLocation = M->GetRelativeLocation();
		MeshBaseRelRotation = M->GetRelativeRotation();
	}

	// Fill any unset input action slots + build a runtime mapping context
	// with sensible defaults (WASD / mouse / F / G / Tab / 1-9 / etc).
	// If DefaultMappingContext is authored in BP it keeps higher priority.
	UQRInputDefaults::Apply(this);

	// Add the authored mapping context if there is one — Apply() already
	// pushed its runtime context at lower priority.
	if (APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		if (UEnhancedInputLocalPlayerSubsystem* Subsystem =
			ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer()))
		{
			// Priority 100 so the authored (or promoted-runtime) default
			// context outranks the raw runtime context Apply() adds at 0.
			// The old 0-vs-50 arrangement was inverted: runtime defaults
			// silently overrode any BP-authored rebinds.
			if (DefaultMappingContext)
				Subsystem->AddMappingContext(DefaultMappingContext, 100);
		}

		// Force input back to GameOnly. AQRMainMenuGameMode leaves the PC
		// in InputModeUIOnly with the cursor visible; non-seamless OpenLevel
		// is *supposed* to give us a fresh PC but in PIE the state often
		// leaks through, leaving WASD/Tab/etc. routed to nothing.
		PC->SetInputMode(FInputModeGameOnly());
		PC->bShowMouseCursor       = false;
		PC->SetIgnoreLookInput(false);
		PC->SetIgnoreMoveInput(false);
	}

	// Initialize faction as player faction
	if (Faction)
		Faction->FactionTag = QRGameplayTags::Faction_Player;

	// Cache the view component for lean routing.
	CachedView = FindComponentByClass<UQRFPViewComponent>();

	// Restore the persisted handedness so a fresh session picks up what the
	// player set in the settings widget last time. Same config block the
	// sliders use; key is "LeftHanded".
	{
		bool bLeftCfg = false;
		if (GConfig->GetBool(TEXT("/Script/QuietRiftEnigma.UserSettings"),
		                     TEXT("LeftHanded"), bLeftCfg, GGameUserSettingsIni))
		{
			bIsLeftHanded = bLeftCfg;
		}
	}

	// Apply the rest of the persisted user settings — these used to be
	// write-only: the sliders saved to config but nothing ever read it
	// back at boot (and sensitivity was never read at all).
	if (IsLocallyControlled())
	{
		const TCHAR* Section = TEXT("/Script/QuietRiftEnigma.UserSettings");
		float SensCfg = 1.0f;
		if (GConfig->GetFloat(Section, TEXT("MouseSensitivity"), SensCfg, GGameUserSettingsIni))
		{
			MouseSensitivityMult = FMath::Clamp(SensCfg, 0.1f, 4.0f);
		}
		float FOVCfg = 0.0f;
		if (GConfig->GetFloat(Section, TEXT("FieldOfView"), FOVCfg, GGameUserSettingsIni) && CachedView)
		{
			CachedView->BaseFOV = FMath::Clamp(FOVCfg, 60.0f, 120.0f);
		}
		float VolCfg = 1.0f;
		if (GConfig->GetFloat(Section, TEXT("MasterVolume"), VolCfg, GGameUserSettingsIni) && GEngine)
		{
			if (FAudioDevice* AD = GEngine->GetMainAudioDeviceRaw())
			{
				AD->SetTransientPrimaryVolume(FMath::Clamp(VolCfg, 0.0f, 1.0f));
			}
		}
	}

	// Held-item mesh follows the inventory's HandSlot. Refresh once on
	// spawn and whenever the inventory changes.
	if (Inventory)
	{
		Inventory->bNeedsFreeCells = !AQRGameState::IsCreativeMode(this);
		Inventory->OnInventoryChanged.AddDynamic(this, &AQRCharacter::RefreshHeldItemMesh);
		Inventory->OnInventoryChanged.AddDynamic(this, &AQRCharacter::RefreshArmour);
		UQRInventoryComponent::InDanger = &AQRCharacter::HasToHurry;
		if (HasAuthority())
			Inventory->OnRefused.AddWeakLambda(this, [this](const FText& Why) { NotifyHUD(Why, EQRNote::Refused); });
	}
	if (Hotbar)
	{
		Hotbar->OnStowedWithoutRoom.AddUniqueDynamic(this, &AQRCharacter::HandleStowedWithoutRoom);
	}
	if (ArmsMesh)
	{
		ArmsRestLocation = ArmsMesh->GetRelativeLocation();
		bArmsRestCaptured = true;
	}
	if (Weapon)
	{
		Weapon->OnAmmoChanged.AddUniqueDynamic(this, &AQRCharacter::HandleWeaponAmmoChanged);
		Weapon->OnWeaponNotice.AddUniqueDynamic(this, &AQRCharacter::HandleWeaponNotice);
	}
	RefreshHeldItemMesh();
	RefreshArmour();

	// The chosen look first (it may bring another body), for whoever can see it.
	if (LookComp) LookComp->BodyReady();

	// Third-person body: assign the default mesh when the BP left the
	// slot empty, then flip to single-node animation so partners + the
	// player's own shadow get idle/walk/run instead of a T-pose. Only
	// when no AnimBP is assigned -- a designer-authored ABP wins.
	if (USkeletalMeshComponent* Body = GetMesh())
	{
		if (!Body->GetSkeletalMeshAsset() && !DefaultBodyMesh.IsNull())
		{
			if (USkeletalMesh* BodyMesh = DefaultBodyMesh.LoadSynchronous())
			{
				Body->SetSkeletalMesh(BodyMesh);
			}
		}
		if (Body->GetSkeletalMeshAsset() && !Body->GetAnimClass())
		{
			Body->SetAnimationMode(EAnimationMode::AnimationSingleNode);
			if (UAnimSequence* Idle = TPIdleAnim.LoadSynchronous())
			{
				Body->PlayAnimation(Idle, /*bLooping*/ true);
				TPLastPlayed = Idle;
			}
		}
	}

	// Spawn the runtime UI on the local player. Skip on dedicated server
	// pawns and remote clients (each client makes its own).
	APlayerController* LocalPC = Cast<APlayerController>(GetController());
	if (LocalPC && LocalPC->IsLocalController())
	{
		if (HotbarHUDClass)
		{
			HotbarHUD = CreateWidget<UQRHotbarHUDWidget>(LocalPC, HotbarHUDClass);
			if (HotbarHUD)
			{
				HotbarHUD->AddToViewport(/*ZOrder*/ 10);
				HotbarHUD->Bind(Hotbar);
			}
		}
		if (CreativeBrowserClass)
		{
			CreativeBrowser = CreateWidget<UQRCreativeBrowserWidget>(LocalPC, CreativeBrowserClass);
			if (CreativeBrowser)
			{
				CreativeBrowser->AddToViewport(/*ZOrder*/ 50);
				CreativeBrowser->SetVisibility(ESlateVisibility::Collapsed);
				CreativeBrowser->Bind(Hotbar);
			}
		}
		if (VitalsHUDClass && Survival)
		{
			VitalsHUD = CreateWidget<UQRVitalsHUDWidget>(LocalPC, VitalsHUDClass);
			if (VitalsHUD)
			{
				VitalsHUD->AddToViewport(/*ZOrder*/ 10);
				VitalsHUD->Bind(Survival);
			}
		}
		if (AmmoHUDClass && Weapon)
		{
			AmmoHUD = CreateWidget<UQRAmmoHUDWidget>(LocalPC, AmmoHUDClass);
			if (AmmoHUD)
			{
				AmmoHUD->AddToViewport(/*ZOrder*/ 10);
				AmmoHUD->Bind(Weapon, Hotbar, Inventory);
			}
		}
		if (ScopeOverlayClass && CachedView)
		{
			ScopeOverlay = CreateWidget<UQRScopeOverlayWidget>(LocalPC, ScopeOverlayClass);
			if (ScopeOverlay)
			{
				ScopeOverlay->AddToViewport(/*ZOrder*/ 400);
				ScopeOverlay->Bind(CachedView);
			}
		}
		// Mission tracker. It reads the replicated colony board; the director
		// itself only exists on the host.
		if (MissionHUDClass)
		{
			MissionHUD = CreateWidget<UQRMissionHUDWidget>(LocalPC, MissionHUDClass);
			if (MissionHUD)
			{
				MissionHUD->AddToViewport(/*ZOrder*/ 10);
				const AQRGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<AQRGameMode>() : nullptr;
				MissionHUD->Bind(GM ? GM->MissionDirector.Get() : nullptr);
			}
		}
	}

	// Pull any pending save snapshot from the game mode (server only —
	// it owns the save state; clients get vitals via replication and
	// inventory via the standard inventory replication once the
	// authoritative pawn is populated).
	if (HasAuthority())
	{
		if (AQRGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<AQRGameMode>() : nullptr)
		{
			if (GM->IsWorldBuildActive())
			{
				// Behind the loading screen: stay frozen. The world build
				// applies the save / starter kit when it reveals the world.
				SetHeldForWorldBuild(true);
			}
			else
			{
				GM->ApplyLoadedDataToPlayer(this);
				GM->GrantPendingStarterKit(this);   // survival New Game: canteen
			}
		}

		// Field Notes: every item that reaches the pack counts as handled
		// (research unlocks the primitive ideas from it). Sweep what the
		// save / starter kit already put there, then listen.
		if (Inventory)
		{
			Inventory->OnItemAdded.AddUniqueDynamic(this, &AQRCharacter::HandleInvItemAdded);
			Inventory->OnItemQuantityAdded.AddUniqueDynamic(this, &AQRCharacter::HandleInvQuantityAdded);
			for (const UQRItemInstance* I : Inventory->Items)
			{
				if (I && I->Definition) NoteItemDiscovered(I->Definition->ItemId);
			}
			if (Inventory->HandSlot && Inventory->HandSlot->Definition)
			{
				NoteItemDiscovered(Inventory->HandSlot->Definition->ItemId);
			}
		}
	}

	ListenForResearch();
}

// "New idea" toast when research unlocks something. The component is on the
// game state, which can reach a guest after their pawn does: Tick asks again.
void AQRCharacter::ListenForResearch()
{
	if (bListensForResearch || !IsLocallyControlled()) return;
	const AGameStateBase* GS = GetWorld() ? GetWorld()->GetGameState() : nullptr;
	UQRResearchComponent* Research = GS ? GS->FindComponentByClass<UQRResearchComponent>() : nullptr;
	if (!Research) return;
	Research->OnTechNodeUnlocked.AddUniqueDynamic(this, &AQRCharacter::HandleTechNodeUnlocked);
	bListensForResearch = true;
}

void AQRCharacter::HandleFieldCraft(FName RecipeId, const TArray<FName>& OutputItemIds)
{
	if (RecipeId==TEXT("RC_HAND_FIBER_SLING") && Inventory && Inventory->EquippedBackpack &&
		Inventory->EquippedBackpack->Definition && Inventory->EquippedBackpack->Definition->ItemId==TEXT("PACK_FIBER_SLING"))
		NotifyHUD(FText::FromString(TEXT("Fiber sling ready. Press I to see your nine extra cells.")));
	if (RecipeId!=TEXT("RC_HAND_STONE_PICK") || !OutputItemIds.Contains(FName(TEXT("TOL_STONE_PICK")))) return;
	auto* GM = GetWorld() ? GetWorld()->GetAuthGameMode<AQRGameMode>() : nullptr;
	if (!GM || GM->bCreativeMode || GM->IsMissionComplete(TEXT("FIELD_STONE_PICK"))) return;
	GM->CompleteMission(TEXT("FIELD_STONE_PICK"));
	NotifyHUD(FText::FromString(TEXT("Stone pick crafted. You can now mine ore.")));
}

void AQRCharacter::HandleInvItemAdded(UQRItemInstance* Item, int32 /*SlotIndex*/)
{
	if (Item && Item->Definition) NoteItemDiscovered(Item->Definition->ItemId);
}

void AQRCharacter::HandleInvQuantityAdded(FName ItemId, int32 /*Delta*/)
{
	NoteItemDiscovered(ItemId);
}

void AQRCharacter::NoteItemDiscovered(FName ItemId)
{
	if (!HasAuthority() || ItemId.IsNone() || !GetWorld()) return;
	if (ItemId==TEXT("MAT_GLASSBARK_LOG") || ItemId==TEXT("MAT_SMOKEBARK_LOG") ||
		ItemId==TEXT("MAT_ASTERBARK_LOG") || ItemId==TEXT("MAT_SLAGROOT_LOG") ||
		ItemId==TEXT("MAT_VELVETSPINE_LOG"))
	{
		if (auto* GM = GetWorld()->GetAuthGameMode<AQRGameMode>())
		{
			if (!GM->bCreativeMode && !GM->IsMissionComplete(TEXT("FIELD_FIRST_LOG")))
			{
				GM->CompleteMission(TEXT("FIELD_FIRST_LOG"));
				if (!IsHeldForWorldBuild()) NotifyHUD(FText::FromString(TEXT("First timber collected.")));
			}
		}
	}
	const AGameStateBase* GS = GetWorld()->GetGameState();
	if (UQRResearchComponent* Research = GS ? GS->FindComponentByClass<UQRResearchComponent>() : nullptr)
	{
		Research->NotifyItemDiscovered(ItemId);
	}
}

void AQRCharacter::HandleTechNodeUnlocked(FName NodeId)
{
	if (!IsLocallyControlled() || !GetWorld()) return;
	const AGameStateBase* GS = GetWorld()->GetGameState();
	const UQRResearchComponent* Research = GS ? GS->FindComponentByClass<UQRResearchComponent>() : nullptr;
	const UQRTechNode* Node = Research ? Research->GetNodeDefinition(NodeId) : nullptr;
	const FText Name = (Node && !Node->DisplayName.IsEmpty()) ? Node->DisplayName : FText::FromName(NodeId);

	bool bByHand = false;
	if (Node && HandCrafting)
	{
		for (const FName& RecipeId : Node->UnlockedRecipeIds)
		{
			if (HandCrafting->IsRecipeForThisStation(RecipeId)
				&& HandCrafting->GetRecipe(RecipeId)
				&& HandCrafting->GetRecipe(RecipeId)->RequiredStation.IsValid())
			{
				bByHand = true;
				break;
			}
		}
	}
	FText Msg;
	if (bByHand)
	{
		Msg = FText::Format(NSLOCTEXT("QR", "NewIdeaHand", "New idea: {0}. Press B to craft it by hand."), Name);
	}
	else if (Node && Node->UnlockedStationIds.Num() > 0)
	{
		Msg = FText::Format(NSLOCTEXT("QR", "NewIdeaBuild", "New idea: {0}. Press B and choose Build... to see your plans."), Name);
	}
	else
	{
		Msg = FText::Format(NSLOCTEXT("QR", "ResearchDone", "Research complete: {0}. New recipes at the bench."), Name);
	}
	NotifyHUD(Msg, EQRNote::Good);
}

void AQRCharacter::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	// Third-person locomotion loop (single-node) -- cheap velocity-edge
	// swap, and only when the mesh is in single-node mode (an authored
	// AnimBP owns the body otherwise).
	TickThirdPersonAnim();

	// Held item: recoil decay, gather reach, tool swing and the hotbar's
	// lower / raise, composed once per frame (QRCharacterTools.cpp).
	UpdateHeldPose(DeltaTime);

	// View-recoil recovery — after the burst pauses, walk the camera pitch
	// back down by the accumulated climb (Tarkov-style). The grace delay
	// stops recovery from fighting the climb mid-burst; the recovery rate
	// eases the muzzle home instead of snapping. If the player moves the
	// mouse during recovery their input still applies on top — we only
	// remove what the recoil added.
	if (IsLocallyControlled() && AccumulatedViewRecoilPitch > KINDA_SMALL_NUMBER)
	{
		TimeSinceLastShot += DeltaTime;
		if (TimeSinceLastShot >= ViewRecoilRecoveryDelay)
		{
			const float Step = FMath::Min(
				AccumulatedViewRecoilPitch,
				ViewRecoilRecoverySpeed * DeltaTime);
			AddControllerPitchInput(Step);   // positive = down
			AccumulatedViewRecoilPitch -= Step;
		}
	}

	// Update encumbrance state
	if (Inventory)
	{
		bool bOver = Inventory->IsOverEncumbered();
		if (bOver != bIsOverEncumbered)
		{
			bIsOverEncumbered = bOver;
			RefreshMovementSpeed();
		}
	}

	// Injuries / exhaustion change speed over time, and a guest's sprint that
	// becomes blocked mid-run (exhausted, over-encumbered) must end.
	MoveSpeedRefreshAccum += DeltaTime;
	if (MoveSpeedRefreshAccum >= 0.25f)
	{
		MoveSpeedRefreshAccum = 0.0f;
		RefreshMovementSpeed();
		ListenForResearch();
		// Continue applies the saved mode after BeginPlay.
		if (Inventory) Inventory->bNeedsFreeCells = !AQRGameState::IsCreativeMode(this);
	}

	// Interaction scan (local only)
	if (IsLocallyControlled())
		ScanForInteractable();
	if (bStudying) TickFieldStudy(DeltaTime);
	if (IsLocallyControlled()) SettleEyes(DeltaTime);
	if (HasAuthority()) TickFirstNight(DeltaTime);

	// Full-auto fire — when the trigger is held on a full-auto weapon,
	// poll once a tick. TryFireWeapon is cadence-gated so this only
	// actually shoots at the weapon's RPM, no matter how fast Tick runs.
	if (IsLocallyControlled() && bFireHeld && Weapon && Weapon->IsFullAuto())
	{
		TryFireWeapon();
	}

	// A menu opened with RMB or a lean key down can swallow the release.
	if (IsLocallyControlled() && (bUseStartedADS || bLeanLeftHeld || bLeanRightHeld) && IsMenuBlockingHotbar())
	{
		if (bUseStartedADS) TryUseHeld(false);
		bLeanLeftHeld = bLeanRightHeld = false;
		UpdateLeanInput();
	}

	UpdateSprint(DeltaTime);
	TickFootsteps(DeltaTime);
	TickBiome(DeltaTime);
	if (IsLocallyControlled()) PushReticle();
}

void AQRCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	// One answer, asked for now and then: no input action of its own.
	if (PlayerInputComponent) PlayerInputComponent->BindKey(EKeys::Y, IE_Pressed, this, &AQRCharacter::OnNightKeyPressed);

	// UE calls SetupPlayerInputComponent BEFORE BeginPlay, so any input
	// actions that BeginPlay would fill in via UQRInputDefaults::Apply
	// don't exist yet — every if (MoveAction) BindAction below would
	// no-op. Apply here so the action UPROPERTYs are populated before
	// we bind to them. Apply is idempotent (BeginPlay calls it too).
	UQRInputDefaults::Apply(this);

	if (UEnhancedInputComponent* EI = CastChecked<UEnhancedInputComponent>(PlayerInputComponent))
	{
		if (MoveAction)      EI->BindAction(MoveAction,      ETriggerEvent::Triggered, this, &AQRCharacter::Move);
		if (LookAction)      EI->BindAction(LookAction,      ETriggerEvent::Triggered, this, &AQRCharacter::Look);
		if (JumpAction)      EI->BindAction(JumpAction,      ETriggerEvent::Started,   this, &AQRCharacter::HandleJumpPressed);
		if (JumpAction)      EI->BindAction(JumpAction,      ETriggerEvent::Completed, this, &AQRCharacter::HandleJumpReleased);
		if (CrouchAction)    EI->BindAction(CrouchAction,    ETriggerEvent::Started,   this, &AQRCharacter::HandleCrouchPressed);
		if (InteractAction)  EI->BindAction(InteractAction,  ETriggerEvent::Started,   this, &AQRCharacter::TryInteract);
		if (SprintAction)    EI->BindAction(SprintAction,    ETriggerEvent::Started,   this, &AQRCharacter::StartSprint);
		if (SprintAction)    EI->BindAction(SprintAction,    ETriggerEvent::Completed, this, &AQRCharacter::StopSprint);
		if (FireAction)
		{
			// Started = initial trigger pull (every fire mode fires once).
			// Completed = release. Full-auto continuous fire is driven by
			// Tick() polling bFireHeld so we don't depend on a specific
			// Enhanced Input trigger config to deliver per-tick "Triggered"
			// events (default Boolean triggers can fire just once on press).
			EI->BindAction(FireAction, ETriggerEvent::Started,   this, &AQRCharacter::OnFirePressed);
			EI->BindAction(FireAction, ETriggerEvent::Completed, this, &AQRCharacter::OnFireReleased);
		}
		if (ReloadAction)    EI->BindAction(ReloadAction,    ETriggerEvent::Started,   this, &AQRCharacter::TryReload);
		if (LeanLeftAction)  EI->BindAction(LeanLeftAction,  ETriggerEvent::Started,   this, &AQRCharacter::LeanLeftPressed);
		if (LeanLeftAction)  EI->BindAction(LeanLeftAction,  ETriggerEvent::Completed, this, &AQRCharacter::LeanLeftReleased);
		if (LeanRightAction) EI->BindAction(LeanRightAction, ETriggerEvent::Started,   this, &AQRCharacter::LeanRightPressed);
		if (LeanRightAction) EI->BindAction(LeanRightAction, ETriggerEvent::Completed, this, &AQRCharacter::LeanRightReleased);

		if (DropAction)             EI->BindAction(DropAction,             ETriggerEvent::Started, this, &AQRCharacter::OnDropPressed);
		if (CreativeBrowserAction)  EI->BindAction(CreativeBrowserAction,  ETriggerEvent::Started, this, &AQRCharacter::OnCreativeBrowserPressed);
		if (HotbarNextAction)       EI->BindAction(HotbarNextAction,       ETriggerEvent::Started, this, &AQRCharacter::OnHotbarNext);
		if (HotbarPrevAction)       EI->BindAction(HotbarPrevAction,       ETriggerEvent::Started, this, &AQRCharacter::OnHotbarPrev);

		if (UseHeldAction)
		{
			EI->BindAction(UseHeldAction, ETriggerEvent::Started,   this, &AQRCharacter::OnUseHeldPressed);
			EI->BindAction(UseHeldAction, ETriggerEvent::Completed, this, &AQRCharacter::OnUseHeldReleased);
		}
		if (PauseAction)
		{
			EI->BindAction(PauseAction, ETriggerEvent::Started, this, &AQRCharacter::OnPausePressed);
		}
		if (InventoryAction)
		{
			EI->BindAction(InventoryAction, ETriggerEvent::Started, this, &AQRCharacter::OnInventoryPressed);
		}
		if (CodexAction)
		{
			EI->BindAction(CodexAction, ETriggerEvent::Started, this, &AQRCharacter::OnCodexPressed);
		}
		if (MapAction)
		{
			EI->BindAction(MapAction, ETriggerEvent::Started, this, &AQRCharacter::OnMapPressed);
		}
		if (FieldStudyAction)
		{
			EI->BindAction(FieldStudyAction, ETriggerEvent::Started, this, &AQRCharacter::BeginFieldStudy);
			EI->BindAction(FieldStudyAction, ETriggerEvent::Completed, this, &AQRCharacter::EndFieldStudy);
			EI->BindAction(FieldStudyAction, ETriggerEvent::Canceled, this, &AQRCharacter::EndFieldStudy);
		}
		if (CraftAction)
		{
			EI->BindAction(CraftAction, ETriggerEvent::Started, this, &AQRCharacter::OnCraftPressed);
		}
		if (AmmoTypeAction)
		{
			EI->BindAction(AmmoTypeAction, ETriggerEvent::Started, this, &AQRCharacter::CycleArrowType);
		}
		if (WhistleAction)
		{
			EI->BindAction(WhistleAction, ETriggerEvent::Started, this, &AQRCharacter::OnWhistlePressed);
		}

		// Per-slot bindings carry the slot index as a payload, so the same
		// handler routes all 9 keys without 9 trampoline functions.
		for (int32 i = 0; i < HotbarSlotActions.Num(); ++i)
		{
			if (HotbarSlotActions[i])
			{
				EI->BindAction(HotbarSlotActions[i], ETriggerEvent::Started,
					this, &AQRCharacter::OnHotbarSlotInput, i);
			}
		}
	}
}

void AQRCharacter::Move(const FInputActionValue& Value)
{
	FVector2D MovementVector = Value.Get<FVector2D>();
	if (!Controller) return;

	FVector Wish = GetActorForwardVector() * MovementVector.Y + GetActorRightVector() * MovementVector.X;
	// Out in the belt the wind takes part of it. A mount leans for its rider.
	if (!GetAttachParentActor()) Wish = QRWorldEdge::Lean(this, GetActorLocation(), Wish);
	AddMovementInput(Wish);
}

void AQRCharacter::Look(const FInputActionValue& Value)
{
	FVector2D LookVector = Value.Get<FVector2D>();

	// Slow the mouse as the view narrows. Resolve the view component the SAME
	// way SetADS does (FindComponentByClass), so we read the exact instance
	// the ADS state was set on -- the C++ FPView member could be a different
	// component than a BP-added one.
	UQRFPViewComponent* View = CachedView;
	if (!View) View = FindComponentByClass<UQRFPViewComponent>();
	if (View) LookVector *= View->GetLookScale();

	// User sensitivity from the settings widget (persisted + live-pushed).
	LookVector *= MouseSensitivityMult;
	// Pulling the mouse down already pays the climb back.
	if (LookVector.Y > 0.0f) AccumulatedViewRecoilPitch = FMath::Max(0.0f, AccumulatedViewRecoilPitch - float(LookVector.Y));

	AddControllerYawInput(LookVector.X);
	AddControllerPitchInput(LookVector.Y);
}

void AQRCharacter::ScanForInteractable()
{
	if (!FirstPersonCamera) return;

	FVector Start = FirstPersonCamera->GetComponentLocation();
	// The camera is already ~1.7 m above a 20 cm stone. Give
	// ground resources enough horizontal reach without extending other actions.
	const float Reach=FMath::Max(InteractDistance,325.f);
	FVector End = Start + FirstPersonCamera->GetForwardVector() * Reach;

	FHitResult Hit;
	FCollisionQueryParams Params;
	Params.AddIgnoredActor(this);

	bool bHit = GetWorld()->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, Params);

	// Walk-through gatherables answer only the QRInteract channel. Take
	// that hit when it is nearer than whatever Visibility hit, so a plant
	// behind a wall still can't be gathered through it.
	FHitResult NodeHit;
	if (GetWorld()->LineTraceSingleByChannel(NodeHit, Start, End,
			AQRHarvestableBase::InteractTraceChannel, Params)
		&& NodeHit.GetActor()
		&& (!bHit || NodeHit.Distance <= Hit.Distance + 1.0f))
	{
		Hit  = NodeHit;
		bHit = true;
	}

	AActor* NewInteractable = bHit ? Hit.GetActor() : nullptr;
	if (bHit && Hit.Distance>InteractDistance &&
		(!Cast<AQRHarvestableBase>(NewInteractable) || Cast<AQRWaterSource>(NewInteractable)))
		NewInteractable=nullptr;

	if (NewInteractable != CurrentInteractable.Get())
	{
		CurrentInteractable = NewInteractable;
		if (NewInteractable) OnInteractableFound(NewInteractable);
		UpdateInteractPrompt(NewInteractable);
	}
	else if (NewInteractable && GetWorld()->GetTimeSeconds() - LastPromptRefreshTime >= 0.5f)
	{
		// Same focus: re-read twice a second so a node that regrows (or a
		// crate another player empties) under the crosshair updates.
		UpdateInteractPrompt(NewInteractable);
	}
}

void AQRCharacter::TryInteract()
{
	if (AreControlsLocked()) return;
	if (UQRMountHusbandryComponent::HandleInteractKey(this)) return;   // F while riding: get off
	if (SettlementPanel && SettlementPanel->IsInViewport()) { SettlementPanel->Close(); return; }
	// F while an interaction overlay is open closes it (toggle) and
	// restores game input. Without this the bench stacked a fresh widget
	// per press and the dialogue overlay had no exit at all.
	if ((CraftingWidgetOpen && CraftingWidgetOpen->IsInViewport()) ||
		(ResearchWidgetOpen && ResearchWidgetOpen->IsInViewport()) ||
		(DialogueWidgetOpen && DialogueWidgetOpen->IsInViewport()) ||
		(ColonistTalkOpen   && ColonistTalkOpen->IsInViewport()))
	{
		if (CraftingWidgetOpen) CraftingWidgetOpen->RemoveFromParent();
		if (ResearchWidgetOpen) ResearchWidgetOpen->RemoveFromParent();
		if (DialogueWidgetOpen) DialogueWidgetOpen->RemoveFromParent();
		if (ColonistTalkOpen)   ColonistTalkOpen->RemoveFromParent();
		CraftingWidgetOpen = nullptr;
		ResearchWidgetOpen = nullptr;
		DialogueWidgetOpen = nullptr;
		ColonistTalkOpen   = nullptr;
		if (APlayerController* PC = Cast<APlayerController>(GetController()))
		{
			if (PC->IsLocalController())
			{
				QRUIInput::ReturnToGame(PC);
			}
		}
		return;
	}

	ScanForInteractable();
	// The rope in hand: F does what the prompt offers; with none on screen it lets go.
	const APlayerController* Keys = Cast<APlayerController>(GetController());
	const AQRHUD* Shown = Keys ? Cast<AQRHUD>(Keys->GetHUD()) : nullptr;
	if (!(Build && Build->bBuildModeActive)
		&& AQRDragSled::HandleInteractKey(this, Shown && Shown->IsPrompting() ? CurrentInteractable.Get() : nullptr)) return;
	if (!CurrentInteractable.IsValid()) return;

	auto* Frame=Cast<AQRFramePiece>(CurrentInteractable.Get());
	if (Build && Build->bBuildModeActive)
	{
		if (!GetTopOpenModal()) NotifyHUD(Build->RequestRemoval(CurrentInteractable.Get()));
		return;
	}
	if (CurrentInteractable->IsA<AQRWashStand>())
	{
		UQRCreatorWidget::OpenInWorld(this,/*bFirstTime*/ false);
		return;
	}
	// Crouched, F at a power piece shows its whole grid instead of the switch.
	if (const AQRPowerPiece* Power=Cast<AQRPowerPiece>(CurrentInteractable.Get()); Power && bIsCrouched)
	{
		UQRPowerSheetWidget::Open(this,Power);
		return;
	}
	// A sled opens the same panel; crouched, F takes its rope instead.
	if ((Frame && Frame->IsTerminal()) || CurrentInteractable->IsA<AQRDepotActor>()
		|| (CurrentInteractable->IsA<AQRDragSled>() && !bIsCrouched))
	{
		auto* PC=Cast<APlayerController>(GetController());
		if (PC && PC->IsLocalController() && !GetTopOpenModal())
		{
			SettlementPanel=CreateWidget<UQRSettlementWidget>(PC,UQRSettlementWidget::StaticClass());
			if (!SettlementPanel) return;
			SettlementPanel->AddToViewport(225);
			SettlementPanel->OpenAt(CurrentInteractable.Get());
			QRUIInput::EnterUI(PC,SettlementPanel.Get());
		}
		return;
	}

	// Client-side: if the focus is a crafting bench, open the local UI.
	// This is purely cosmetic; the queue/cancel buttons inside the
	// widget call into the component which RPCs the server.
	// W5 / F10-7: unsafe water at a fire station boils instead -- checked
	// here, before the menu opens and returns, so F reaches DoInteract.
	if (CraftingWidgetClass && !WantsToBoilAt(Cast<AQRCraftingBench>(CurrentInteractable.Get())))
	{
		if (AQRCraftingBench* Bench = Cast<AQRCraftingBench>(CurrentInteractable.Get()))
		{
			APlayerController* PC = Cast<APlayerController>(GetController());
			if (PC && PC->IsLocalController() && Bench->IsResearchBench() && ResearchWidgetClass)
			{
				if (UQRResearchWidget* RW = CreateWidget<UQRResearchWidget>(PC, ResearchWidgetClass))
				{
					RW->AddToViewport(/*ZOrder*/ 200);
					RW->Bind(Bench);
					ResearchWidgetOpen = RW;
					QRUIInput::EnterUI(PC, RW);
				}
				return;
			}
			if (PC && PC->IsLocalController())
			{
				UQRCraftingWidget* W = CreateWidget<UQRCraftingWidget>(PC, CraftingWidgetClass);
				if (W)
				{
					W->AddToViewport(/*ZOrder*/ 200);
					W->Bind(Bench);
					CraftingWidgetOpen = W;
					QRUIInput::EnterUI(PC, W);
				}
				return;
			}
		}
	}

	// A living villager: the talk / recruit menu is the whole interaction
	// (no DoInteract -- their empty dialogue component would only open a
	// blank box).
	if (AQRNPCColonist* Col = Cast<AQRNPCColonist>(CurrentInteractable.Get()))
	{
		if (!Col->IsColonistDead())
		{
			APlayerController* PC = Cast<APlayerController>(GetController());
			if (PC && PC->IsLocalController())
			{
				if (UQRColonistTalkWidget* W = CreateWidget<UQRColonistTalkWidget>(PC, UQRColonistTalkWidget::StaticClass()))
				{
					W->AddToViewport(/*ZOrder*/ 150);
					W->Bind(Col);
					ColonistTalkOpen = W;
					QRUIInput::EnterUI(PC, W);
				}
			}
			return;
		}
	}

	// Client-side dialogue overlay: if the focus has a UQRDialogueComponent,
	// mount the dialogue widget locally and let the DoInteract path below
	// actually start the conversation (component lives on the actor,
	// the widget just subscribes to its events). Only when it has a
	// conversation to run: every NPC carries the component, most empty.
	if (DialogueWidgetClass)
	{
		UQRDialogueComponent* Dlg = CurrentInteractable->FindComponentByClass<UQRDialogueComponent>();
		if (Dlg && Dlg->DialogueTable && !Dlg->StartNodeId.IsNone())
		{
			APlayerController* PC = Cast<APlayerController>(GetController());
			if (PC && PC->IsLocalController())
			{
				UQRDialogueWidget* W = CreateWidget<UQRDialogueWidget>(PC, DialogueWidgetClass);
				if (W)
				{
					W->AddToViewport(/*ZOrder*/ 150);
					W->Bind(Dlg);
					DialogueWidgetOpen = W;
					// Cursor + UI input so the Continue button is actually
					// clickable — the bench branch always did this, the
					// dialogue branch never did.
					QRUIInput::EnterUI(PC, W);
				}
			}
		}
	}

	// Trigger interaction on server if client
	if (!HasAuthority())
	{
		// F again on the same thing waits for the first answer.
		AActor* Wanted = CurrentInteractable.Get();
		if (const int32 Number = Wanted && Inventory ? Inventory->Ask(Wanted) : 0) Server_Interact(Number, Wanted);
		return;
	}

	// Authority (single-player / listen host): run the same dispatch the
	// RPC path runs. Previously this only broadcast OnInteract — which
	// has no subscribers — so pickup / loot / dialogue / crash-breach
	// were all dead in single-player.
	DoInteract(CurrentInteractable.Get());
	UpdateInteractPrompt(CurrentInteractable.Get());   // picked up / depleted / looted
}

void AQRCharacter::OnFirePressed()
{
	if (AreControlsLocked()) return;
	// Build mode owns LMB: confirm the ghost placement instead of firing.
	// (Confirm/rotate/exit had NO bindings at all — entering build mode
	// was a one-way trap with an immortal ghost.)
	if (Build && Build->bBuildModeActive)
	{
		if (GetTopOpenModal()) return;
		if (!Build->TryConfirmPlacement() && !Build->LastBlockerReason.IsEmpty())
			NotifyHUD(Build->LastBlockerReason);
		return;
	}
	// A click on the empty part of an open menu falls through to the game:
	// it fired the gun in hand.
	if (IsMenuBlockingHotbar()) return;
	bFireHeld = true;
	if (IsToolSwapping()) return;          // no attacks while the item changes hands
	if (WantsToolSwing())
	{
		TryToolSwing();
		return;
	}
	TryFireWeapon();
}

void AQRCharacter::OnFireReleased()
{
	bFireHeld = false;
}

void AQRCharacter::TryFireWeapon()
{
	if (!Weapon || !FirstPersonCamera) return;
	if (IsToolSwapping()) return;

	// Client-side rate-of-fire pace gate. Keeps full-auto from spamming a
	// Server_Fire RPC + recoil kick every frame, and enforces the bolt /
	// pump cycling delay locally so the feel matches the server cadence.
	// The server independently re-checks cadence in TryFire (anti-cheat).
	const float NowT = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0f;
	if (!Weapon->CanFire())
	{
		// An empty or jammed gun used to do nothing at all when fired.
		if (IsLocallyControlled() && NowT >= NextDryFireNoteTime
			&& Weapon->WeaponState != EQRWeaponState::Holstered
			&& Weapon->WeaponState != EQRWeaponState::Reloading)
		{
			NextDryFireNoteTime = NowT + 1.5f;
			NotifyHUD(Weapon->IsClearingJam() ? NSLOCTEXT("QR", "JamClearing", "Clearing the jam...")
				: Weapon->bIsJammed ? NSLOCTEXT("QR", "FireJammed", "Jammed. Press R to clear it.")
				: NSLOCTEXT("QR", "FireEmpty", "Empty. Press R to reload."), EQRNote::Refused);
		}
		return;
	}
	if (NowT < NextLocalFireTime) return;
	NextLocalFireTime = NowT + Weapon->GetFireIntervalSeconds();

	const FVector  Start   = FirstPersonCamera->GetComponentLocation();
	const FVector  Forward = FirstPersonCamera->GetForwardVector();
	const bool     bMoving = GetVelocity().Size2D() > 50.0f;
	bool           bAimed  = false;
	if (UQRFPViewComponent* View = FindComponentByClass<UQRFPViewComponent>())
	{
		bAimed = View->IsAimSteady();   // from the moment the gun is up, not the button
	}

	// Local cosmetic recoil — kick the held weapon mesh the instant we
	// fire so it reads without waiting for the server round-trip. Gated
	// on CanFire (replicated state) so an empty / jammed gun doesn't kick.
	if (IsLocallyControlled() && Weapon->CanFire())
	{
		const float AimMult = bAimed ? 0.5f : 1.0f;
		ApplyWeaponRecoilKick(
			Weapon->RecoilPitch * AimMult,
			FMath::FRandRange(-Weapon->RecoilYawRandomRange, Weapon->RecoilYawRandomRange) * AimMult);

		// View kick — punch the camera up so each shot moves the screen.
		// Snipers (high RecoilPitch) kick hard; the bigger the round, the
		// bigger the climb. ADS keeps the full kick (you feel the recoil
		// through the scope); hip-fire is scaled a touch lower so spray
		// weapons stay controllable. AddControllerPitchInput is negative
		// for "up". A little random yaw adds life.
		const float ViewKick = Weapon->RecoilPitch * CameraRecoilScale * (bAimed ? 1.0f : 0.8f);
		AddControllerPitchInput(-ViewKick);
		AddControllerYawInput(FMath::FRandRange(-ViewKick, ViewKick) * 0.25f);

		// Track the accumulated climb so Tick can pull the muzzle back
		// down after the burst ends (Tarkov-style recoil recovery).
		// Without this, sustained fire walks the camera up permanently
		// and the player ends up staring at the sky.
		AccumulatedViewRecoilPitch += ViewKick;
		TimeSinceLastShot = 0.0f;
		QRNoise::Struck(this, Weapon->GetNoiseRadiusMeters() * 100.0f);   // their own noise meter
	}

	if (!HasAuthority())
	{
		Server_Fire(Start, Forward, bAimed, bMoving);
		return;
	}

	const FQRFireResult Result = Weapon->TryFireFromTrace(Start, Forward, bAimed, bMoving, /*AmmoInstance*/ nullptr);
	UE_LOG(LogTemp, Log, TEXT("[QRCharacter] TryFireWeapon result: bFired=%d bHit=%d dmg=%.1f"),
		Result.bFired ? 1 : 0, Result.bHitSomething ? 1 : 0, Result.Damage);
	if (Result.bFired) ReportGunNoise();
	if (Result.bFired)
	{
		// Recoil is a local kick on the held weapon mesh — applied in
		// TryFireWeapon above via ApplyWeaponRecoilKick. The camera is
		// deliberately left untouched.

		// Debug-line tracer + hit feedback, OFF by default — the weapon
		// component's replicated Niagara muzzle/tracer/impact FX are the
		// real visuals; these pink lines were dev scaffolding that stayed
		// on top of them.
		if (bDebugTracerLines)
		if (UWorld* W = GetWorld())
		{
			const FVector Muzzle = Start + Forward * 35.0f;
			if (Result.PelletEnds.Num() > 0)
			{
				for (const FVector& End : Result.PelletEnds)
				{
					DrawDebugLine(W, Muzzle, End, FColor(255, 50, 200),
						false, 0.25f, 0, 2.0f);
				}
			}
			else
			{
				// Fallback (shouldn't normally hit): one line.
				const FVector EndPt = Result.bHitSomething
					? Result.HitLocation
					: (Start + Forward * (Weapon->MaxRangeMeters * 100.0f));
				DrawDebugLine(W, Muzzle, EndPt, FColor(255, 50, 200),
					false, 0.25f, 0, 2.0f);
			}
			if (Result.bHitSomething)
			{
				DrawDebugSphere(W, Result.HitLocation, 18.0f, 12,
					FColor::Cyan, false, 1.0f, 0, 2.0f);
			}
		}
	}
}

void AQRCharacter::Server_Fire_Implementation(FVector TraceStart, FVector TraceForward,
	bool bIsAimed, bool bIsMoving)
{
	if (!Weapon || IsToolSwapping()) return;
	// The client names its own muzzle. Believe it only near this pawn's
	// eyes; otherwise fire from where the server has them.
	const FVector Eye = FirstPersonCamera ? FirstPersonCamera->GetComponentLocation()
		: GetActorLocation() + FVector(0.0f, 0.0f, BaseEyeHeight);
	if (FVector::DistSquared(TraceStart, Eye) > FMath::Square(QRCombatRules::MaxMuzzleOffsetCm))
	{
		TraceStart = Eye;
	}
	if (CachedView && !CachedView->IsADS()) bIsAimed = false;   // not without the button
	// Authoritative shot — damage / ammo / FX. Recoil is a local cosmetic
	// kick on the firer's weapon mesh (see TryFireWeapon), not applied here.
	const FQRFireResult Result = Weapon->TryFireFromTrace(TraceStart, TraceForward, bIsAimed, bIsMoving, nullptr);
	if (Result.bFired) ReportGunNoise();
}

void AQRCharacter::ReportGunNoise()
{
	// Gunfire carried no further than a whisper: herds grazed through it.
	UWorld* W = GetWorld();
	if (!W || !Weapon || !Weapon->IsFirearm() || W->GetTimeSeconds() < NextGunNoiseTime) return;
	NextGunNoiseTime = W->GetTimeSeconds() + 0.5;
	AQRWildlifeAIController::ReportDisturbance(W, this, GetActorLocation(),
		Weapon->GetNoiseRadiusMeters() * 100.0f, false);
}

void AQRCharacter::ApplyWeaponRecoilKick(float PitchUnits, float YawUnits)
{
	// Pitch the muzzle up, add a little random yaw + roll for life, and
	// jolt the mesh back toward the camera. Tick decays it all to zero.
	WeaponRecoilRot.Pitch += PitchUnits * WeaponRecoilPitchScale;
	WeaponRecoilRot.Yaw   += YawUnits   * WeaponRecoilPitchScale;
	WeaponRecoilRot.Roll  += YawUnits   * WeaponRecoilPitchScale * 0.5f;
	// -X on the camera-relative held mesh = toward the player.
	WeaponRecoilLoc.X     -= WeaponRecoilKickback;
}

void AQRCharacter::TryReload()
{
	// Build mode owns R: rotate the ghost a quarter turn.
	if (Build && Build->bBuildModeActive)
	{
		if (!GetTopOpenModal()) Build->RotateGhost(90.0f);
		return;
	}
	if (!Weapon) return;
	if (!HasAuthority()) { Server_Reload(); return; }
	DoReload();
}

void AQRCharacter::Server_Reload_Implementation()
{
	DoReload();
}

void AQRCharacter::DoReload()
{
	if (!Weapon || IsToolSwapping()) return;

	// R works a jam loose. It takes a few seconds; the weapon says when it
	// is done.
	if (Weapon->bIsJammed)
	{
		if (!Weapon->IsClearingJam())
		{
			Weapon->BeginClearJam();
			NotifyHUD(NSLOCTEXT("QR", "JamClearing", "Clearing the jam..."));
		}
		return;
	}

	// The timer (or a reload notify) ends it through CompleteReload, which
	// takes the rounds from the inventory in survival (F10-4).
	const EQRReloadResult Did = Weapon->BeginReload();
	if (Did == EQRReloadResult::OtherKind)
	{
		// A magazine holds one kind of round (QRCartridgeRules.h).
		NotifyHUD(FText::Format(NSLOCTEXT("QR", "NoneOfThisKind", "No more {0}. T loads another kind."),
			UQRWeaponComponent::KindName(Weapon->GetLoadedKind())), EQRNote::Refused);
	}
	if (Did == EQRReloadResult::NoAmmo)
	{
		const FName AmmoId = Weapon->GetReloadAmmoId();
		const UQRItemDefinition* AmmoDef = UQRItemDefinition::FindById(AmmoId);
		const FText AmmoName = (AmmoDef && !AmmoDef->DisplayName.IsEmpty())
			? AmmoDef->DisplayName : FText::FromName(AmmoId);
		NotifyHUD(FText::Format(NSLOCTEXT("QR", "NoAmmo", "No {0}."), AmmoName), EQRNote::Refused);
	}
}

void AQRCharacter::HandleWeaponAmmoChanged(int32 Remaining)
{
	if (IsLocallyControlled()) RefreshScopeView();   // a guest's parts arrive after the hand
	if (!HasAuthority() || !Weapon || Weapon->IsAmmoFree()) return;
	if (UQRItemInstance* Hand = LastConfiguredHand.Get())
	{
		Hand->LoadedRounds = FMath::Max(0, Remaining);
	}
}

void AQRCharacter::ConfigureWeaponForHand(UQRItemInstance* HandInst, const UQRItemDefinition* HandDef)
{
	if (!Weapon || !HandDef) return;

	StopAiming();

	// Fire mode, rate of fire, magazine size and ammo id for this gun
	// (name-based until the armory DataTable is wired into C++). Runs on
	// the owning client too so its hold-to-fire cadence matches.
	Weapon->CancelReload();   // an in-flight reload belonged to the previous gun
	Weapon->ConfigureForWeaponId(HandDef->ItemId);
	if (!HasAuthority()) return;

	// A1/A2: creative (read at use time from the replicated game state,
	// F10-10) never spends ammo; nor does a gun with no ammo id (F10-5).
	Weapon->bUnlimitedAmmo = AQRGameState::IsCreativeMode(this) || Weapon->AmmoItemId.IsNone();
	Weapon->BindItemInstance(HandInst);   // its own fouling, parts and jam
	if (Weapon->IsAmmoFree())
	{
		Weapon->CurrentAmmo = Weapon->MagazineCapacity;
	}
	else
	{
		// F10-3: this gun's own magazine. A never-loaded gun (-1) comes
		// with a full magazine, like a weapon found loaded; one from the
		// bench has been given an empty one (UQRCraftingComponent).
		if (HandInst && HandInst->LoadedRounds < 0)
		{
			HandInst->LoadedRounds = Weapon->MagazineCapacity;
		}
		Weapon->CurrentAmmo = HandInst
			? FMath::Clamp(HandInst->LoadedRounds, 0, Weapon->MagazineCapacity)
			: 0;
	}
	// A jam stays in the gun: putting it away and drawing it again used to
	// clear it.
	Weapon->WeaponState = Weapon->bIsJammed ? EQRWeaponState::Jammed
		: (Weapon->CurrentAmmo > 0 || !Weapon->UsesAmmo()) ? EQRWeaponState::Ready : EQRWeaponState::Empty;
}

void AQRCharacter::Server_Interact_Implementation(int32 Number, AActor* Target)
{
	if (!Inventory || !Inventory->Accept(Number)) return;
	if (!Target)
	{
		// It was there on the guest's screen and is gone here.
		if (QRFirstCome::Beaten(nullptr, this)) NotifyHUD(QRFirstCome::Line(), EQRNote::Refused);
		return;
	}
	if (WithinInteractReach(Target)) DoInteract(Target);
}

// Resolve an item id to its definition (sync load if needed). Used by the
// harvest branch to turn yield ids into inventory stacks.
static const UQRItemDefinition* QRResolveItemDefinition(FName ItemId)
{
	return UQRItemDefinition::FindById(ItemId);
}

void AQRCharacter::RequestColonistTalk(AQRNPCColonist* Colonist, uint8 Cmd)
{
	if (!Colonist) return;
	if (HasAuthority()) DoColonistTalk(Colonist, Cmd);
	else if (const int32 Number = Inventory ? Inventory->Ask(Colonist) : 0) Server_ColonistTalk(Number, Colonist, Cmd);
}

void AQRCharacter::Server_ColonistTalk_Implementation(int32 Number, AQRNPCColonist* Colonist, uint8 Cmd)
{
	if (Inventory && Inventory->Accept(Number)) DoColonistTalk(Colonist, Cmd);
}

void AQRCharacter::DoColonistTalk(AQRNPCColonist* Colonist, uint8 Cmd)
{
	// Same reach as the menu's own auto-close, plus lag slack.
	if (!Colonist || Cmd > static_cast<uint8>(EQRColonistTalkCmd::NextRole) ||
		FVector::Dist(Colonist->GetActorLocation(), GetActorLocation()) > 1000.0f)
	{
		return;
	}
	ReplyFrom(Colonist, Colonist->HandleTalk(this, static_cast<EQRColonistTalkCmd>(Cmd)));
}

void AQRCharacter::ReplyFrom(AQRNPCColonist* Colonist, const FText& Reply)
{
	if (IsLocallyControlled()) ShowColonistReply(Colonist, Reply);
	else                       Client_ColonistReply(Colonist, Reply);
}

void AQRCharacter::Client_ColonistReply_Implementation(AQRNPCColonist* Colonist, const FText& Reply)
{
	ShowColonistReply(Colonist, Reply);
}

void AQRCharacter::ShowColonistReply(AQRNPCColonist* Colonist, const FText& Reply)
{
	if (ColonistTalkOpen && ColonistTalkOpen->IsInViewport() && ColonistTalkOpen->GetColonist() == Colonist)
	{
		ColonistTalkOpen->ShowReply(Reply);
	}
}

void AQRCharacter::DoInteract(AActor* Target)
{
	if (!Target) return;
	OnInteract.Broadcast(Target);
	if (Target->Implements<UQRInteractable>() && IQRInteractable::Execute_CanInteract(Target, this))
	{
		IQRInteractable::Execute_Interact(Target, this);
		return;
	}
	if (auto* Rack = Cast<AQRArmoryRackActor>(Target))
	{
		FText Said;
		Rack->PlayerUse(this, Said);
		NotifyHUD(Said);
		return;
	}
	if (auto* Bed = Cast<AQRFarmPlotActor>(Target))
	{
		Bed->UseBy(this);
		return;
	}
	if (auto* Frame=Cast<AQRFramePiece>(Target))
	{
		if (GetDistanceTo(Frame)<=InteractDistance+130.f)
		{
			if (Frame->Unfinished()) Frame->BuildWall(.5f,6.f);
			else if (Frame->NeedsRepair())
			{
				if (Frame->RepairWall(Inventory))
					AQRNPCColonist::ReportService(GetWorld(),EQRNPCRole::Engineer,
						Frame->RepairPart()==TEXT("MAT_STONE_CHUNK") ? FName(TEXT("Stone")) : FName(TEXT("Logs")));
				else NotifyHUD(FText::FromString(FString(TEXT("Repair needs one "))+FQRItemCatalog::DisplayNameOf(Frame->RepairPart()).ToString()));
			}
		}
		if (Frame->PlanId()==AQRFramePiece::LampId() && GetDistanceTo(Frame)<=InteractDistance+110.f)
			Frame->SetLampOff(!Frame->LampOff());
		if (Frame->IsDoor() && GetDistanceTo(Frame)<=InteractDistance+130.f && !Frame->ToggleDoor())
			NotifyHUD(FText::FromString(TEXT("Clear the doorway first.")));
		return;
	}
	if (auto* Shelter=Cast<AQRFieldShelter>(Target))
	{
		RestAtShelter(Shelter);
		return;
	}

	// Auto-start a conversation if the target has a UQRDialogueComponent.
	// Reflective lookup avoids a hard module dep on the dialogue header
	// here — anything subscribed to OnInteract can still handle the event
	// however it likes; this is just the default convenience for the
	// most common case (NPC with dialogue).
	UActorComponent* DlgComp = Target->IsA<AQRNPCColonist>() ? nullptr   // talk menu instead
		: Target->FindComponentByClass(UQRDialogueComponent::StaticClass());
	if (DlgComp)
	{
		if (UQRDialogueComponent* Dialogue = Cast<UQRDialogueComponent>(DlgComp))
		{
			Dialogue->StartConversation(this);
		}
	}

	// Auto-loot if the target carries a UQRLootContainerComponent.
	if (UActorComponent* LootComp = Target->FindComponentByClass(
		UQRLootContainerComponent::StaticClass()))
	{
		if (UQRLootContainerComponent* Container = Cast<UQRLootContainerComponent>(LootComp))
		{
			const TMap<FName, int32> Before = CountCarried();
			if (!Container->TryLoot(this))
			{
				NotifyHUD(QRFirstCome::Beaten(Target, this) ? QRFirstCome::Line()
					: NSLOCTEXT("QR", "LootSearched", "Already searched."), EQRNote::Refused);
			}
			else
			{
				QRFirstCome::Took(Target, this);
				FString Line = DescribeGain(Before);
				if (Container->Spilled > 0)
					Line += FString(Line.IsEmpty() ? TEXT("") : TEXT("   /   ")) + TEXT("No room: the rest is on the ground.");
				if (Line.IsEmpty()) NotifyHUD(NSLOCTEXT("QR", "LootEmpty", "Empty."));
				else NotifyHUD(FText::FromString(Line), EQRNote::PickedUp);
			}
		}
	}

	// Auto-pickup if the target is an AQRWorldItem (dropped / placed item).
	if (AQRWorldItem* WorldItem = Cast<AQRWorldItem>(Target))
	{
		// Read before the pickup: a taken item is destroyed.
		const FString Name = FQRItemCatalog::DisplayNameOf(WorldItem->ItemId).ToString();
		WorldItem->TryPickup(this);
		const int32 Took = WorldItem->LastTaken;
		if (Took > 0)
		{
			QRFirstCome::Took(Target, this);
			FString Line = FString::Printf(TEXT("+%d %s"), Took, *Name);
			if (WorldItem->LastLeft > 0) Line += FString::Printf(TEXT(".  No room for the other %d."), WorldItem->LastLeft);
			NotifyHUD(FText::FromString(Line), EQRNote::PickedUp);
		}
		else if (WorldItem->LastPickup == EQRInventoryResult::TooHeavy)
		{
			NotifyHUD(NSLOCTEXT("QR", "PickupHeavy", "Too heavy: drop something first."), EQRNote::Refused);
		}
		else if (Inventory && Inventory->bNeedsFreeCells && Inventory->HasUnplacedItem())
		{
			// Free cells may be in plain sight: say what is in the way.
			NotifyHUD(NSLOCTEXT("QR", "PickupSpaceOwed",
				"Something you carry still needs space (see the inventory, I). Stow or drop it first."), EQRNote::Refused);
		}
		else
		{
			NotifyHUD(FText::Format(NSLOCTEXT("QR", "PickupNoRoom", "No room for the {0}."), FText::FromString(Name)), EQRNote::Refused);
		}
	}

	// Remnant site: E studies it for Remnant research points (once per
	// site per game day). The sites had no interaction at all.
	if (AQRRemnantSite* Site = Cast<AQRRemnantSite>(Target))
	{
		FText Msg;
		Site->TryStudy(this, Msg);
		if (!Msg.IsEmpty()) NotifyHUD(Msg);
	}

	// Harvestable flora / ore: F gathers. Harvest() had no caller, so no plant in
	// the game could be gathered. Pick the held tool's tag that satisfies
	// one of the node's yields (a heavy axe also works as an axe), harvest
	// once, and put the yield in the pack; overflow drops at the feet.
	// W5: boil at a fire station (TryInteract skipped the menu for this).
	if (AQRCraftingBench* Bench = Cast<AQRCraftingBench>(Target))
	{
		if (WantsToBoilAt(Bench))
		{
			UQRItemInstance* Held = Inventory->HandSlot;
			Held->bLiquidSafe = true;
			RecordCampTask(TEXT("FIELD_WATER"));
			Inventory->OnInventoryChanged.Broadcast();   // labels
			NotifyHUD(FText::Format(NSLOCTEXT("QR", "BoiledWater", "Boiled the water ({0} mL). Safe to drink."),
				FText::AsNumber(Held->LiquidML)));
		}
	}

	// Water first (F10-6): a pool is a harvestable with no yields, and the
	// generic branch below answered every drink "Nothing usable this time."
	if (AQRWaterSource* Water = Cast<AQRWaterSource>(Target))
	{
		InteractWithWater(Water);
	}
	else if (AQRHarvestableBase* Node = Cast<AQRHarvestableBase>(Target))
	{
		if (!Node->CanBeHarvested())
		{
			NotifyHUD(QRFirstCome::Beaten(Node, this) ? QRFirstCome::Line()
				: NSLOCTEXT("QR", "HarvestDepleted", "Picked clean. It will grow back."));
		}
		else
		{
			const UQRItemDefinition* HeldDef =
				(Inventory && Inventory->HandSlot && !Inventory->HandSlot->IsBroken())
					? Inventory->HandSlot->Definition.Get() : nullptr;
			TArray<FGameplayTag> HeldTools;
			QRHeldToolTags(HeldDef, HeldTools);

			const bool bTree = QRIsTreeNode(Node);
			if (bTree) QRGateTreeYields(Node);

			// F is the hands (2026-12-18): it takes what comes off by hand.
			// Logs, ore, bark and resin come from swinging the right tool
			// (left click, QRCharacterTools.cpp).
			FGameplayTag SwingTag;     // a held tool that would work here
			FGameplayTag MissingTool;
			bool bHasBareHandYield = false;
			for (const FQRHarvestYield& Y : Node->HarvestYields)
			{
				if (!Y.RequiredToolTag.IsValid()) { bHasBareHandYield = true; continue; }
				bool bHave = false;
				for (const FGameplayTag& T : HeldTools)
				{
					if (T.MatchesTag(Y.RequiredToolTag)) { bHave = true; break; }
				}
				if (bHave && !SwingTag.IsValid()) SwingTag = Y.RequiredToolTag;
				if (!bHave && !MissingTool.IsValid()) MissingTool = Y.RequiredToolTag;
			}
			const FText SwingHint = FText::Format(NSLOCTEXT("QR", "SwingHint",
				"Swing it: left click to {0} with the {1}."),
				Node->GetInteractVerb().ToLower(),
				HeldDef && !HeldDef->DisplayName.IsEmpty() ? HeldDef->DisplayName : NSLOCTEXT("QR", "SwingTool", "tool"));

			// Bare hands on a tree: snap off a few dead twigs (no charge
			// spent), twice per tree; the rest of the tree needs tools.
			TArray<FQRHarvestYield> Got;
			bool bHandPicked = false;
			bool bTwigsDone = false;
			if (bTree)
			{
				if (TreeHandPicks.Num() > 256)
				{
					for (auto It = TreeHandPicks.CreateIterator(); It; ++It)
					{
						if (!It->Key.IsValid()) It.RemoveCurrent();
					}
				}
				int32& Picks = TreeHandPicks.FindOrAdd(TWeakObjectPtr<AActor>(Node));
				if (Picks >= 2)
				{
					bTwigsDone = true;
				}
				else
				{
					++Picks;
					FQRHarvestYield Twigs;
					Twigs.ItemId      = FName(TEXT("MAT_BRANCH"));
					Twigs.MinQuantity = FMath::RandRange(1, 2);
					Twigs.MaxQuantity = Twigs.MinQuantity;
					Got.Add(Twigs);
				}
				bHandPicked = true;
			}
			else if (bHasBareHandYield)
			{
				Got = Node->Harvest(FGameplayTag(), 1.0f);
			}
			if (Got.Num() > 0 && !bHandPicked) Node->OnHarvest(this);
			if (Got.Num() > 0) QRFirstCome::Took(Node, this);

			TArray<FString> Received;
			int32 Dropped = 0;
			const int32 Gathered = GrantHarvestYields(Node, Got, bTree, Received, Dropped);
			const auto* Rock=Cast<AQRMineralNode>(Node);
			const EQRNote Kind = (Gathered<=0 && Dropped<=0) ? EQRNote::Plain
				: (bTree || (Rock && Rock->Kind==EQRNodeKind::Sticks)) ? EQRNote::GatheredWood
				: (Rock && Rock->Kind!=EQRNodeKind::Fiber) ? EQRNote::GatheredStone : EQRNote::GatheredLeaves;
			const FString Full = Dropped>0 ? FString::Printf(TEXT("Pack full: %d at your feet."),Dropped) : FString();
			if (bTwigsDone)
			{
				NotifyHUD(SwingTag.IsValid() ? SwingHint : NSLOCTEXT("QR", "TreeBareHandsDone",
					"No more dead twigs in reach. Logs need an axe; bark and resin need a cutting edge (knap a stone flake)."));
			}
			else if (bHandPicked && Gathered > 0)
			{
				NotifyHUD(FText::Format(NSLOCTEXT("QR", "TreeTwigs",
					"Snapped off {0} dead twig(s). An axe takes logs; a stone flake strips bark and resin."),
					FText::AsNumber(Gathered)), Kind);
				if (!Full.IsEmpty()) NotifyHUD(FText::FromString(Full));
			}
			else if (Gathered > 0 || Dropped > 0)
			{
				if (!Full.IsEmpty()) Received.Add(Full);
				NotifyHUD(FText::FromString(FString::Join(Received,TEXT("   /   "))), Kind);
			}
			else if (Dropped==0 && SwingTag.IsValid())
			{
				NotifyHUD(SwingHint);
			}
			else if (Dropped==0 && MissingTool.IsValid() && !bHasBareHandYield)
			{
				const FString ToolName = MissingTool.ToString().RightChop(5);   // "Tool.Axe" -> "Axe"
				const FText Hint =
					ToolName == TEXT("Knife")   ? NSLOCTEXT("QR", "NeedKnife", "Needs a cutting edge. Knap a stone flake (B).") :
					ToolName == TEXT("Axe")     ? NSLOCTEXT("QR", "NeedAxe", "Needs an axe. Haft a stone axe (B).") :
					ToolName == TEXT("Pickaxe") ? NSLOCTEXT("QR", "NeedPick", "Needs a pick. Haft a stone pick (B).") :
					FText::Format(NSLOCTEXT("QR", "HarvestNeedsTool", "Needs tool: {0}"), FText::FromString(ToolName));
				NotifyHUD(Hint);
			}
			else if (Dropped==0)
			{
				NotifyHUD(NSLOCTEXT("QR", "HarvestNothing", "Nothing usable this time."));
			}
		}
	}

	// Tool-gated crash site: F with the required tool in the pack breaches
	// the interior and scatters its held-back loot. Without it, tell the
	// player what they need (the tool is a key, not a consumable).
	if (AQRCrashSiteActor* Crash = Cast<AQRCrashSiteActor>(Target))
	{
		const bool bWasUnlocked = Crash->bUnlocked;
		const bool bMissingTool = !Crash->RequiredToolItemId.IsNone()
			&& (!Inventory || Inventory->CountItem(Crash->RequiredToolItemId) <= 0);
		if (Crash->TryUnlockWithInventory(Inventory))
		{
			if (bWasUnlocked || Crash->RequiredToolItemId.IsNone())
			{
				NotifyHUD(Crash->HasMajorSection() && !Crash->HasRingB()
					? NSLOCTEXT("QR","CrashDeck","Search the lit bays inside and the debris around the hull.")
					: NSLOCTEXT("QR", "CrashPerimeter", "Look for salvage on the ground around the wreck."));
			}
			else
			{
				UE_LOG(LogTemp, Log, TEXT("[QRCharacter] Breached crash site %s"),
					*Crash->ArchetypeId.ToString());
				NotifyHUD(FText::Format(
					NSLOCTEXT("QR", "CrashUnlocked", "{0} is open. What was loose inside lies around it."),
					Crash->GetSiteName()));
			}
		}
		else if (bMissingTool)
		{
			const UQRItemDefinition* Tool = QRResolveItemDefinition(Crash->RequiredToolItemId);
			NotifyHUD(FText::Format(
				NSLOCTEXT("QR", "CrashLocked", "Sealed. Requires: {0}"),
				Tool && !Tool->DisplayName.IsEmpty() ? Tool->DisplayName : FText::FromName(Crash->RequiredToolItemId)));
		}
		else
		{
			NotifyHUD(NSLOCTEXT("QR", "CrashRetry", "Salvage unavailable. Try searching again."));
		}
	}
}

bool AQRCharacter::IsSlaked() const
{
	return Survival && Survival->Thirst >= Survival->MaxThirst - 0.5f;
}

UQRItemInstance* AQRCharacter::FindWorkingWaterFilter() const
{
	if (!Inventory) return nullptr;
	static const FName FilterId(TEXT("EQP_WATER_FILTER"));
	auto Works = [](const UQRItemInstance* I)
	{
		return I && I->IsValid() && I->Definition && I->Definition->ItemId == FilterId && !I->IsBroken();
	};
	if (Works(Inventory->HandSlot))    return Inventory->HandSlot;
	if (Works(Inventory->OffhandSlot)) return Inventory->OffhandSlot;
	for (UQRItemInstance* I : Inventory->Items)
	{
		if (Works(I)) return I;
	}
	return nullptr;
}

void AQRCharacter::InteractWithWater(AQRWaterSource* Water)
{
	if (!Water || !Inventory) return;
	if (const AQRWaterSource_Runoff* Creek = Cast<AQRWaterSource_Runoff>(Water))
	{
		if (!Creek->WithinReach(GetActorLocation(), InteractDistance)) return;
	}
	UQRItemInstance* Filter = FindWorkingWaterFilter();
	const bool bFiltered = Filter != nullptr;

	// Filter wear (W3): one point per filtered fill or drink, when the
	// filter tracks durability. A worn-out filter stays in the pack as
	// broken (FindWorkingWaterFilter skips it) until it's repaired.
	auto WearFilter = [this, Filter]()
	{
		if (!Filter || !Filter->Definition || Filter->Definition->MaxDurability <= 0.0f) return;
		Filter->ApplyDurabilityDamage(1.0f);
		if (Filter->IsBroken())
		{
			NotifyHUD(NSLOCTEXT("QR", "FilterWorn", "Your water filter is worn out."), EQRNote::Refused);
		}
	};

	UQRItemInstance* Held = Inventory->HandSlot;
	const UQRItemDefinition* HeldDef = (Held && Held->IsValid()) ? Held->Definition.Get() : nullptr;
	const int32 Cap = HeldDef ? HeldDef->LiquidCapacityML : 0;

	if (Cap > 0 && Held->LiquidML < Cap)
	{
		// F10-8: a canteen stores volume and a safe flag only, so brine
		// would hydrate at full value once carried. It goes in through a
		// filter (which makes it ordinary safe water) or not at all.
		if (Water->bBrine && !bFiltered)
		{
			NotifyHUD(NSLOCTEXT("QR", "BrineNeedsFilter", "Too salty to carry: needs a filter."), EQRNote::Refused);
			return;
		}
		const bool bNewSafe = bFiltered;
		// Topping up safe water with unsafe water spoils the lot.
		Held->bLiquidSafe = (Held->LiquidML <= 0) ? bNewSafe : (Held->bLiquidSafe && bNewSafe);
		Held->LiquidML    = Cap;
		if (Held->bLiquidSafe) RecordCampTask(TEXT("FIELD_WATER"));
		WearFilter();
		Inventory->OnInventoryChanged.Broadcast();   // hotbar / inspect labels
		NotifyHUD(FText::Format(Held->bLiquidSafe
			? NSLOCTEXT("QR", "VesselFilledSafe", "{0} filled (filtered).")
			: NSLOCTEXT("QR", "VesselFilledUnsafe", "{0} filled: unsafe, boil or filter it."),
			FQRItemCatalog::DisplayNameOf(HeldDef->ItemId)));
		return;
	}

	// Drink straight from the pool. Raw pool water rolls the infection
	// chance; a carried filter makes it safe (and strips brine's salt,
	// as it does for a canteen fill). Raw brine hydrates half as much.
	if (!Survival) return;
	if (IsSlaked())
	{
		NotifyHUD(NSLOCTEXT("QR", "NotThirsty", "You're not thirsty."));
		return;
	}
	const float ML = (Water->bBrine && !bFiltered) ? Water->DrinkML * 0.5f : Water->DrinkML;
	Survival->DrinkWater(ML, bFiltered);
	if (bFiltered) RecordCampTask(TEXT("FIELD_WATER"));
	WearFilter();
	NotifyHUD(bFiltered
		? FText::Format(NSLOCTEXT("QR", "DrankFiltered", "Drank from the {0} (filtered)."), Water->DisplayName)
		: FText::Format(NSLOCTEXT("QR", "DrankRaw", "Drank from the {0}. Unfiltered water can make you sick."), Water->DisplayName));
}

bool AQRCharacter::WantsToBoilAt(const AQRCraftingBench* Bench) const
{
	if (!Bench || !Bench->HasOpenFire() || !Inventory) return false;
	const UQRItemInstance* Held = Inventory->HandSlot;
	const UQRItemDefinition* Def = (Held && Held->IsValid()) ? Held->Definition.Get() : nullptr;
	return Def && Def->LiquidCapacityML > 0 && Held->LiquidML > 0 && !Held->bLiquidSafe;
}

void AQRCharacter::UpdateInteractPrompt(AActor* Target)
{
	if (!IsLocallyControlled()) return;
	if (const UWorld* W = GetWorld()) LastPromptRefreshTime = W->GetTimeSeconds();
	APlayerController* PC = Cast<APlayerController>(GetController());
	AQRHUD* HUD = PC ? Cast<AQRHUD>(PC->GetHUD()) : nullptr;
	if (!HUD) return;

	// A picked-up world item is pending kill but still the weak focus.
	if (!IsValid(Target))
	{
		PendingRest.Reset();
		HUD->HideInteractionPrompt();
		return;
	}

	FText Verb, Name;
	HUD->SetGatherFocus(false);
	bool bShowKey = true;
	if (PendingRest.Get()!=Target) PendingRest.Reset();
	if (Target->Implements<UQRInteractable>())
	{
		// The thing speaks for itself; an animal also has a name to show.
		const AQRWildlifeBase* Animal = Cast<AQRWildlifeBase>(Target);
		Verb = IQRInteractable::Execute_GetInteractPrompt(Target, this);
		if (Animal) Name = Animal->InteractName();
		// Some name the key themselves, in the middle of what they say.
		bShowKey = IQRInteractable::Execute_CanInteract(Target, this) && !Verb.ToString().Contains(TEXT("F: "));
	}
	else if (const auto* Rack = Cast<AQRArmoryRackActor>(Target))
	{
		Verb = Rack->GetUsePrompt(this);
	}
	else if (const auto* Bed = Cast<AQRFarmPlotActor>(Target))
	{
		Verb = Bed->GetInteractVerb(Inventory ? Inventory->HandSlot.Get() : nullptr);
		Name = Bed->GetPromptName();
	}
	else if (const auto* Frame=Cast<AQRFramePiece>(Target))
	{
		if (Frame->Unfinished()) Verb=FText::FromString(FString::Printf(TEXT("Help build  %d%%"),FMath::FloorToInt(Frame->Completion()*100.f)));
		// F on a worn door mends it and moves it in one go.
		else if (Frame->NeedsRepair()) Verb=FText::FromString(FString::Printf(TEXT("%sRepair  %d%%"),
			!Frame->IsDoor() || Frame->Broken() ? TEXT("") : Frame->IsOpen() ? TEXT("Close   /   ") : TEXT("Open   /   "),
			FMath::FloorToInt(Frame->Integrity()*100.f)));
		else if (Frame->IsTerminal()) Verb=FText::FromString(TEXT("Manage"));
		else if (Frame->PlanId()==AQRFramePiece::LampId())
			Verb=FText::FromString(Frame->LampOff() ? TEXT("Turn on") : TEXT("Turn off"));
		else if (Frame->IsDoor()) Verb=FText::FromString(Frame->IsOpen() ? TEXT("Close") : TEXT("Open"));
		else { HUD->HideInteractionPrompt(); return; }
		if (const auto* Plan=AQRFramePiece::Plans().Find(Frame->PlanId())) Name=Plan->DisplayName;
	}
	else if (const auto* Depot=Cast<AQRDepotActor>(Target))
	{
		Verb=FText::FromString(TEXT("Open"));
		Name=Depot->DisplayName;
	}
	else if (Target->IsA<AQRFieldShelter>())
	{
		Verb=FText::FromString(bLiesDown ? TEXT("Get up") : PendingRest.IsValid() && GetWorld()->GetTimeSeconds()<RestConfirmUntil
			? TEXT("Confirm rest") : TEXT("Rest"));
		Name=FText::FromString(Target->IsA<AQRBedroll>() ? TEXT("Woven bedroll") : TEXT("Field shelter"));
	}
	else if (AQRWaterSource* Water = Cast<AQRWaterSource>(Target))
	{
		// Own branch (F10-6): the verb depends on what the viewer holds,
		// which the node's GetInteractVerb() can't see.
		const UQRItemInstance* Held = Inventory ? Inventory->HandSlot.Get() : nullptr;
		const UQRItemDefinition* HeldDef = (Held && Held->IsValid()) ? Held->Definition.Get() : nullptr;
		if (HeldDef && HeldDef->LiquidCapacityML > 0 && Held->LiquidML < HeldDef->LiquidCapacityML)
		{
			Verb = NSLOCTEXT("QR", "PromptFillCanteen", "Fill Canteen");
		}
		else
		{
			Verb = Water->GetInteractVerb();
			Name = Water->DisplayName;
		}
	}
	else if (AQRHarvestableBase* Node = Cast<AQRHarvestableBase>(Target))
	{
		Name = Node->DisplayName.IsEmpty() ? FText::FromName(Node->SpeciesId) : Node->DisplayName;
		bShowKey = Node->CanBeHarvested();
		HUD->SetGatherFocus(bShowKey);
		Verb = bShowKey ? Node->GetInteractVerb()
		                : NSLOCTEXT("QR", "PromptPickedClean", "Picked clean:");
		// The right tool in hand works it with left click (F stays the hands).
		if (bShowKey && WantsToolSwing() && Inventory && Inventory->HandSlot && !Inventory->HandSlot->IsBroken())
		{
			if (QRIsTreeNode(Node)) QRGateTreeYields(Node);   // idempotent: bark needs an edge
			TArray<FGameplayTag> Held;
			QRHeldToolTags(Inventory->HandSlot->Definition.Get(), Held);
			bool bFits = false;
			for (const FQRHarvestYield& Y : Node->HarvestYields)
			{
				if (!Y.RequiredToolTag.IsValid()) continue;
				for (const FGameplayTag& T : Held) bFits |= T.MatchesTag(Y.RequiredToolTag);
			}
			if (bFits)
				Verb = FText::Format(NSLOCTEXT("QR", "PromptSwing", "{0} (left click)"), Node->GetInteractVerb());
		}
	}
	else if (AQRWorldItem* Item = Cast<AQRWorldItem>(Target))
	{
		const UQRItemDefinition* Def = QRResolveItemDefinition(Item->ItemId);
		Name = (Def && !Def->DisplayName.IsEmpty()) ? Def->DisplayName : FText::FromName(Item->ItemId);
		if (Item->Quantity > 1)
		{
			Name = FText::Format(NSLOCTEXT("QR", "PromptQty", "{0} x{1}"), Name, FText::AsNumber(Item->Quantity));
		}
		Verb = NSLOCTEXT("QR", "PromptPickUp", "Pick up");
	}
	else if (AQRRemnantSite* Site = Cast<AQRRemnantSite>(Target))
	{
		Verb = NSLOCTEXT("QR", "PromptStudy", "Study");
		Name = StaticEnum<EQRRemnantStructureType>()->GetDisplayNameTextByValue(static_cast<int64>(Site->Kind));
	}
	else if (AQRCrashSiteActor* Crash = Cast<AQRCrashSiteActor>(Target))
	{
		Verb = (Crash->bUnlocked || Crash->RequiredToolItemId.IsNone())
			? NSLOCTEXT("QR", "PromptSearch", "Search")
			: NSLOCTEXT("QR", "PromptBreach", "Breach");
		Name = Crash->GetSiteName();
	}
	else if (AQRCraftingBench* Bench = Cast<AQRCraftingBench>(Target))
	{
		if (WantsToBoilAt(Bench))
		{
			Verb = NSLOCTEXT("QR", "PromptBoil", "Boil water");
		}
		else
		{
			Verb = NSLOCTEXT("QR", "PromptUse", "Use");
			Name = Bench->DisplayName.IsEmpty() ? FText::FromString(Bench->GetName()) : Bench->DisplayName;
		}
	}
	else if (AQRNPCActor* NPC = Cast<AQRNPCActor>(Target))
	{
		// Living NPCs only (a corpse falls through to nothing). Raiders
		// don't chat; colonists always do; anyone else needs dialogue data.
		const bool bDead = NPC->Survival && NPC->Survival->bIsDead;
		const UQRDialogueComponent* Dlg = NPC->FindComponentByClass<UQRDialogueComponent>();
		if (bDead || NPC->FindComponentByClass<UQRRaidPartyAI>())
		{
		}
		else if (const AQRNPCColonist* Col = Cast<AQRNPCColonist>(NPC))
		{
			Verb = Col->bRecruited ? NSLOCTEXT("QR", "PromptTalk", "Talk")
			                       : NSLOCTEXT("QR", "PromptTalkSurvivor", "Talk to survivor");
			Name = Col->DisplayName;
		}
		else if (Dlg && Dlg->DialogueTable && !Dlg->StartNodeId.IsNone())
		{
			Verb = NSLOCTEXT("QR", "PromptTalk", "Talk");
			Name = NPC->DisplayName;
		}
	}
	else if (Target->FindComponentByClass<UQRDialogueComponent>())
	{
		Verb = NSLOCTEXT("QR", "PromptTalk", "Talk");
	}
	else if (UQRLootContainerComponent* Loot = Target->FindComponentByClass<UQRLootContainerComponent>())
	{
		if (!Loot->IsLooted()) Verb = NSLOCTEXT("QR", "PromptLoot", "Search");
	}

	if (Verb.IsEmpty()) HUD->HideInteractionPrompt();
	else                HUD->ShowInteractionPrompt(Verb, Name, bShowKey);
}

void AQRCharacter::HandleJumpReleased()
{
	StopJumping();
}

void AQRCharacter::LeanLeftPressed()  { bLeanLeftHeld  = true;  UpdateLeanInput(); }
void AQRCharacter::LeanLeftReleased() { bLeanLeftHeld  = false; UpdateLeanInput(); }
void AQRCharacter::LeanRightPressed() { bLeanRightHeld = true;  UpdateLeanInput(); }
void AQRCharacter::LeanRightReleased(){ bLeanRightHeld = false; UpdateLeanInput(); }

void AQRCharacter::UpdateLeanInput()
{
	// Both held → cancel out, neither held → 0, one held → +/-1.
	const float Target = (bLeanRightHeld ? 1.0f : 0.0f) - (bLeanLeftHeld ? 1.0f : 0.0f);
	if (CachedView) CachedView->SetLeanInput(Target);
}

void AQRCharacter::OnDropPressed()
{
	if (AreControlsLocked()) return;
	// Build mode owns G: leave build mode (and dismiss the piece picker
	// if it's still up) instead of dropping the held blueprint item.
	if (Build && Build->bBuildModeActive)
	{
		Build->ExitBuildMode();
		if (BuildSelectorOpen)
		{
			if (BuildSelectorOpen->IsInViewport()) BuildSelectorOpen->CloseAndReturnToGame();
			BuildSelectorOpen = nullptr;
		}
		return;
	}
	TryDropHeld();
}

void AQRCharacter::TryDropHeld()
{
	if (!Hotbar) return;
	if (!HasAuthority())
	{
		// Build mode belongs to the machine that plays this pawn. Asked of the
		// server, a guest's G put the host's copy in build mode and showed
		// the guest nothing.
		const UQRItemInstance* Held = Inventory ? Inventory->HandSlot.Get() : nullptr;
		if (Held && Held->IsValid() && Build && Build->PieceCatalog
			&& Held->Definition->ItemId.ToString().StartsWith(TEXT("BLD_")))
		{
			Build->EnterBuildMode();
			Build->SelectPiece(Held->Definition->ItemId);
			OpenBuildMenu();
			return;
		}
		UQRItemInstance* Seen = Inventory ? Inventory->HandSlot.Get() : nullptr;
		if (const int32 Number = Seen ? Inventory->Ask(Seen) : 0) Server_DropHeld(Number, Seen);
		return;
	}
	DoDropHeld();
}

void AQRCharacter::Server_DropHeld_Implementation(int32 Number, UQRItemInstance* Seen)
{
	// Only what the guest saw in the hand, not what a swap has put there since.
	if (Inventory && Inventory->Accept(Number) && Seen && Inventory->HandSlot == Seen) DoDropHeld();
}

void AQRCharacter::DoDropHeld()
{
	if (!Hotbar || !Inventory) return;

	// What is in the hand, whether or not it sits on the quick bar.
	UQRItemInstance* Held = Inventory->HandSlot.Get();
	const UQRItemDefinition* Def = (Held && Held->IsValid()) ? Held->Definition.Get() : nullptr;

	// Wildlife — spawn in front of the player and decrement one unit.
	if (Def && Def->Category == EQRItemCategory::Wildlife && WildlifeActorClass)
	{
		// Ground-trace the spawn point: the old fixed -30 cm offset left
		// creative-spawned animals hovering at chest height forever.
		FVector SpawnLoc = GetActorLocation() + GetActorForwardVector() * 300.0f;
		{
			FHitResult Ground;
			FCollisionQueryParams QP(SCENE_QUERY_STAT(QRDropGround), false, this);
			if (GetWorld()->LineTraceSingleByChannel(Ground,
				SpawnLoc + FVector(0, 0, 300.0f), SpawnLoc - FVector(0, 0, 2000.0f),
				ECC_Visibility, QP))
			{
				SpawnLoc.Z = Ground.ImpactPoint.Z;
			}
		}

		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
		Params.Owner = this;

		// Prefer the REAL species pawn — AI controller, herds, predator/
		// prey hunting, proper gravity. The legacy static wanderer (no AI,
		// Z pinned at spawn) is only the fallback for wildlife items with
		// no matching AQRWildlifeBase subclass.
		UClass* SpeciesCls = nullptr;
		{
			TArray<UClass*> Derived;
			GetDerivedClasses(AQRWildlifeBase::StaticClass(), Derived, true);
			for (UClass* C : Derived)
			{
				if (C->HasAnyClassFlags(CLASS_Abstract)) continue;
				const AQRWildlifeBase* CDO = C->GetDefaultObject<AQRWildlifeBase>();
				if (CDO && CDO->SpeciesId == Def->ItemId)
				{
					SpeciesCls = C;
					break;
				}
			}
		}

		if (SpeciesCls)
		{
			const AQRWildlifeBase* CDO = SpeciesCls->GetDefaultObject<AQRWildlifeBase>();
			const float HoistCm = FMath::Max(CDO ? CDO->BodyHeightMeters : 1.0f, 0.5f) * 100.0f;
			if (GetWorld()->SpawnActor<AQRWildlifeBase>(SpeciesCls,
					SpawnLoc + FVector(0, 0, HoistCm), GetActorRotation(), Params))
			{
				Inventory->ConsumeInstance(Held, 1);
			}
			return;
		}

		if (AQRWildlifeActor* Animal = GetWorld()->SpawnActor<AQRWildlifeActor>(
				WildlifeActorClass, SpawnLoc + FVector(0, 0, 40.0f), GetActorRotation(), Params))
		{
			Animal->InitializeFrom(Def, 1);
			// Drops are creative-mode: don't make the animal flee the
			// player or you get the marching-mirror effect.
			Animal->bIgnorePlayer = true;
			Inventory->ConsumeInstance(Held, 1);
		}
		return;
	}

	// Building piece — enter build mode with this piece selected, only
	// if Build component actually has a catalog to look it up in.
	if (Def && Build && Build->PieceCatalog &&
		Def->ItemId.ToString().StartsWith(TEXT("BLD_")))
	{
		if (!IsLocallyControlled()) return;   // a guest's own machine does this (TryDropHeld)
		Build->EnterBuildMode();
		Build->SelectPiece(Def->ItemId);
		// Pop the piece selector so the player can swap to a different
		// piece without leaving build mode.
		OpenBuildMenu();
		return;
	}

	// Default: drop as a world item.
	Hotbar->DropInstance(Held, -1);
}

void AQRCharacter::OpenBuildMenu()
{
	if (!Build) return;
	Build->EnterBuildMode();

	// Local-only UI.
	APlayerController* PC = Cast<APlayerController>(GetController());
	if (!PC || !PC->IsLocalController() || !BuildPieceSelectorClass) return;

	// F7-1: one picker at a time. A second press re-lists (research may
	// have unlocked a station) instead of stacking another copy.
	if (BuildSelectorOpen && BuildSelectorOpen->IsInViewport())
	{
		BuildSelectorOpen->Bind(Build);
	}
	else
	{
		UQRBuildPieceSelectorWidget* W = CreateWidget<UQRBuildPieceSelectorWidget>(PC, BuildPieceSelectorClass);
		if (!W) return;
		W->AddToViewport(/*ZOrder*/ 220);
		W->Bind(Build);
		BuildSelectorOpen = W;
	}

	// Focus enables Escape and keyboard navigation. Unhandled bindings
	// such as G still reach the pawn outside the search field.
	QRUIInput::EnterUI(PC, BuildSelectorOpen.Get());
}

void AQRCharacter::OnUseHeldPressed()  { TryUseHeld(true);  }
void AQRCharacter::OnUseHeldReleased() { TryUseHeld(false); }

void AQRCharacter::OnInventoryPressed()
{
	APlayerController* PC = Cast<APlayerController>(GetController());
	if (!PC || !PC->IsLocalController()) return;

	// Toggle behavior: close if already open, otherwise mount.
	if (InventoryGrid && InventoryGrid->IsInViewport())
	{
		InventoryGrid->RemoveFromParent();
		QRUIInput::ReturnToGame(PC);
		return;
	}

	if (!InventoryGridClass || !Inventory) return;
	InventoryGrid = CreateWidget<UQRInventoryGridWidget>(PC, InventoryGridClass);
	if (!InventoryGrid) return;

	InventoryGrid->AddToViewport(/*ZOrder*/ 300);
	InventoryGrid->Bind(Inventory);

	QRUIInput::EnterUI(PC, InventoryGrid.Get());
}

void AQRCharacter::OnCodexPressed()
{
	APlayerController* PC = Cast<APlayerController>(GetController());
	if (!PC || !PC->IsLocalController()) return;

	if (CodexWidget && CodexWidget->IsInViewport())
	{
		CodexWidget->RemoveFromParent();
		QRUIInput::ReturnToGame(PC);
		return;
	}

	if (!CodexWidgetClass) return;
	CodexWidget = CreateWidget<UQRCodexWidget>(PC, CodexWidgetClass);
	if (!CodexWidget) return;
	CodexWidget->AddToViewport(/*ZOrder*/ 350);
	if (!LastStudyId.IsNone())
	{
		CodexWidget->OpenStudy(LastStudyId);
		LastStudyId = NAME_None;
	}

	QRUIInput::EnterUI(PC, CodexWidget.Get());
	if (auto* Vera = UQRVeraSubsystem::ForController(PC)) Vera->NotifyJournalOpened();
}

void AQRCharacter::OnMapPressed()
{
	APlayerController* PC = Cast<APlayerController>(GetController());
	if (!PC || !PC->IsLocalController()) return;
	if (MapWidget && MapWidget->IsInViewport()) { MapWidget->Close(); return; }
	if (GetTopOpenModal()) return;
	if (UQRMapDirector::PlayableRadiusM(this)<=0.0)   // the ship, a test level
	{
		NotifyHUD(NSLOCTEXT("QR","NoMapHere","There's nothing to draw a map of here."));
		return;
	}
	OpenMap(nullptr);
}

void AQRCharacter::OpenMap(AQRCartographyBoard* Table)
{
	APlayerController* PC = Cast<APlayerController>(GetController());
	if (!PC || !PC->IsLocalController() || !MapWidgetClass) return;
	if (!MapWidget || !MapWidget->IsInViewport())
	{
		if (GetTopOpenModal()) return;
		MapWidget = CreateWidget<UQRMapWidget>(PC,MapWidgetClass);
		if (!MapWidget) return;
		MapWidget->AddToViewport(/*ZOrder*/ 340);
	}
	MapWidget->Open(Table);
	QRUIInput::EnterUI(PC,MapWidget.Get());
}

void AQRCharacter::OnCraftPressed()
{
	APlayerController* PC = Cast<APlayerController>(GetController());
	if (!PC || !PC->IsLocalController()) return;

	if (Build && Build->bBuildModeActive)
	{
		if (BuildSelectorOpen && BuildSelectorOpen->IsInViewport()) BuildSelectorOpen->CloseAndReturnToGame();
		else if (!GetTopOpenModal()) OpenBuildMenu();
		return;
	}

	// Toggle. Shares the bench overlay's slot, so F / Esc close it too.
	if (CraftingWidgetOpen && CraftingWidgetOpen->IsInViewport())
	{
		CraftingWidgetOpen->RemoveFromParent();
		CraftingWidgetOpen = nullptr;
		QRUIInput::ReturnToGame(PC);
		return;
	}
	if (!CraftingWidgetClass || !HandCrafting) return;
	UQRCraftingWidget* W = CreateWidget<UQRCraftingWidget>(PC, CraftingWidgetClass);
	if (!W) return;
	W->AddToViewport(/*ZOrder*/ 200);
	W->BindComponent(HandCrafting, NSLOCTEXT("QR", "HandCraftTitle", "Crafting by Hand"));
	CraftingWidgetOpen = W;
	QRUIInput::EnterUI(PC, W);
}

void AQRCharacter::QR_StudyItem(FName Id)
{
	if (UWorld* W = GetWorld())
	{
		if (UQRCodexSubsystem* Codex = W->GetSubsystem<UQRCodexSubsystem>())
		{
			const FQRCodexEntry Existing = Codex->GetEntry(Id);
			const FText DisplayName = Existing.DisplayName.IsEmpty()
				? FText::FromName(Id)
				: Existing.DisplayName;
			// Auto-infer category: if the existing entry has one, use it;
			// else default to Item (player typically studies inventory items).
			const FName Category = Existing.Category.IsNone()
				? FName(TEXT("Item"))
				: Existing.Category;
			Codex->Record(Id, Category, DisplayName, EQRCodexDiscoveryState::Known);
		}
	}
}

void AQRCharacter::QR_Exposure(float NewEV)
{
	// NewEV is the exposure COMPENSATION (bias) in stops. Higher = brighter,
	// lower = darker. Stored in LockedExposureEV for the editor knob.
	LockedExposureEV = FMath::Clamp(NewEV, -8.0f, 8.0f);
	if (!FirstPersonCamera) return;

	// Bounded histogram AUTO exposure: the camera adapts across the huge
	// day<->Jovianlight-night luminance swing instead of being pinned to a
	// single EV (which made noon wash out or night go black). The wide
	// min/max range lets it stop down fully for the bright daylit scene
	// (no white-out) and open up for night, while the clamps stop it from
	// running away. ExposureBias is the user offset on top.
	FPostProcessSettings& PP = FirstPersonCamera->PostProcessSettings;
	PP.bOverride_AutoExposureMethod = true;
	PP.AutoExposureMethod = AEM_Histogram;
	PP.bOverride_AutoExposureMinBrightness = true;
	PP.AutoExposureMinBrightness = -2.0f;   // EV100 floor (night)
	PP.bOverride_AutoExposureMaxBrightness = true;
	PP.AutoExposureMaxBrightness = 14.0f;   // EV100 ceiling (bright day)
	PP.bOverride_AutoExposureBias = true;
	PP.AutoExposureBias = LockedExposureEV;
	PP.bOverride_AutoExposureSpeedUp = true;
	PP.AutoExposureSpeedUp = 6.0f;
	PP.bOverride_AutoExposureSpeedDown = true;
	PP.AutoExposureSpeedDown = 6.0f;

	UE_LOG(LogTemp, Log, TEXT("[QR_Exposure] exposure bias %.2f (adaptive)"), LockedExposureEV);
}

void AQRCharacter::QR_OpenSettings()
{
	if (!SettingsWidgetClass) return;
	APlayerController* PC = Cast<APlayerController>(GetController());
	if (!PC || !PC->IsLocalController()) return;

	// One settings panel at a time; a second open just re-focuses it.
	if (SettingsWidgetOpen && SettingsWidgetOpen->IsInViewport())
	{
		QRUIInput::EnterUI(PC, SettingsWidgetOpen.Get());
		return;
	}

	UQRSettingsWidget* W = CreateWidget<UQRSettingsWidget>(PC, SettingsWidgetClass);
	if (!W) return;
	W->AddToViewport(/*ZOrder*/ 600);
	SettingsWidgetOpen = W;

	// Cursor + UI input while open. Launched from the pause menu the game
	// is already paused; launched from the console it is not.
	QRUIInput::EnterUI(PC, W);
}

UUserWidget* AQRCharacter::GetTopOpenModal() const
{
	// Highest Z order first, so the re-focused modal is the one on top.
	if (SettingsWidgetOpen && SettingsWidgetOpen->IsInViewport()) return SettingsWidgetOpen.Get();
	if (PauseMenu          && PauseMenu->IsInViewport())          return PauseMenu.Get();
	if (CodexWidget        && CodexWidget->IsInViewport())        return CodexWidget.Get();
	if (MapWidget          && MapWidget->IsInViewport())          return MapWidget.Get();
	if (InventoryGrid      && InventoryGrid->IsInViewport())      return InventoryGrid.Get();
	if (SettlementPanel && SettlementPanel->IsInViewport()) return SettlementPanel.Get();
	if (BuildSelectorOpen  && BuildSelectorOpen->IsInViewport())  return BuildSelectorOpen.Get();
	if (ResearchWidgetOpen && ResearchWidgetOpen->IsInViewport()) return ResearchWidgetOpen.Get();
	if (CraftingWidgetOpen && CraftingWidgetOpen->IsInViewport()) return CraftingWidgetOpen.Get();
	if (DialogueWidgetOpen && DialogueWidgetOpen->IsInViewport()) return DialogueWidgetOpen.Get();
	if (ColonistTalkOpen   && ColonistTalkOpen->IsInViewport())   return ColonistTalkOpen.Get();
	// The creative browser collapses instead of leaving the viewport.
	if (CreativeBrowser    && CreativeBrowser->IsOpen())          return CreativeBrowser.Get();
	return nullptr;
}

void AQRCharacter::OnPausePressed()
{
	APlayerController* PC = Cast<APlayerController>(GetController());
	if (!PC || !PC->IsLocalController()) return;

	// Esc pops the top layer: settings first (it sits over the pause
	// menu), then the pause menu itself.
	if (SettingsWidgetOpen && SettingsWidgetOpen->IsInViewport())
	{
		SettingsWidgetOpen->RemoveFromParent();
		SettingsWidgetOpen = nullptr;
		QRUIInput::ReturnToGame(PC);
		return;
	}

	if (SettlementPanel && SettlementPanel->IsInViewport()) { SettlementPanel->Close(); return; }
	const bool bCurrentlyPaused = UGameplayStatics::IsGamePaused(this);
	if (bCurrentlyPaused)
	{
		// Resume — pause widget handles its own teardown via Resume button,
		// but Esc-while-open should also dismiss it.
		UGameplayStatics::SetGamePaused(this, false);
		if (PauseMenu)
		{
			PauseMenu->RemoveFromParent();
			PauseMenu = nullptr;
		}
		// F7-2: anything still open under the pause menu keeps focus.
		QRUIInput::ReturnToGame(PC);
		return;
	}

	if (!PauseMenuClass) return;
	PauseMenu = CreateWidget<UQRPauseMenuWidget>(PC, PauseMenuClass);
	if (PauseMenu)
	{
		PauseMenu->AddToViewport(/*ZOrder*/ 500);
		UGameplayStatics::SetGamePaused(this, true);
		QRUIInput::EnterUI(PC, PauseMenu.Get());
	}
}

void AQRCharacter::TryUseHeld(bool bPressed)
{
	// A right click on the empty part of an open menu ate the food in hand.
	if (bPressed && (IsToolSwapping() || AreControlsLocked() || IsMenuBlockingHotbar())) return;
	if (!HasAuthority())
	{
		// Local ADS so the owning client's view zooms immediately — the
		// server's FPView copy (set in DoUseHeld) is not the one this
		// client's camera reads.
		ApplyLocalADSPreview(bPressed);
		// Aiming moves no goods. Eating does: once per answer.
		UQRItemInstance* Held = bPressed && Inventory ? Inventory->HandSlot.Get() : nullptr;
		const bool bUses = !UseVerb(Held).IsEmpty();
		const int32 Number = bUses ? Inventory->Ask(Held) : 0;
		if (Number || !bUses) Server_UseHeld(Number, bPressed);
		return;
	}
	DoUseHeld(bPressed);
}

void AQRCharacter::ApplyLocalADSPreview(bool bPressed)
{
	if (!bPressed)
	{
		if (bUseStartedADS)
		{
			if (UQRFPViewComponent* View = FindComponentByClass<UQRFPViewComponent>())
				View->SetADS(false);
		}
		bUseStartedADS = false;
		return;
	}
	if (!Hotbar) return;
	UQRItemInstance* Held = Inventory ? Inventory->HandSlot.Get() : Hotbar->GetActiveItem();
	const UQRItemDefinition* Def = (Held && Held->IsValid()) ? Held->Definition : nullptr;
	if (!Def) return;
	if ((Def->Category == EQRItemCategory::Weapon || Def->Category == EQRItemCategory::Attachment) && UseVerb(Held).IsEmpty())
	{
		if (UQRFPViewComponent* View = FindComponentByClass<UQRFPViewComponent>())
		{
			View->SetADS(true);
			bUseStartedADS = true;
		}
	}
}

void AQRCharacter::SetMouseSensitivity(float NewMult)
{
	MouseSensitivityMult = FMath::Clamp(NewMult, 0.1f, 4.0f);
}

void AQRCharacter::Server_UseHeld_Implementation(int32 Number, bool bPressed)
{
	const bool bUses = bPressed && Inventory && !UseVerb(Inventory->HandSlot).IsEmpty();
	if (!bUses || Inventory->Accept(Number)) DoUseHeld(bPressed);
}

void AQRCharacter::DoUseHeld(bool bPressed)
{
	// On release, only clear ADS if we started it on the matching press.
	if (!bPressed)
	{
		if (bUseStartedADS)
		{
			if (UQRFPViewComponent* View = FindComponentByClass<UQRFPViewComponent>())
				View->SetADS(false);
		}
		bUseStartedADS = false;
		return;
	}

	if (!Hotbar || IsToolSwapping()) return;   // eat / aim once the item is up
	UQRItemInstance* Held = Inventory ? Inventory->HandSlot.Get() : Hotbar->GetActiveItem();
	const UQRItemDefinition* Def = (Held && Held->IsValid()) ? Held->Definition : nullptr;
	UE_LOG(LogTemp, Log, TEXT("[QRCharacter] DoUseHeld(pressed) — held=%s def=%s category=%d"),
		Held ? TEXT("yes") : TEXT("null"),
		Def ? *Def->ItemId.ToString() : TEXT("null"),
		Def ? (int32)Def->Category : -1);
	if (!Def) return;

	// Aim what can be aimed; anything with a use of its own (a kit is filed
	// with the weapons) is used.
	if ((Def->Category == EQRItemCategory::Weapon || Def->Category == EQRItemCategory::Attachment) && UseVerb(Held).IsEmpty())
	{
		if (UQRFPViewComponent* View = FindComponentByClass<UQRFPViewComponent>())
		{
			View->SetADS(true);
			bUseStartedADS = true;
		}
		return;
	}
	UseItem(Held);
}

void AQRCharacter::OnCreativeBrowserPressed()
{
	// A1: the item browser is creative-only. Read the replicated flag at
	// use time -- Continue applies the saved mode after BeginPlay.
	if (!AQRGameState::IsCreativeMode(this))
	{
		if (CreativeBrowser && CreativeBrowser->IsOpen()) CreativeBrowser->Toggle();   // close only
		NotifyHUD(NSLOCTEXT("QR", "CreativeOnly", "Creative mode only."), EQRNote::Refused);
		return;
	}
	OnCreativeBrowserToggled.Broadcast();
	if (CreativeBrowser) CreativeBrowser->Toggle();
}

void AQRCharacter::OnHotbarSlotInput(int32 SlotIndex)
{
	// A number typed into a menu (inventory binding, a search box) must
	// never also switch the held item.
	if (!Hotbar || IsMenuBlockingHotbar() || AreControlsLocked()) return;
	Hotbar->SelectSlot(SlotIndex);
	if (IsLocallyControlled()) QRUISound::PlayClick(this);
}

void AQRCharacter::OnHotbarNext()
{
	// GameAndUI forwards wheel input at a scroll boundary or over empty
	// space; any open menu swallows it here.
	if (!Hotbar || IsMenuBlockingHotbar() || AreControlsLocked()) return;
	Hotbar->SelectNext();
	if (IsLocallyControlled()) QRUISound::PlayClick(this);
}

void AQRCharacter::OnHotbarPrev()
{
	if (!Hotbar || IsMenuBlockingHotbar() || AreControlsLocked()) return;
	Hotbar->SelectPrev();
	if (IsLocallyControlled()) QRUISound::PlayClick(this);
}

void AQRCharacter::RefreshHeldItemMesh()
{
	if (!HeldItemMesh) return;

	UStaticMesh* TargetMesh = nullptr;
	const UQRItemDefinition* HandDef = nullptr;
	if (Inventory && Inventory->HandSlot)
	{
		HandDef = Inventory->HandSlot->Definition;
		if (HandDef)
		{
			TargetMesh = HandDef->WorldMesh.LoadSynchronous();

			// Auto-resolve fallback: if the item def's WorldMesh slot is
			// empty, probe SM_<ItemId> across every mesh bucket (the old
			// weapons_assets-only probe left most non-weapon items
			// invisible in hand — playtest report).
			if (!TargetMesh)
			{
				// A body named other than SM_<ItemId> (Codex's Field05 pick
				// and flake) is listed in the item catalog.
				const FString Preferred = FQRItemCatalog::PreferredMeshPath(HandDef->ItemId);
				if (!Preferred.IsEmpty())
				{
					TargetMesh = LoadObject<UStaticMesh>(nullptr, *Preferred, nullptr, LOAD_NoWarn | LOAD_Quiet);
				}
			}
			if (!TargetMesh)
			{
				static const TCHAR* Buckets[] = {
					TEXT("weapons_assets"), TEXT("Weapons"),
					TEXT("Handheld"), TEXT("items_handheld"),
					TEXT("Food"), TEXT("food_assets"),
					TEXT("Building"), TEXT("walls_structures"),
					TEXT("Remnant"), TEXT("remnant_assets"),
					TEXT("AmmoAttachments"), TEXT("attachments_ammo"),
					TEXT("Clothing"), TEXT("cosmetic_clothing"),
					TEXT("stations"), TEXT("POIProps"), TEXT("poi_props"),
					TEXT("wildlife"), TEXT("Flora"),
				};
				const FString Id = HandDef->ItemId.ToString();
				for (const TCHAR* Bucket : Buckets)
				{
					const FString Path = FString::Printf(
						TEXT("/Game/Meshes/%s/SM_%s.SM_%s"), Bucket, *Id, *Id);
					TargetMesh = LoadObject<UStaticMesh>(
						nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
					if (TargetMesh) break;
				}
			}
		}
	}

	// Diagnostic — fires every time a hotbar slot becomes active or the
	// inventory changes. Tells you why the held mesh might be invisible:
	//   no HandSlot      = hotbar didn't equip anything
	//   HandSlot, no Def = item instance exists but has no definition
	//   Def, no WorldMesh= definition exists but mesh slot is empty / soft-ptr unresolved
	UE_LOG(LogTemp, Log,
		TEXT("[QRCharacter] RefreshHeldItemMesh — handSlot=%s def=%s mesh=%s visible=%d"),
		(Inventory && Inventory->HandSlot) ? TEXT("yes") : TEXT("null"),
		HandDef ? *HandDef->ItemId.ToString() : TEXT("null"),
		TargetMesh ? *TargetMesh->GetName() : TEXT("null"),
		TargetMesh != nullptr ? 1 : 0);

	HeldItemMesh->SetStaticMesh(TargetMesh);
	HeldItemMesh->SetVisibility(TargetMesh != nullptr);

	// Arm the weapon component for a newly held weapon. F10-1: only when
	// the hand INSTANCE changes -- this runs on every inventory broadcast,
	// and re-arming each time refilled the magazine (and broke reloads,
	// whose own item removal broadcasts). Empty hand / non-weapon =
	// Holstered so the component never claims to be ready.
	if (Weapon)
	{
		UQRItemInstance* HandInst = Inventory ? Inventory->HandSlot.Get() : nullptr;
		if (HandDef && HandDef->Category == EQRItemCategory::Weapon)
		{
			if (HandInst != LastConfiguredHand.Get())
			{
				LastConfiguredHand = HandInst;
				ConfigureWeaponForHand(HandInst, HandDef);
			}
		}
		else
		{
			if (LastConfiguredHand.IsValid() || Weapon->WeaponState != EQRWeaponState::Holstered)
			{
				Weapon->CancelReload();
				StopAiming();
			}
			LastConfiguredHand = nullptr;
			Weapon->WeaponState = EQRWeaponState::Holstered;
		}
	}

	// Held-item placement. Photoreal meshes (2026-12-10 model pass) are
	// authored at real size with a "Grip" socket where the hand closes;
	// hold them at scale 1 with that socket on a per-class hand anchor so
	// a pistol reads as a pistol and a rifle as a rifle. Anything without
	// the socket keeps the legacy fit-to-60-cm placement.
	bHeldUsesGripSocket = false;
	HeldGripOffset   = FVector::ZeroVector;
	HeldHandAnchor   = FVector(38.0f, 9.0f, -14.0f);
	HeldHandRotation = FRotator(-2.0f, -3.0f, 0.0f);
	if (TargetMesh)
	{
		const UStaticMeshSocket* GripSocket = TargetMesh->FindSocket(TEXT("Grip"));
		if (GripSocket)
		{
			bHeldUsesGripSocket = true;
			HeldGripOffset = GripSocket->RelativeLocation;
			HeldItemMesh->SetRelativeScale3D(FVector(1.0f));

			// How far the item reaches forward of the hand decides the hold.
			const FBox Box = TargetMesh->GetBoundingBox();
			const float Reach = Box.Max.X - HeldGripOffset.X;
			const bool bFirearm = TargetMesh->FindSocket(TEXT("Muzzle")) != nullptr;
			const bool bShield = HandDef && HandDef->ItemId.ToString().Contains(TEXT("SHIELD"));
			if (bShield)
			{
				// Shield on the forearm (strike face = mesh +X), low and to
				// the side: a riot shield used to cover the middle of the
				// screen while it was only being carried.
				const QRAimRules::FHold Rest = QRAimRules::ShieldAtRest(float(Box.Max.Z - HeldGripOffset.Z));
				HeldHandAnchor   = FVector(Rest.X, Rest.Y, Rest.Z);
				HeldHandRotation = FRotator(Rest.Pitch, Rest.Yaw, Rest.Roll);
			}
			else if (!bFirearm && Reach > 90.0f)
			{
				// Spear / polearm: carried nearly level, point forward.
				HeldHandAnchor   = FVector(14.0f, 16.0f, -26.0f);
				HeldHandRotation = FRotator(10.0f, -4.0f, 0.0f);
			}
			else if (bFirearm && Reach > 35.0f)
			{
				// Shouldered long gun: hand low-right, stock runs back
				// past the camera, muzzle well out in front.
				HeldHandAnchor   = FVector(20.0f, 11.0f, -19.0f);
				HeldHandRotation = FRotator(-1.0f, -2.0f, 0.0f);
			}
			else if (bFirearm)
			{
				// Handgun held out in front.
				HeldHandAnchor   = FVector(32.0f, 10.0f, -16.0f);
				HeldHandRotation = FRotator(-1.0f, -3.0f, 0.0f);
			}
			else if (Reach > 20.0f)
			{
				// Hafted tool / melee weapon: carried upright-forward.
				HeldHandAnchor   = FVector(30.0f, 18.0f, -30.0f);
				HeldHandRotation = FRotator(40.0f, -8.0f, 0.0f);
			}
			else
			{
				// Small object in the palm.
				HeldHandAnchor   = FVector(30.0f, 12.0f, -17.0f);
				HeldHandRotation = FRotator(-5.0f, -10.0f, 0.0f);
			}
		}
		else
		{
			// Legacy: scale by the LONGEST horizontal extent so placeholder
			// meshes of any authoring scale land at a ~60 cm gun length.
			const FBoxSphereBounds B = TargetMesh->GetBounds();
			const float LongExtent = FMath::Max(B.BoxExtent.X, B.BoxExtent.Y);
			const float TargetHalfLengthCm = 30.0f;
			const float S = (LongExtent > 0.01f) ? (TargetHalfLengthCm / LongExtent) : 1.0f;
			HeldItemMesh->SetRelativeScale3D(FVector(S));
		}
	}
	else
	{
		HeldItemMesh->SetRelativeScale3D(FVector(1.0f));
	}

	PickAimHold(HandDef, TargetMesh);
	RefreshScopeView();

	// Handedness applied last so the negative-Y scale flip composes with
	// the uniform bounds-based scale set above. Position + rotation are
	// mirrored too -- the recoil delta in Tick adds atop the mirrored base.
	ApplyHandednessToHeldMesh();

	// Same item, same size, in the third-person hand for everyone else.
	RefreshThirdPersonHeld(TargetMesh, FMath::Abs(HeldItemMesh->GetRelativeScale3D().X));
}

void AQRCharacter::ApplyHandednessToHeldMesh()
{
	if (!HeldItemMesh) return;

	// Right-handed defaults -- camera-local: +X forward, +Y right, +Z up.
	// Kept in sync with the constructor's initial values for HeldItemBase*.
	// Mirroring across the XZ plane (negate Y) flips the gun to the left
	// hand and inverts Yaw + Roll so e.g. the muzzle still points away.
	// Anchor + rotation picked per item in RefreshHeldItemMesh.
	HeldItemBaseLocation = HeldHandAnchor;
	HeldItemBaseRotation = HeldHandRotation;
	HeldAimLocation      = HeldAimAnchor;
	HeldAimRotation      = HeldAimTurn;

	if (bIsLeftHanded)
	{
		HeldItemBaseLocation.Y    = -HeldItemBaseLocation.Y;
		HeldItemBaseRotation.Yaw  = -HeldItemBaseRotation.Yaw;
		HeldItemBaseRotation.Roll = -HeldItemBaseRotation.Roll;
		HeldAimLocation.Y         = -HeldAimLocation.Y;
		HeldAimRotation.Yaw       = -HeldAimRotation.Yaw;
		HeldAimRotation.Roll      = -HeldAimRotation.Roll;
	}

	// Mirror the geometry itself so the ejection port, charging handle,
	// scope offset etc. land on the visually-correct side. Preserves the
	// uniform scale magnitude set above; only flips the sign on Y.
	FVector Scale = HeldItemMesh->GetRelativeScale3D();
	Scale.Y = FMath::Abs(Scale.Y) * (bIsLeftHanded ? -1.0f : 1.0f);
	HeldItemMesh->SetRelativeScale3D(Scale);

	// Socketed meshes: shift so the Grip socket (not the mesh origin)
	// lands on the anchor, through the same rotation + mirrored scale.
	if (bHeldUsesGripSocket)
	{
		HeldItemBaseLocation -= HeldItemBaseRotation.RotateVector(HeldGripOffset * Scale);
		HeldAimLocation      -= HeldAimRotation.RotateVector(HeldGripOffset * Scale);
	}

	// Where UpdateHeldPose has it: this also runs on every inventory change,
	// the round a shot spends included, and must not drop a raised gun.
	HeldItemMesh->SetRelativeLocation(FMath::Lerp(HeldItemBaseLocation, HeldAimLocation, HeldAimBlend));
	HeldItemMesh->SetRelativeRotation(FMath::Lerp(HeldItemBaseRotation, HeldAimRotation, HeldAimBlend));
}

void AQRCharacter::SetLeftHanded(bool bLeft)
{
	if (bIsLeftHanded == bLeft) return;
	bIsLeftHanded = bLeft;
	RefreshHeldItemMesh();
}

void AQRCharacter::TickThirdPersonAnim()
{
	USkeletalMeshComponent* Body = GetMesh();
	if (!Body || !Body->GetSkeletalMeshAsset()) return;
	if (Body->GetAnimationMode() != EAnimationMode::AnimationSingleNode) return;

	// Gait from velocity against the body's facing (the controller yaw in
	// first person): backpedalling plays the walk reversed and never the
	// run, strafing walks, and a threshold does not flicker.
	QRLocomotion::FGaitInput Gait;
	const FVector Vel = GetVelocity();
	const FVector Fwd = GetActorForwardVector();
	Gait.VelX = Vel.X; Gait.VelY = Vel.Y;
	Gait.FwdX = Fwd.X; Gait.FwdY = Fwd.Y;
	Gait.WalkAt = 15.0;
	Gait.RunAt = SprintSpeed * 0.75;
	const QRLocomotion::FGaitPick Pick = QRLocomotion::PickGait(Gait, QRLocomotion::EGait(TPLastGait));
	TPLastGait = uint8(Pick.Gait);

	// Pick by movement state; each slot falls back to the previous tier
	// so a partially-authored set still animates.
	TSoftObjectPtr<UAnimSequence> Want = TPIdleAnim;
	if (bIsCrouched && !TPCrouchAnim.IsNull())
	{
		Want = TPCrouchAnim;
	}
	else if (Pick.Gait == QRLocomotion::EGait::Run && !TPRunAnim.IsNull())
	{
		Want = TPRunAnim;
	}
	else if (Pick.Gait != QRLocomotion::EGait::Idle && !TPWalkAnim.IsNull())
	{
		Want = TPWalkAnim;
	}

	if (!Want.IsNull() && Want != TPLastPlayed)
	{
		if (UAnimSequence* Seq = Want.LoadSynchronous())
		{
			Body->PlayAnimation(Seq, /*bLooping*/ true);
			TPLastPlayed = Want;
		}
	}

	// Scale loop speed to actual velocity every tick so feet track the
	// ground instead of moonwalking -- walk clip is authored for
	// WalkSpeed, run clip for SprintSpeed. Negative while backpedalling.
	// After any clip change, which resets the rate.
	if (UAnimSingleNodeInstance* Single = Body->GetSingleNodeInstance())
	{
		const bool bLoco = TPLastPlayed == TPWalkAnim || TPLastPlayed == TPRunAnim;
		const double Ref = TPLastPlayed == TPRunAnim ? SprintSpeed : WalkSpeed;
		const float Rate = bLoco ? float(QRLocomotion::ClipRate(Pick, Ref, 0.6, 1.6)) : 1.0f;
		Single->SetPlayRate(Rate);
	}
}

void AQRCharacter::RefreshArmour()
{
	if (!Inventory || !Survival) return;

	// Inspect and combat share a single per-slot contribution formula.
	float Total = 0.f;
	for (auto Kind : {EQRArmourSlot::Helm,EQRArmourSlot::Chest,EQRArmourSlot::Legs})
		if (const auto* Item = Inventory->GetEquippedArmour(Kind); Item && !Item->IsBroken())
			Total += UQRInventoryComponent::ArmourProtection(Item->Definition);
	Survival->SetArmourDamageReduction(Total);
	UE_LOG(LogTemp, Log, TEXT("[QRCharacter] Armour refreshed: %.0f%% reduction"), Total * 100.0f);
}

float AQRCharacter::TakeDamage(float DamageAmount, const FDamageEvent& DamageEvent,
	AController* EventInstigator, AActor* DamageCauser)
{
	const float Actual = Super::TakeDamage(DamageAmount, DamageEvent, EventInstigator, DamageCauser);

	// Only the server mutates vitals; clients see the change via OnRep_Health.
	// The shield block now lives in FilterIncomingDamage (run by
	// ApplyDamage for every source), so it isn't applied twice here.
	if (HasAuthority() && Survival && DamageAmount > 0.0f)
	{
		Survival->ApplyDamage(DamageAmount, EQRInjuryType::Bleeding, DamageCauser);
	}
	return Actual;
}

AActor* AQRCharacter::HurtLately(double Seconds) const
{
	const UWorld* W = GetWorld();
	return W && W->GetTimeSeconds() - LastHurtAt <= Seconds ? LastHurtBy.Get() : nullptr;
}

float AQRCharacter::FilterIncomingDamage(float Amount, AActor* DamageCauser)
{
	// Frozen behind the loading screen: nothing hurts yet.
	if (bHeldForWorldBuild) return 0.0f;

	float Incoming = Amount;
	UWorld* W = GetWorld();
	const double Now = W ? W->GetTimeSeconds() : 0.0;

	// Shield: a raised shield blocks a KNOWN attacker in front of you. No
	// causer (hazard zones, DoT, falls) = unblockable.
	UQRItemInstance* Shield = Inventory ? Inventory->HandSlot.Get() : nullptr;
	if (DamageCauser && Weapon && Weapon->bIsShield && FPView && FPView->IsADS() && Shield && !Shield->IsBroken())
	{
		const FVector ToThreat = (DamageCauser->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
		if (FVector::DotProduct(GetActorForwardVector(), ToThreat) > 0.25f)
		{
			float Blocked = Incoming * FMath::Clamp(Weapon->ShieldDamageReduction, 0.0f, 1.0f);

			// Energy shields absorb from a pool that refills after 4 s
			// without a blocked hit. Empty pool = no block.
			if (Weapon->ShieldMaxHP > 0.0f)
			{
				if (ShieldHP < 0.0f || Now - LastShieldHitTime >= 4.0)
				{
					ShieldHP = Weapon->ShieldMaxHP;
				}
				Blocked = FMath::Min(Blocked, ShieldHP);
				ShieldHP -= Blocked;
				LastShieldHitTime = Now;
			}

			UE_LOG(LogTemp, Log, TEXT("[QRCharacter] SHIELD blocked %.0f of %.0f"), Blocked, Incoming);
			Incoming -= Blocked;
			WearProtection(Shield, Blocked);
		}
	}

	Incoming = GuardedDamage(Incoming, DamageCauser);
	// A blow a shield took counts too: somebody meant it.
	if (Amount > 0.0f && DamageCauser && DamageCauser != this)
	{
		LastHurtBy = DamageCauser;
		LastHurtAt = Now;
		if (Inventory) Inventory->BreakReach(true);
	}

	// Hit feedback. Rate-limited: hazard zones and the fogleech swarm
	// apply damage every frame.
	if (Incoming > 0.0f && Now - LastHitSfxTime >= 0.4)
	{
		LastHitSfxTime = Now;
		Multicast_BodyCue(false);
	}

	// What the armour stops wears it, shared by how much each piece gives.
	const float Stopped = Incoming * (Survival ? Survival->ArmourDamageReduction : 0.0f);
	if (Stopped > 0.0f && Inventory)
	{
		TArray<TPair<UQRItemInstance*, float>> Pieces;
		float Total = 0.0f;
		for (const EQRArmourSlot Kind : {EQRArmourSlot::Helm, EQRArmourSlot::Chest, EQRArmourSlot::Legs})
		{
			UQRItemInstance* Piece = Inventory->GetEquippedArmour(Kind);
			if (!Piece || !Piece->IsValid() || Piece->IsBroken()) continue;
			const float Gives = UQRInventoryComponent::ArmourProtection(Piece->Definition);
			if (Gives <= 0.0f) continue;
			Pieces.Emplace(Piece, Gives);
			Total += Gives;
		}
		for (const TPair<UQRItemInstance*, float>& Piece : Pieces) WearProtection(Piece.Key, Stopped * Piece.Value / Total);
	}
	return Incoming;
}

void AQRCharacter::Landed(const FHitResult& Hit)
{
	Super::Landed(Hit);
	const float ImpactSpeed = -GetVelocity().Z;
	if (ImpactSpeed > 150.0f) PlayStep(EQRFootGait::Land, FMath::Clamp(ImpactSpeed / 800.0f, 0.35f, 1.0f));
	if (!HasAuthority() || !Survival || Survival->bIsDead) return;
	if (ImpactSpeed <= FallDamageMinSpeed) return;

	// Falls bypass armour and shield (DrainHealth), so play the hit cue here.
	const float Dmg = (ImpactSpeed - FallDamageMinSpeed) * FallDamagePerSpeed;
	Survival->DrainHealth(Dmg);
	if (ImpactSpeed >= FallFractureSpeed && !Survival->bIsDead)
	{
		Survival->AddInjury(EQRInjuryType::Fracture, EQRInjurySeverity::Severe);
	}
	Multicast_BodyCue(false);
	UE_LOG(LogTemp, Log, TEXT("[QRCharacter] Fall: %.0f cm/s -> %.0f dmg"), ImpactSpeed, Dmg);
}

bool AQRCharacter::ApplyMedicine(FName ItemId)
{
	if (!Survival) return false;
	const FString S = ItemId.ToString().ToUpper();
	bool bUsed = false;

	// Treatments by id. Every MED_ item used to be a flat +25 HP that
	// cured nothing, so infection/toxin/fracture were effectively fatal.
	const float Potency = UQRResearchComponent::ColonyBonus(this, FName(TEXT("MedicineEffectivenessBonus")));
	auto Treat = [&](EQRInjuryType Type, float Heal)
	{
		if (Survival->TreatInjury(Type, Heal * Potency)) bUsed = true;
	};
	auto Heal = [&](float Amount)
	{
		if (Survival->Health < Survival->MaxHealth)
		{
			Survival->ApplyHealing(Amount * Potency);
			bUsed = true;
		}
	};

	if      (S.Contains(TEXT("BANDAGE")))                                Treat(EQRInjuryType::Bleeding, 10.0f);
	else if (S.Contains(TEXT("SUTURE")))                                 Treat(EQRInjuryType::Bleeding, 25.0f);
	else if (S.Contains(TEXT("ANTIBIOTIC")))                             Treat(EQRInjuryType::Infection, 10.0f);
	else if (S.Contains(TEXT("ANTITOXIN")))                              Treat(EQRInjuryType::Toxin, 25.0f);
	else if (S.Contains(TEXT("NULLMINT")))                               Treat(EQRInjuryType::Toxin, 10.0f);
	else if (S.Contains(TEXT("SPLINT")))                                 Treat(EQRInjuryType::Fracture, 5.0f);
	else if (S.Contains(TEXT("BLOOD")))                                  Heal(60.0f);
	else if (S.Contains(TEXT("PAINKILL")))                               Heal(15.0f);
	else                                                                 Heal(25.0f);   // unknown medicine: legacy flat heal

	if (!bUsed)
	{
		NotifyHUD(NSLOCTEXT("QR", "MedNothingToTreat", "Nothing for that to treat."), EQRNote::Refused);
	}
	else
	{
		const UQRItemDefinition* MedDef = UQRItemDefinition::FindById(ItemId);
		NotifyHUD(FText::Format(NSLOCTEXT("QR", "MedUsed", "Used {0}.   Health {1}"),
			(MedDef && !MedDef->DisplayName.IsEmpty()) ? MedDef->DisplayName : FText::FromName(ItemId),
			FText::AsNumber(FMath::RoundToInt(Survival->Health))));
	}
	return bUsed;
}

void AQRCharacter::OnDied_Implementation()
{
	// Death cry, then teardown.
	if (HasAuthority()) Multicast_BodyCue(true);

	// Disable input, collapse physics, notify game mode
	if (APlayerController* PC = Cast<APlayerController>(GetController()))
		PC->DisableInput(PC);

	GetMesh()->SetSimulatePhysics(true);
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	// Hand off to the game mode to show the death screen and schedule the
	// respawn. Server only: the same pawn is revived in place, and clients
	// get the ragdoll and the screen through the RPCs below.
	if (HasAuthority())
	{
		if (Inventory) Inventory->BreakReach(false);   // the hand was in the pack
		Multicast_SetDeathPose(true);
		if (AQRGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<AQRGameMode>() : nullptr)
		{
			GM->HandlePlayerDied(this);
		}
	}
}

void AQRCharacter::Revive(FVector Location, FRotator Rotation)
{
	if (!HasAuthority()) return;

	// Refill vitals (clears bIsDead so the survival component ticks again).
	if (Survival)
	{
		Survival->Revive();
		ShieldHP = -1.0f;
	}

	// Undo the death ragdoll: stop simulating, reattach the mesh to the
	// capsule, and snap it back to its resting pose.
	if (USkeletalMeshComponent* M = GetMesh())
	{
		M->SetSimulatePhysics(false);
		M->AttachToComponent(GetCapsuleComponent(),
			FAttachmentTransformRules::SnapToTargetNotIncludingScale);
		M->SetRelativeLocationAndRotation(MeshBaseRelLocation, MeshBaseRelRotation);
	}

	// Restore capsule collision + walking movement.
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	if (UCharacterMovementComponent* Move = GetCharacterMovement())
	{
		Move->SetMovementMode(MOVE_Walking);
	}

	// Teleport to the respawn point.
	SetActorLocationAndRotation(Location, Rotation, /*bSweep*/ false,
		/*OutHit*/ nullptr, ETeleportType::TeleportPhysics);
	Multicast_SetDeathPose(false);
	Client_HideDeathScreen();

	// Re-enable input on the controlling PC (OnDied disabled it).
	if (APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		PC->EnableInput(PC);
	}
}

void AQRCharacter::Client_ShowDeathScreen_Implementation(TSubclassOf<UUserWidget> ScreenClass, float RespawnSeconds)
{
	APlayerController* PC = Cast<APlayerController>(GetController());
	if (!PC || !PC->IsLocalController()) return;
	PC->DisableInput(PC);
	// The controller's switch leaves this pawn's own keys live. The capsule
	// has no collision while dead, so Space (a jump or a vault) dropped the
	// body through the ground and out of the world: no respawn. Keys held
	// at the moment of death are let go here; their release will not arrive.
	if (bUseStartedADS) TryUseHeld(false);
	bFireHeld = false;
	bSprintHeld = false;
	bLeanLeftHeld = bLeanRightHeld = false;
	UpdateLeanInput();
	if (bStudying) EndFieldStudy();
	DisableInput(PC);
	// Whatever was open would sit under the death screen with no keys.
	while (UUserWidget* Open = GetTopOpenModal())
	{
		if (Open == CreativeBrowser)   // it collapses, it is not removed
		{
			CreativeBrowser->Toggle();
			if (CreativeBrowser->IsOpen()) break;
			continue;
		}
		Open->RemoveFromParent();
		if (Open->IsInViewport()) break;
	}
	if (Build && Build->bBuildModeActive) Build->ExitBuildMode();
	QRUIInput::ReturnToGame(PC);
	if (DeathScreen)
	{
		DeathScreen->RemoveFromParent();
		DeathScreen = nullptr;
	}
	if (!ScreenClass) return;
	DeathScreen = CreateWidget<UUserWidget>(PC, ScreenClass);
	if (!DeathScreen) return;
	DeathScreen->AddToViewport(/*ZOrder*/ 1000);
	if (UQRDeathScreenWidget* Timed = Cast<UQRDeathScreenWidget>(DeathScreen.Get()))
	{
		Timed->StartCountdown(RespawnSeconds);
	}
}

void AQRCharacter::Client_HideDeathScreen_Implementation()
{
	// Without this the overlay stays up showing "Respawning in 0".
	if (DeathScreen)
	{
		DeathScreen->RemoveFromParent();
		DeathScreen = nullptr;
	}
	APlayerController* PC = Cast<APlayerController>(GetController());
	if (PC && PC->IsLocalController())
	{
		PC->EnableInput(PC);
		if (!bHeldForWorldBuild) EnableInput(PC);   // the pawn's keys (Client_ShowDeathScreen)
	}
}

void AQRCharacter::Multicast_SetDeathPose_Implementation(bool bDead)
{
	if (HasAuthority()) return;   // OnDied / Revive already did the server's copy
	USkeletalMeshComponent* Body = GetMesh();
	if (bDead)
	{
		if (Body) Body->SetSimulatePhysics(true);
		GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		return;
	}
	if (Body)
	{
		Body->SetSimulatePhysics(false);
		Body->AttachToComponent(GetCapsuleComponent(),
			FAttachmentTransformRules::SnapToTargetNotIncludingScale);
		Body->SetRelativeLocationAndRotation(MeshBaseRelLocation, MeshBaseRelRotation);
	}
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
}
