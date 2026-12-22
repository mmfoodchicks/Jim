#include "QRCharacter.h"
#include "QRLocomotion.h"
#include "QRGameState.h"
#include "QRRemnantSite.h"
#include "QRInventoryComponent.h"
#include "QRItemInstance.h"
#include "QRItemDefinition.h"
#include "QRSurvivalComponent.h"
#include "QRWeaponComponent.h"
#include "QRCombatRules.h"
#include "QRFactionComponent.h"
#include "QRDialogueComponent.h"
#include "QRLootContainerComponent.h"
#include "QRVaultComponent.h"
#include "QRHotbarComponent.h"
#include "QRWorldItem.h"
#include "QRHarvestableBase.h"
#include "Engine/AssetManager.h"
#include "QRCrashSiteActor.h"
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
#include "QRWorldGenSubsystem.h"
#include "QRCodexSubsystem.h"
#include "QRCodexWidget.h"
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
	Build         = CreateDefaultSubobject<UQRBuildModeComponent>(TEXT("Build"));
	HandCrafting  = CreateDefaultSubobject<UQRCraftingComponent>(TEXT("HandCrafting"));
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
	DOREPLIFETIME(AQRCharacter, bIsSprinting);
	DOREPLIFETIME_CONDITION(AQRCharacter, bIsOverEncumbered, COND_OwnerOnly);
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
		Inventory->OnInventoryChanged.AddDynamic(this, &AQRCharacter::RefreshHeldItemMesh);
		Inventory->OnInventoryChanged.AddDynamic(this, &AQRCharacter::RefreshArmour);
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
	}
	RefreshHeldItemMesh();
	RefreshArmour();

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
		// Mission tracker — director lives on the GameMode, so this only
		// binds on single-player / listen host (GameMode is server-only).
		if (MissionHUDClass)
		{
			if (AQRGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<AQRGameMode>() : nullptr)
			{
				if (GM->MissionDirector)
				{
					MissionHUD = CreateWidget<UQRMissionHUDWidget>(LocalPC, MissionHUDClass);
					if (MissionHUD)
					{
						MissionHUD->AddToViewport(/*ZOrder*/ 10);
						MissionHUD->Bind(GM->MissionDirector);
					}
				}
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

	// "New idea" toast when research unlocks something (the research
	// component lives on the GameState and broadcasts on the server).
	if (IsLocallyControlled() && HasAuthority())
	{
		const AGameStateBase* GS = GetWorld() ? GetWorld()->GetGameState() : nullptr;
		if (UQRResearchComponent* Research = GS ? GS->FindComponentByClass<UQRResearchComponent>() : nullptr)
		{
			Research->OnTechNodeUnlocked.AddUniqueDynamic(this, &AQRCharacter::HandleTechNodeUnlocked);
		}
	}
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
	NotifyHUD(Msg);
	QRUISound::PlayConfirm(this);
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

	// Injuries / exhaustion change speed over time, and a sprint that
	// becomes blocked mid-run (exhausted, over-encumbered) must end.
	MoveSpeedRefreshAccum += DeltaTime;
	if (MoveSpeedRefreshAccum >= 0.25f)
	{
		MoveSpeedRefreshAccum = 0.0f;
		if (bIsSprinting && !CanSprint() && (IsLocallyControlled() || HasAuthority())) StopSprint();
		RefreshMovementSpeed();
	}

	// Interaction scan (local only)
	if (IsLocallyControlled())
		ScanForInteractable();
	if (bStudying) TickFieldStudy(DeltaTime);
	if (HasAuthority()) TickFirstNight(DeltaTime);

	// Full-auto fire — when the trigger is held on a full-auto weapon,
	// poll once a tick. TryFireWeapon is cadence-gated so this only
	// actually shoots at the weapon's RPM, no matter how fast Tick runs.
	if (IsLocallyControlled() && bFireHeld && Weapon && Weapon->IsFullAuto())
	{
		TryFireWeapon();
	}

	// Footsteps — local-only, grounded, moving above threshold. Cadence
	// interpolates between walk and sprint interval based on current
	// horizontal speed vs. max speed.
	if (IsLocallyControlled())
	{
		UCharacterMovementComponent* CMC = GetCharacterMovement();
		const bool bGrounded = CMC && !CMC->IsFalling();
		FVector Vel = GetVelocity();
		Vel.Z = 0.0f;
		const float Speed = Vel.Size();

		if (bGrounded && Speed > FootstepSpeedThreshold)
		{
			FootstepTimer -= DeltaTime;
			if (FootstepTimer <= 0.0f)
			{
				// Normalize against the walk→sprint band, NOT the current
				// MaxWalkSpeed — MaxWalkSpeed equals walk speed while
				// walking, so the old Speed/MaxSpeed always read ≈1.0 and
				// every walk played Run-gait steps at sprint cadence.
				const float SpeedAlpha = FMath::Clamp(
					(Speed - WalkSpeed) / FMath::Max(SprintSpeed - WalkSpeed, 1.0f),
					0.0f, 1.0f);
				const float Interval = FMath::Lerp(FootstepWalkInterval, FootstepSprintInterval, SpeedAlpha);
				const float Vol      = FootstepVolumeMult * FMath::Lerp(0.6f, 1.0f, SpeedAlpha);

				const float HalfH = GetCapsuleComponent() ? GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 88.0f;
				FVector FootLoc = GetActorLocation();
				FootLoc.Z -= HalfH;

				// Surface detection: short line trace from feet downward,
				// read the hit's physical material, map to our footstep
				// surface enum. No PhysMat → falls back to Concrete inside
				// QRUISound::SurfaceFromPhysMat.
				EQRFootSurface Surface = EQRFootSurface::Concrete;
				FHitResult Hit;
				FCollisionQueryParams Params(SCENE_QUERY_STAT(QRFootstepTrace), /*bComplex*/ true);
				Params.AddIgnoredActor(this);
				Params.bReturnPhysicalMaterial = true;
				const FVector TraceStart = GetActorLocation();
				const FVector TraceEnd   = TraceStart - FVector(0, 0, HalfH + 30.0f);
				if (GetWorld()->LineTraceSingleByChannel(Hit, TraceStart, TraceEnd, ECC_Visibility, Params))
				{
					if (UPhysicalMaterial* PM = Hit.PhysMaterial.Get())
					{
						Surface = QRUISound::SurfaceFromPhysMat(static_cast<uint8>(PM->SurfaceType));
					}
				}

				// Gait selection — walk for slow, jog mid, run fast.
				EQRFootGait Gait = EQRFootGait::Walk;
				if (SpeedAlpha > 0.66f)      Gait = EQRFootGait::Run;
				else if (SpeedAlpha > 0.33f) Gait = EQRFootGait::Jog;

				QRUISound::PlayFootstep(this, FootLoc, Surface, Gait, Vol);

				FootstepTimer = Interval;
			}
		}
		else
		{
			// Reset so the first step after standing still doesn't fire instantly.
			FootstepTimer = 0.0f;
		}

		// Biome poll — once per second, query the worldgen subsystem at
		// our current position. If a manually-placed zone is already
		// active, defer to it (ActiveBiomeStack non-empty).
		BiomePollAccum += DeltaTime;
		if (BiomePollAccum >= 1.0f && ActiveBiomeStack.Num() == 0)
		{
			BiomePollAccum = 0.0f;
			if (UWorld* W = GetWorld())
			{
				if (UQRWorldGenSubsystem* Sub = W->GetSubsystem<UQRWorldGenSubsystem>())
				{
					if (Sub->bGenerated)
					{
						const FName Biome = Sub->GetBiomeAt(GetActorLocation());
						if (Biome != LastPolledCellBiome)
						{
							// Record first, so a biome with no BP_ asset
							// isn't retried (and warned about) every second.
							LastPolledCellBiome = Biome;

							float O2Drain = (Biome == FName(TEXT("HazardBelt")))
								? HazardBeltOxygenDrainPerSecond : 0.0f;

							// Look up the BP_<biome> data asset under the
							// canonical path and swap ambient if found.
							const FString AssetPath = FString::Printf(
								TEXT("/Game/QuietRift/Data/Biomes/BP_%s.BP_%s"),
								*Biome.ToString(), *Biome.ToString());
							if (UQRBiomeProfile* Profile = LoadObject<UQRBiomeProfile>(
								nullptr, *AssetPath, nullptr, LOAD_NoWarn | LOAD_Quiet))
							{
								ApplyBiomeProfile(Profile);
								O2Drain = FMath::Max(O2Drain, Profile->OxygenDrainPerSecond);
							}
							if (Survival) Survival->OxygenDrainPerSecond = O2Drain;
						}
					}
				}
			}
		}
	}
}

void AQRCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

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

	AddMovementInput(GetActorForwardVector(), MovementVector.Y);
	AddMovementInput(GetActorRightVector(),   MovementVector.X);
}

void AQRCharacter::Look(const FInputActionValue& Value)
{
	FVector2D LookVector = Value.Get<FVector2D>();

	// Slow the mouse when aiming. Resolve the view component the SAME way
	// SetADS does (FindComponentByClass), so we read the exact instance the
	// ADS state was set on -- reading the C++ FPView member could be a
	// different component than a BP-added one, which is why the slowdown
	// wasn't applying even though the FOV zoom (driven by that other
	// component) was.
	UQRFPViewComponent* View = CachedView;
	if (!View) View = FindComponentByClass<UQRFPViewComponent>();
	if (View && View->IsADS())
	{
		LookVector *= View->ADSLookSensitivityMult;
	}

	// User sensitivity from the settings widget (persisted + live-pushed).
	LookVector *= MouseSensitivityMult;

	AddControllerYawInput(LookVector.X);
	AddControllerPitchInput(LookVector.Y);
}

void AQRCharacter::StartSprint()
{
	if (!CanSprint()) return;
	SetSprinting(true);
	// Replicated bIsSprinting + server movement speed — without the RPC
	// the server never knew a client was sprinting (rubber-banding).
	if (!HasAuthority()) Server_SetSprinting(true);
}

void AQRCharacter::StopSprint()
{
	SetSprinting(false);
	if (!HasAuthority()) Server_SetSprinting(false);
}

void AQRCharacter::Server_SetSprinting_Implementation(bool bSprint)
{
	if (bSprint && !CanSprint()) return;
	SetSprinting(bSprint);
}

void AQRCharacter::HandleCrouchPressed()
{
	if (bIsCrouched) UnCrouch();
	else Crouch();
}

void AQRCharacter::SetSprinting(bool bSprint)
{
	bIsSprinting = bSprint;
	RefreshMovementSpeed();

	// Sprinting drains fatigue faster (handled in survival tick through locomotion tags)
}

void AQRCharacter::RefreshMovementSpeed()
{
	UCharacterMovementComponent* Move = GetCharacterMovement();
	if (!Move) return;
	float Mult = bIsOverEncumbered ? 0.5f : 1.0f;
	// Fractures, severe bleeding, exhaustion, suffocation. Computed by the
	// survival component but never applied before.
	if (Survival) Mult *= Survival->GetMovementSpeedMultiplier();
	Move->MaxWalkSpeed         = (bIsSprinting ? SprintSpeed : WalkSpeed) * Mult;
	Move->MaxWalkSpeedCrouched = CrouchSpeed * Mult;   // crouched movement reads this, not MaxWalkSpeed
}

bool AQRCharacter::CanSprint() const
{
	if (!Survival) return !bIsOverEncumbered;
	// Survival owns the full block check (exhausted / suffocating / severe
	// fracture) so the character only has to also enforce encumbrance.
	return !Survival->IsSprintBlockedByCondition() && !bIsOverEncumbered;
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
	if (!CurrentInteractable.IsValid()) return;

	auto* Frame=Cast<AQRFramePiece>(CurrentInteractable.Get());
	if (Build && Build->bBuildModeActive)
	{
		if (!GetTopOpenModal()) NotifyHUD(Build->RequestRemoval(CurrentInteractable.Get()));
		return;
	}
	if ((Frame && Frame->IsTerminal()) || CurrentInteractable->IsA<AQRDepotActor>())
	{
		if (!HasAuthority())
		{
			NotifyHUD(FText::FromString(TEXT("Settlement controls are host-only.")));
			return;
		}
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
		Server_Interact(CurrentInteractable.Get());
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
			QRUISound::PlayDeny(this);
			NotifyHUD(Weapon->bIsJammed
				? NSLOCTEXT("QR", "FireJammed", "Jammed. Press R to clear it.")
				: NSLOCTEXT("QR", "FireEmpty", "Empty. Press R to reload."));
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
		bAimed = View->IsADS();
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
		Weapon->FireNoiseRadiusMeters * 100.0f * (Weapon->bHasSuppressor ? 0.3f : 1.0f), false);
}

void AQRCharacter::TellOwner(const FText& Message)
{
	// A guest's HUD lives on their machine: NotifyHUD on the server finds
	// none. The swing result RPC carries a line and redraws the bar.
	if (HasAuthority() && !IsLocallyControlled() && GetController())
	{
		Client_ToolSwingResult(0, Message);
		return;
	}
	NotifyHUD(Message);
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

	// F10-2: R while jammed clears the jam. Nothing else ever called
	// ClearJam, so the first survival jam used to end that gun for good.
	if (Weapon->bIsJammed)
	{
		Weapon->ClearJam();
		TellOwner(Weapon->FoulingFactor > QRCombatRules::FoulingGrace
			? NSLOCTEXT("QR", "JamClearedFouled", "Jam cleared. This gun is fouled: use a Gun Cleaning Kit.")
			: NSLOCTEXT("QR", "JamCleared", "Jam cleared."));
		return;
	}

	// The timer (or a reload notify) ends it through CompleteReload, which
	// takes the rounds from the inventory in survival (F10-4).
	if (Weapon->BeginReload() == EQRReloadResult::NoAmmo)
	{
		const FName AmmoId = Weapon->GetReloadAmmoId();
		const UQRItemDefinition* AmmoDef = UQRItemDefinition::FindById(AmmoId);
		const FText AmmoName = (AmmoDef && !AmmoDef->DisplayName.IsEmpty())
			? AmmoDef->DisplayName : FText::FromName(AmmoId);
		TellOwner(FText::Format(NSLOCTEXT("QR", "NoAmmo", "No {0}."), AmmoName));
		QRUISound::PlayDeny(this);
	}
}

void AQRCharacter::HandleWeaponAmmoChanged(int32 Remaining)
{
	if (!HasAuthority() || !Weapon || Weapon->IsAmmoFree()) return;
	if (UQRItemInstance* Hand = LastConfiguredHand.Get())
	{
		Hand->LoadedRounds = FMath::Max(0, Remaining);
	}
}

void AQRCharacter::ConfigureWeaponForHand(UQRItemInstance* HandInst, const UQRItemDefinition* HandDef)
{
	if (!Weapon || !HandDef) return;

	// Fire mode, rate of fire, magazine size and ammo id for this gun
	// (name-based until the armory DataTable is wired into C++). Runs on
	// the owning client too so its hold-to-fire cadence matches.
	Weapon->CancelReload();   // an in-flight reload belonged to the previous gun
	Weapon->ConfigureForWeaponId(HandDef->ItemId);
	if (!HasAuthority()) return;

	// A1/A2: creative (read at use time from the replicated game state,
	// F10-10) never spends ammo; nor does a gun with no ammo id (F10-5).
	Weapon->bUnlimitedAmmo = AQRGameState::IsCreativeMode(this) || Weapon->AmmoItemId.IsNone();
	Weapon->bIsJammed = false;
	Weapon->BindItemInstance(HandInst);   // fouling is this gun's own condition
	if (Weapon->IsAmmoFree())
	{
		Weapon->CurrentAmmo = Weapon->MagazineCapacity;
	}
	else
	{
		// F10-3: this gun's own magazine. A never-loaded gun (-1) comes
		// with a full magazine, like a weapon found loaded.
		if (HandInst && HandInst->LoadedRounds < 0)
		{
			HandInst->LoadedRounds = Weapon->MagazineCapacity;
		}
		Weapon->CurrentAmmo = HandInst
			? FMath::Clamp(HandInst->LoadedRounds, 0, Weapon->MagazineCapacity)
			: 0;
	}
	Weapon->WeaponState = (Weapon->CurrentAmmo > 0 || !Weapon->UsesAmmo())
		? EQRWeaponState::Ready : EQRWeaponState::Empty;
}

void AQRCharacter::Server_Interact_Implementation(AActor* Target)
{
	DoInteract(Target);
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
	else                Server_ColonistTalk(Colonist, Cmd);
}

void AQRCharacter::Server_ColonistTalk_Implementation(AQRNPCColonist* Colonist, uint8 Cmd)
{
	DoColonistTalk(Colonist, Cmd);
}

void AQRCharacter::DoColonistTalk(AQRNPCColonist* Colonist, uint8 Cmd)
{
	// Same reach as the menu's own auto-close, plus lag slack.
	if (!Colonist || Cmd > static_cast<uint8>(EQRColonistTalkCmd::NextRole) ||
		FVector::Dist(Colonist->GetActorLocation(), GetActorLocation()) > 1000.0f)
	{
		return;
	}
	const FText Reply = Colonist->HandleTalk(this, static_cast<EQRColonistTalkCmd>(Cmd));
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
			Container->TryLoot(this);
		}
	}

	// Auto-pickup if the target is an AQRWorldItem (dropped / placed item).
	if (AQRWorldItem* WorldItem = Cast<AQRWorldItem>(Target))
	{
		WorldItem->TryPickup(this);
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
			NotifyHUD(NSLOCTEXT("QR", "HarvestDepleted", "Picked clean. It will grow back."));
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

			TArray<FString> Received;
			int32 Dropped = 0;
			const int32 Gathered = GrantHarvestYields(Node, Got, bTree, Received, Dropped);
			if (IsLocallyControlled() && (Gathered>0 || Dropped>0))
			{
				const auto* Rock=Cast<AQRMineralNode>(Node);
				const bool bWood=bTree || (Rock && Rock->Kind==EQRNodeKind::Sticks);
				const auto Surface=bWood ? EQRFootSurface::Wood :
					(Rock && Rock->Kind!=EQRNodeKind::Fiber) ? EQRFootSurface::Gravel : EQRFootSurface::Leaves;
				QRUISound::PlayGather(this,Node->GetActorLocation(),Surface,false);
				GatherTimeLeft=.34f;
			}
			if (Dropped>0)
				NotifyHUD(FText::FromString(FString::Printf(TEXT("Pack full. %d left at your feet."),Dropped)));
			if (bTwigsDone)
			{
				NotifyHUD(SwingTag.IsValid() ? SwingHint : NSLOCTEXT("QR", "TreeBareHandsDone",
					"No more dead twigs in reach. Logs need an axe; bark and resin need a cutting edge (knap a stone flake)."));
			}
			else if (bHandPicked)
			{
				if (Gathered > 0)
				{
					NotifyHUD(FText::Format(NSLOCTEXT("QR", "TreeTwigs",
						"Snapped off {0} dead twig(s). An axe takes logs; a stone flake strips bark and resin."),
						FText::AsNumber(Gathered)));
				}
			}
			else if (Gathered > 0)
			{
				NotifyHUD(FText::FromString(FString::Join(Received,TEXT("   /   "))));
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
					NSLOCTEXT("QR", "CrashUnlocked", "Breached {0} — interior accessible."),
					FText::FromName(Crash->ArchetypeId)));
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

void AQRCharacter::NotifyHUD(const FText& Message)
{
	// Route through AQRHUD::PushNotification when the HUD subclass is in
	// use (BP implements the visual); always mirror to the log so the
	// message is never silently lost while the widget side is unbuilt.
	UE_LOG(LogTemp, Log, TEXT("[QR HUD] %s"), *Message.ToString());
	if (APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		if (AQRHUD* HUD = Cast<AQRHUD>(PC->GetHUD()))
		{
			HUD->PushNotification(Message, 5.0f, false);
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
			TellOwner(NSLOCTEXT("QR", "FilterWorn", "Your water filter is worn out."));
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
			TellOwner(NSLOCTEXT("QR", "BrineNeedsFilter", "Too salty to carry: needs a filter."));
			QRUISound::PlayDeny(this);
			return;
		}
		const bool bNewSafe = bFiltered;
		// Topping up safe water with unsafe water spoils the lot.
		Held->bLiquidSafe = (Held->LiquidML <= 0) ? bNewSafe : (Held->bLiquidSafe && bNewSafe);
		Held->LiquidML    = Cap;
		if (Held->bLiquidSafe) RecordCampTask(TEXT("FIELD_WATER"));
		WearFilter();
		Inventory->OnInventoryChanged.Broadcast();   // hotbar / inspect labels
		TellOwner(Held->bLiquidSafe
			? NSLOCTEXT("QR", "CanteenFilledSafe", "Canteen filled (filtered).")
			: NSLOCTEXT("QR", "CanteenFilledUnsafe", "Canteen filled: unsafe, boil or filter it."));
		return;
	}

	// Drink straight from the pool. Raw pool water rolls the infection
	// chance; a carried filter makes it safe (and strips brine's salt,
	// as it does for a canteen fill). Raw brine hydrates half as much.
	if (!Survival) return;
	if (IsSlaked())
	{
		TellOwner(NSLOCTEXT("QR", "NotThirsty", "You're not thirsty."));
		return;
	}
	const float ML = (Water->bBrine && !bFiltered) ? Water->DrinkML * 0.5f : Water->DrinkML;
	const bool bWasSick = Survival->HasInjury(EQRInjuryType::Infection);
	Survival->DrinkWater(ML, bFiltered);
	if (bFiltered) RecordCampTask(TEXT("FIELD_WATER"));
	WearFilter();
	if (!bWasSick && Survival->HasInjury(EQRInjuryType::Infection))
	{
		TellOwner(NSLOCTEXT("QR", "WaterSick", "That water has made you sick. Antibiotics cure it; boil or filter water first."));
		return;
	}
	TellOwner(bFiltered
		? FText::Format(NSLOCTEXT("QR", "DrankFiltered", "Drank from the {0} (filtered)."), Water->DisplayName)
		: FText::Format(NSLOCTEXT("QR", "DrankRaw", "Drank from the {0}. Unfiltered water can make you sick."), Water->DisplayName));
}

void AQRCharacter::DrinkFromCanteen(UQRItemInstance* Canteen)
{
	if (!Canteen || !Survival || !Inventory) return;
	if (Canteen->LiquidML <= 0)
	{
		Canteen->LiquidML    = 0;
		Canteen->bLiquidSafe = false;
		TellOwner(NSLOCTEXT("QR", "CanteenEmpty", "Canteen is empty."));
		QRUISound::PlayDeny(this);
		return;
	}
	if (IsSlaked())
	{
		TellOwner(NSLOCTEXT("QR", "NotThirsty", "You're not thirsty."));
		return;
	}
	const int32 Sip = FMath::Min(250, Canteen->LiquidML);
	const bool bSafe = Canteen->bLiquidSafe;
	const bool bWasSick = Survival->HasInjury(EQRInjuryType::Infection);
	Survival->DrinkWater(static_cast<float>(Sip), bSafe);
	if (bSafe) RecordCampTask(TEXT("FIELD_WATER"));
	Canteen->LiquidML -= Sip;
	if (Canteen->LiquidML <= 0)
	{
		Canteen->LiquidML    = 0;
		Canteen->bLiquidSafe = false;   // an empty canteen holds nothing safe
	}
	Inventory->OnInventoryChanged.Broadcast();
	if (!bWasSick && Survival->HasInjury(EQRInjuryType::Infection))
	{
		TellOwner(NSLOCTEXT("QR", "WaterSick", "That water has made you sick. Antibiotics cure it; boil or filter water first."));
		return;
	}
	TellOwner(FText::Format(NSLOCTEXT("QR", "CanteenDrank", "Drank {0} mL{1}. {2} mL left."),
		FText::AsNumber(Sip),
		bSafe ? FText::GetEmpty() : NSLOCTEXT("QR", "CanteenDrankUnsafe", " of unsafe water"),
		FText::AsNumber(Canteen->LiquidML)));
}

bool AQRCharacter::WantsToBoilAt(const AQRCraftingBench* Bench) const
{
	if (!Bench || !Bench->HasOpenFire() || !Inventory) return false;
	const UQRItemInstance* Held = Inventory->HandSlot;
	const UQRItemDefinition* Def = (Held && Held->IsValid()) ? Held->Definition.Get() : nullptr;
	return Def && Def->LiquidCapacityML > 0 && Held->LiquidML > 0 && !Held->bLiquidSafe;
}

void AQRCharacter::UsePurifyPellets(UQRItemInstance* Pouch)
{
	if (!Pouch || !Inventory) return;
	auto Unsafe = [](const UQRItemInstance* I)
	{
		return I && I->IsValid() && I->Definition && I->Definition->LiquidCapacityML > 0
			&& I->LiquidML > 0 && !I->bLiquidSafe;
	};
	// The pouch is in hand, so the canteen is in the offhand or the pack.
	UQRItemInstance* Canteen = Unsafe(Inventory->OffhandSlot) ? Inventory->OffhandSlot.Get() : nullptr;
	for (UQRItemInstance* I : Inventory->Items)
	{
		if (Canteen) break;
		if (Unsafe(I)) Canteen = I;
	}
	if (!Canteen)
	{
		TellOwner(NSLOCTEXT("QR", "NothingToPurify", "No unsafe water to purify."));
		QRUISound::PlayDeny(this);
		return;
	}
	Canteen->bLiquidSafe = true;   // before the consume: its broadcast refreshes the labels
	RecordCampTask(TEXT("FIELD_WATER"));
	const int32 ML = Canteen->LiquidML;
	if (Inventory->ConsumeInstance(Pouch, 1) && !Pouch->IsValid() && Hotbar)
	{
		Hotbar->ForgetInstance(Pouch);
	}
	TellOwner(FText::Format(NSLOCTEXT("QR", "PurifiedWater", "Purified {0} mL of water."), FText::AsNumber(ML)));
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
	if (const auto* Frame=Cast<AQRFramePiece>(Target))
	{
		if (Frame->Unfinished()) Verb=FText::FromString(FString::Printf(TEXT("Help build  %d%%"),FMath::FloorToInt(Frame->Completion()*100.f)));
		else if (Frame->NeedsRepair()) Verb=FText::FromString(FString::Printf(TEXT("Repair  %d%%"),FMath::FloorToInt(Frame->Integrity()*100.f)));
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
		Verb=FText::FromString(PendingRest.IsValid() && GetWorld()->GetTimeSeconds()<RestConfirmUntil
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
		Name = Crash->DisplayName.IsEmpty() ? FText::FromName(Crash->ArchetypeId) : Crash->DisplayName;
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

void AQRCharacter::HandleJumpPressed()
{
	// Try a vault first; fall through to Jump only if no obstacle ahead.
	if (Vault && Vault->TryVault()) return;
	Jump();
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
	if (!HasAuthority()) { Server_DropHeld(); return; }
	DoDropHeld();
}

void AQRCharacter::Server_DropHeld_Implementation()
{
	DoDropHeld();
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

void AQRCharacter::UseCleaningKit(UQRItemInstance* Kit)
{
	if (!Kit || !Inventory) return;
	// The kit is in hand, so the gun is in the off hand or the pack: the
	// most fouled firearm carried.
	UQRItemInstance* Gun = nullptr;
	float Worst = 1.0f;
	auto Consider = [&](UQRItemInstance* I)
	{
		const UQRItemDefinition* D = (I && I->IsValid()) ? I->Definition.Get() : nullptr;
		if (!D || D->Category != EQRItemCategory::Weapon || D->MaxDurability <= 0.0f || I->Durability < 0.0f
			|| !UQRWeaponComponent::IsFirearmId(D->ItemId)) return;
		const float Condition = I->Durability / D->MaxDurability;
		if (Condition < Worst - 0.005f)
		{
			Worst = Condition;
			Gun = I;
		}
	};
	Consider(Inventory->OffhandSlot.Get());
	for (UQRItemInstance* I : Inventory->Items) Consider(I);
	if (!Gun)
	{
		TellOwner(NSLOCTEXT("QR", "NothingToClean", "No fouled gun to clean. Carry it in your pack, not your hand."));
		QRUISound::PlayDeny(this);
		return;
	}
	Gun->Durability = Gun->Definition->MaxDurability;
	const FText GunName = Gun->Definition->DisplayName.IsEmpty()
		? FText::FromName(Gun->Definition->ItemId) : Gun->Definition->DisplayName;
	if (Inventory->ConsumeInstance(Kit, 1) && !Kit->IsValid() && Hotbar)
	{
		Hotbar->ForgetInstance(Kit);
	}
	Inventory->OnInventoryChanged.Broadcast();
	TellOwner(FText::Format(NSLOCTEXT("QR", "GunCleaned", "Cleaned the {0}."), GunName));
}

void AQRCharacter::TryUseHeld(bool bPressed)
{
	if (bPressed && IsToolSwapping()) return;
	if (!HasAuthority())
	{
		// Local ADS so the owning client's view zooms immediately — the
		// server's FPView copy (set in DoUseHeld) is not the one this
		// client's camera reads.
		ApplyLocalADSPreview(bPressed);
		Server_UseHeld(bPressed);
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
	if (Def->Category == EQRItemCategory::Weapon || Def->Category == EQRItemCategory::Attachment)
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

void AQRCharacter::Server_UseHeld_Implementation(bool bPressed)
{
	DoUseHeld(bPressed);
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

	// W4: a canteen drinks from itself. Before the category switch: it's
	// a Tool, which the switch ignores.
	if (Def->LiquidCapacityML > 0)
	{
		DrinkFromCanteen(Held);
		return;
	}

	// W5 / F10-7: filter pellets purify a canteen. By id, before the
	// switch: the pouch's category has no use branch there.
	static const FName PelletsId(TEXT("CON_FILTER_PELLETS_POUCH"));
	if (Def->ItemId == PelletsId)
	{
		UsePurifyPellets(Held);
		return;
	}

	// The cleaning kit, by id like the pellets: it is a Component.
	static const FName CleaningKitId(TEXT("CON_GUN_CLEANING_KIT"));
	if (Def->ItemId == CleaningKitId)
	{
		UseCleaningKit(Held);
		return;
	}

	switch (Def->Category)
	{
	case EQRItemCategory::Weapon:
	case EQRItemCategory::Attachment:
		if (UQRFPViewComponent* View = FindComponentByClass<UQRFPViewComponent>())
		{
			View->SetADS(true);
			bUseStartedADS = true;
		}
		break;

	case EQRItemCategory::Food:
		if (!QRCampFood::Usable(Held->SpoilProgress))
		{
			TellOwner(FText::FromString(TEXT("That serving has spoiled. Choose fresh food.")));
			break;
		}
		// A full stomach wasted the serving.
		if (Survival && Survival->Hunger >= Survival->MaxHunger - 0.5f
			&& Survival->Thirst >= Survival->MaxThirst - 0.5f)
		{
			TellOwner(NSLOCTEXT("QR", "NotHungry", "You're full."));
			break;
		}
		// Eat one unit of THIS stack; drop it from the hotbar when empty
		// (used to leave a zero-quantity ghost in the hand).
		if (const bool bWasPoisoned = Survival && Survival->HasInjury(EQRInjuryType::Toxin);
			Survival && Inventory && Survival->ConsumeFood(Held))
		{
			if (Def->ItemId==TEXT("FOD_CAMP_ROAST") || Def->ItemId==TEXT("FOD_COOKED_MEAT"))
				RecordCampTask(TEXT("FIELD_MEAL"));
			TellOwner(FText::FromString(FString::Printf(TEXT("Ate %s   |   Food %.0f   Water %.0f"),
				*Def->DisplayName.ToString(),Survival->Hunger,Survival->Thirst)));
			if (!bWasPoisoned && Survival->HasInjury(EQRInjuryType::Toxin))
				TellOwner(NSLOCTEXT("QR", "FoodSick", "That did not sit right: food poisoning. Antitoxin or Nullmint cures it; cook food first."));
			Inventory->ConsumeInstance(Held, 1);
			if (!Held->IsValid()) Hotbar->ForgetInstance(Held);
		}
		break;

	case EQRItemCategory::Medicine:
		if (Survival && Inventory && ApplyMedicine(Def->ItemId))
		{
			Inventory->ConsumeInstance(Held, 1);
			if (!Held->IsValid()) Hotbar->ForgetInstance(Held);
		}
		break;

	default:
		break;
	}
}

void AQRCharacter::OnCreativeBrowserPressed()
{
	// A1: the item browser is creative-only. Read the replicated flag at
	// use time -- Continue applies the saved mode after BeginPlay.
	if (!AQRGameState::IsCreativeMode(this))
	{
		if (CreativeBrowser && CreativeBrowser->IsOpen()) CreativeBrowser->Toggle();   // close only
		NotifyHUD(NSLOCTEXT("QR", "CreativeOnly", "Creative mode only."));
		QRUISound::PlayDeny(this);
		return;
	}
	OnCreativeBrowserToggled.Broadcast();
	if (CreativeBrowser) CreativeBrowser->Toggle();
}

void AQRCharacter::OnHotbarSlotInput(int32 SlotIndex)
{
	// A number typed into a menu (inventory binding, a search box) must
	// never also switch the held item.
	if (!Hotbar || IsMenuBlockingHotbar()) return;
	Hotbar->SelectSlot(SlotIndex);
	if (IsLocallyControlled()) QRUISound::PlayClick(this);
}

void AQRCharacter::OnHotbarNext()
{
	// GameAndUI forwards wheel input at a scroll boundary or over empty
	// space; any open menu swallows it here.
	if (!Hotbar || IsMenuBlockingHotbar()) return;
	Hotbar->SelectNext();
	if (IsLocallyControlled()) QRUISound::PlayClick(this);
}

void AQRCharacter::OnHotbarPrev()
{
	if (!Hotbar || IsMenuBlockingHotbar()) return;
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
				// Shield on the forearm (strike face = mesh +X), pushed low
				// and toward centre so it frames rather than fills the
				// screen.
				HeldHandAnchor   = FVector(46.0f, -6.0f, -36.0f);
				HeldHandRotation = FRotator(0.0f, -25.0f, 0.0f);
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

	// Scope detection — long-range sniper or any weapon with ItemId
	// containing SNIPER / DMR / SCOPE. The v8 patch's long-range sniper
	// and the 8X / 16X optic attachments drive the magnification tier:
	//   LONGRANGE  → 4× (ScopeFOV baseline)
	//   ATT_8X     → 2× ScopeFOV (=10° effective)
	//   ATT_16X    → 4× ScopeFOV (=5° effective)
	// Name-based until the attachment runtime exposes EquippedAttachmentIds.
	bool bHasScope = false;
	float ScopeZoom = 1.0f;
	if (Inventory && Inventory->HandSlot && Inventory->HandSlot->Definition)
	{
		const FString Id = Inventory->HandSlot->Definition->ItemId.ToString().ToUpper();
		bHasScope = Id.Contains(TEXT("SNIPER"))
				 || Id.Contains(TEXT("DMR"))
				 || Id.Contains(TEXT("SCOPE"))
				 || Id.Contains(TEXT("LONGRANGE"));
		if (Id.Contains(TEXT("LONGRANGE")) || Id.Contains(TEXT("16X")))
		{
			ScopeZoom = 4.0f;
		}
		else if (Id.Contains(TEXT("8X")))
		{
			ScopeZoom = 2.0f;
		}
	}
	if (CachedView)
	{
		CachedView->SetScopeAvailable(bHasScope);
		CachedView->SetScopeZoomMultiplier(ScopeZoom);
	}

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

	if (bIsLeftHanded)
	{
		HeldItemBaseLocation.Y    = -HeldItemBaseLocation.Y;
		HeldItemBaseRotation.Yaw  = -HeldItemBaseRotation.Yaw;
		HeldItemBaseRotation.Roll = -HeldItemBaseRotation.Roll;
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
	}

	HeldItemMesh->SetRelativeLocation(HeldItemBaseLocation);
	HeldItemMesh->SetRelativeRotation(HeldItemBaseRotation);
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
		if (const auto* Item = Inventory->GetEquippedArmour(Kind))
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

float AQRCharacter::FilterIncomingDamage(float Amount, AActor* DamageCauser)
{
	// Frozen behind the loading screen: nothing hurts yet.
	if (bHeldForWorldBuild) return 0.0f;

	float Incoming = Amount;
	UWorld* W = GetWorld();
	const double Now = W ? W->GetTimeSeconds() : 0.0;

	// Shield: a raised shield blocks a KNOWN attacker in front of you. No
	// causer (hazard zones, DoT, falls) = unblockable.
	if (DamageCauser && Weapon && Weapon->bIsShield && FPView && FPView->IsADS())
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
		}
	}

	// Hit feedback. Rate-limited: hazard zones and the fogleech swarm
	// apply damage every frame.
	if (Incoming > 0.0f && Now - LastHitSfxTime >= 0.4)
	{
		LastHitSfxTime = Now;
		QRUISound::PlayHitImpact(this, GetActorLocation());
	}
	return Incoming;
}

void AQRCharacter::Landed(const FHitResult& Hit)
{
	Super::Landed(Hit);
	if (!HasAuthority() || !Survival || Survival->bIsDead) return;

	const float ImpactSpeed = -GetVelocity().Z;
	if (ImpactSpeed <= FallDamageMinSpeed) return;

	// Falls bypass armour and shield (DrainHealth), so play the hit cue here.
	const float Dmg = (ImpactSpeed - FallDamageMinSpeed) * FallDamagePerSpeed;
	Survival->DrainHealth(Dmg);
	if (ImpactSpeed >= FallFractureSpeed && !Survival->bIsDead)
	{
		Survival->AddInjury(EQRInjuryType::Fracture, EQRInjurySeverity::Severe);
	}
	QRUISound::PlayHitImpact(this, GetActorLocation());
	UE_LOG(LogTemp, Log, TEXT("[QRCharacter] Fall: %.0f cm/s -> %.0f dmg"), ImpactSpeed, Dmg);
}

bool AQRCharacter::ApplyMedicine(FName ItemId)
{
	if (!Survival) return false;
	const FString S = ItemId.ToString().ToUpper();
	bool bUsed = false;

	// Treatments by id. Every MED_ item used to be a flat +25 HP that
	// cured nothing, so infection/toxin/fracture were effectively fatal.
	auto Treat = [&](EQRInjuryType Type, float Heal)
	{
		if (Survival->TreatInjury(Type, Heal)) bUsed = true;
	};
	auto Heal = [&](float Amount)
	{
		if (Survival->Health < Survival->MaxHealth)
		{
			Survival->ApplyHealing(Amount);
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
		TellOwner(NSLOCTEXT("QR", "MedNothingToTreat", "Nothing for that to treat."));
	}
	else
	{
		const UQRItemDefinition* MedDef = UQRItemDefinition::FindById(ItemId);
		TellOwner(FText::Format(NSLOCTEXT("QR", "MedUsed", "Used {0}.   Health {1}"),
			(MedDef && !MedDef->DisplayName.IsEmpty()) ? MedDef->DisplayName : FText::FromName(ItemId),
			FText::AsNumber(FMath::RoundToInt(Survival->Health))));
	}
	return bUsed;
}

void AQRCharacter::OnDied_Implementation()
{
	// Death cry, then teardown.
	QRUISound::PlayDeathCry(this, GetActorLocation());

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
	if (PC && PC->IsLocalController()) PC->EnableInput(PC);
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

// ─── Biome ambient audio ─────────────────────────────────────────────

void AQRCharacter::ApplyBiomeProfile(UQRBiomeProfile* Profile)
{
	if (!Profile) return;
	if (Survival) Survival->OxygenDrainPerSecond = Profile->OxygenDrainPerSecond;
	if (!BiomeAmbient) return;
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
		if (Survival) Survival->OxygenDrainPerSecond = 0.0f;
	}
}

bool AQRCharacter::HasBiomeAmbience() const
{
	return BiomeAmbient && BiomeAmbient->IsPlaying();
}
