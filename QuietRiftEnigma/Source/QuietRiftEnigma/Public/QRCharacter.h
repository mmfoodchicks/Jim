#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "QRTypes.h"
#include "QRSurvivalRules.h"
#include "QRPaceRules.h"
#include "QRCharacter.generated.h"

class UUserWidget;
class UQRInventoryComponent;
class UQRSurvivalComponent;
class UQRWeaponComponent;
class UQRFactionComponent;
class UQRFPViewComponent;
class UQRVaultComponent;
class UQRHotbarComponent;
class UQRLookComponent;
class UQRCarriedLightComponent;
class UQREyepieceComponent;
class UQRBuildModeComponent;
class UQRItemInstance;
class UQRItemDefinition;
class UCameraComponent;
class UStaticMeshComponent;
class USpringArmComponent;
class UInputMappingContext;
class UInputAction;
class UAnimSequence;
class USkeletalMesh;
class AQRNPCColonist;
class UQRColonistTalkWidget;

enum class EQRFootSurface : uint8;
enum class EQRFootGait : uint8;

// What a NotifyHUD line is about: picks the sound that goes with it.
enum class EQRNote : uint8
{
	Plain, Good, Refused, PickedUp, GatheredWood, GatheredStone, GatheredLeaves
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnInteract, AActor*, Target);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnCrouchToggled);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnCreativeBrowserToggled);

// The player character — first-person, with all survival/inventory components wired
UCLASS(BlueprintType, Blueprintable)
class QUIETRIFTENIGMA_API AQRCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	AQRCharacter();

	// ── Components ───────────────────────────
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UQRInventoryComponent> Inventory;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UQRSurvivalComponent> Survival;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UQRWeaponComponent> Weapon;

	// The look chosen in the character creator, on the body the others see.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UQRLookComponent> LookComp;

	// The torch in the hand and the headlamp in the pack.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UQRCarriedLightComponent> CarriedLight;

	// The map eyepiece in the pack: the late map on the HUD.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UQREyepieceComponent> Eyepiece;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UQRFactionComponent> Faction;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UQRVaultComponent> Vault;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UQRHotbarComponent> Hotbar;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UQRBuildModeComponent> Build;

	// Crafting in the hands (Station.Hand): the primitive tier -- cordage,
	// knapped flakes, hafted stone tools -- with no bench. B opens it.
	// Pulls from and delivers to the pack.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<class UQRCraftingComponent> HandCrafting;

	// First-person view driver (ADS state + FOV interpolation). RMB
	// SetADS(true) lowers weapon spread because GetEffectiveSpreadDegrees
	// reads bIsAimed from this component.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UQRFPViewComponent> FPView;

	// Bad air, contamination, cold and radiation around this player.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<class UQRExposureComponent> Exposure;

	// Generates runtime navmesh tiles around the player (see ctor note).
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<class UNavigationInvokerComponent> NavInvoker;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera")
	TObjectPtr<UCameraComponent> FirstPersonCamera;

	// First-person arm mesh
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Visuals")
	TObjectPtr<USkeletalMeshComponent> ArmsMesh;

	// Mesh shown when the player is holding an item. Attaches to ArmsMesh
	// at SOCKET_GripPoint if that socket exists, otherwise to the arms root.
	// Driven by Hotbar's active slot → inventory HandSlot → this mesh's
	// static mesh is set from the item definition's WorldMesh.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Visuals")
	TObjectPtr<UStaticMeshComponent> HeldItemMesh;

	// Third-person copy of the held item on the body's right hand, so
	// co-op partners see what you carry, the swap and the swing. The owner
	// never sees it (first person draws HeldItemMesh); it casts the own
	// shadow like the body does.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Visuals|ThirdPerson")
	TObjectPtr<UStaticMeshComponent> HeldItemMeshTP;

	// Bone the third-person item rides on.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Visuals|ThirdPerson")
	FName ThirdPersonHandBone = TEXT("hand_r");

	// Hold angle in the body's component space when equipped: the item's
	// +X (head / muzzle) points this far above the body's forward.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Visuals|ThirdPerson")
	float ThirdPersonHoldPitch = 50.0f;

	// ── Tool swing (2026-12-18) ──────────────
	// Left click with a tool (axe, pick, stone flake, sickle) swings it.
	// The hit lands at contact, SwingContactSeconds into the swing, along
	// the view out to SwingReachCm. Tools wear ToolWearPerHit on contact
	// (a quarter of it on the wrong material). Guns and melee weapons keep
	// the weapon path; bare hands keep F gathering.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tools|Swing", meta = (ClampMin = "50"))
	float SwingReachCm = 230.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tools|Swing", meta = (ClampMin = "0.2"))
	float SwingCycleSeconds = 0.8f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tools|Swing", meta = (ClampMin = "0.05"))
	float SwingContactSeconds = 0.3f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tools|Swing", meta = (ClampMin = "0"))
	float ToolWearPerHit = 1.0f;

	// Damage a tool does to an animal it hits.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tools|Swing", meta = (ClampMin = "0"))
	float ToolHitDamage = 14.0f;

	// True while the hotbar is lowering / raising the held item. Attacks,
	// swings, reloads and item use wait for it.
	UFUNCTION(BlueprintPure, Category = "Tools")
	bool IsToolSwapping() const;

	// ── Third-person body (co-op partners + own shadow) ───────────
	// Assigned on BeginPlay when GetMesh() has no asset -- same soft-ptr
	// convention as AQRNPCActor::DefaultSkeletalMesh, stamped by
	// qr_assign_npc_appearance.py so player + villagers share the
	// Mannequin.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Visuals|ThirdPerson")
	TSoftObjectPtr<USkeletalMesh> DefaultBodyMesh;

	// Single-node locomotion set for the third-person body. Bypasses the
	// empty ABP_QRPlayer state machine entirely: BeginPlay flips GetMesh()
	// into AnimationSingleNode mode; Tick swaps sequences on velocity
	// edges exactly like the NPC brain. Partners + shadow stop T-posing.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Visuals|ThirdPerson")
	TSoftObjectPtr<UAnimSequence> TPIdleAnim;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Visuals|ThirdPerson")
	TSoftObjectPtr<UAnimSequence> TPWalkAnim;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Visuals|ThirdPerson")
	TSoftObjectPtr<UAnimSequence> TPRunAnim;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Visuals|ThirdPerson")
	TSoftObjectPtr<UAnimSequence> TPCrouchAnim;

	// ── Input ─────────────────────────────────
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputMappingContext> DefaultMappingContext;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> MoveAction;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> LookAction;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> JumpAction;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> CrouchAction;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> InteractAction;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> FireAction;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> ReloadAction;

	// I — toggles full inventory grid overlay.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> InventoryAction;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> SprintAction;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> LeanLeftAction;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> LeanRightAction;

	// Drop the currently-held hotbar item. Bind to G (or whatever — must NOT
	// be Q/E, those are lean).
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> DropAction;

	// Toggle the creative item-browser widget. Bind to Tab. The character
	// fires OnCreativeBrowserToggled; the WBP_CreativeBrowser widget listens
	// and shows/hides itself.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> CreativeBrowserAction;

	// One action per slot 1..9. The character binds each with the slot
	// index as a payload so a single OnHotbarSlotInput handler routes them.
	// Leave entries null to skip wiring a particular slot in C++ (BP can
	// still drive Hotbar->SelectSlot directly).
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TArray<TObjectPtr<UInputAction>> HotbarSlotActions;

	// Mouse-wheel cycle for the hotbar (optional, recommended).
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> HotbarNextAction;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> HotbarPrevAction;

	// Right-mouse "use held item" — dispatches by item category:
	//   Weapon   → SetADS on press, clear ADS on release
	//   Food     → ConsumeFood (one-shot, press only)
	//   Medicine → ApplyHealing (one-shot)
	//   Other    → no-op
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> UseHeldAction;

	// Esc — toggles pause menu overlay.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> PauseAction;

	// K — toggles the Codex (discovery / lore) screen.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> CodexAction;

	// M: unfolds the player's own map.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> MapAction;

	// Hold V to study wildlife without consuming the target.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> FieldStudyAction;

	// B — hand crafting (HandCrafting). C stays crouch.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> CraftAction;

	// T: loads the next kind of arrow or bolt carried.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> AmmoTypeAction;

	// H: whistles for the nearest tame animal.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> WhistleAction;

	// L: puts the torch in the hand out and lights it again, or switches the headlamp.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> LightAction;

	// Z: lie flat, and up again.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> ProneAction;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> NightAction;   // answer to "sleep until dawn?"

	// Which edition of the player's keys the runtime map was made from (UQRInputDefaults).
	int32 MappedKeys = INDEX_NONE;

	// ── Config ───────────────────────────────
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Movement")
	float WalkSpeed = 350.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Movement")
	float SprintSpeed = 600.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Movement")
	float CrouchSpeed = 150.0f;

	// Short-term breath, spent by sprinting, jumping and vaulting. Only the
	// machine that controls this pawn keeps it (QRSurvivalRules::FBreath).
	const QRSurvivalRules::FBreath& GetBreath() const { return Breath; }

	bool IsProne() const { return bProne; }
	// Up to a crouch, whether there is room to stand or not.
	void RiseFromProne() { if (bProne) LieFlat(false); }

	// Interaction ray distance (cm)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Interaction")
	float InteractDistance = 250.0f;

	// Camera exposure COMPENSATION (bias, in stops) layered on top of the
	// bounded auto-exposure. 0 = neutral; HIGHER = brighter, LOWER = darker.
	// The camera adapts to day/night on its own; this just nudges it.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera",
		meta = (ClampMin = "-8.0", ClampMax = "8.0"))
	float LockedExposureEV = 0.0f;

	// Live-set the exposure bias on FirstPersonCamera. Tilde console:
	//   QR_Exposure 1     <- brighter
	//   QR_Exposure -1    <- darker
	UFUNCTION(Exec, BlueprintCallable, Category = "Camera")
	void QR_Exposure(float NewEV);

	// ── Weapon recoil ─────────────────────────
	// Recoil kicks the held weapon mesh, not the camera, so firing reads
	// on the gun without yanking the whole view around.

	// Degrees of held-mesh pitch per unit of the weapon's RecoilPitch.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon|Recoil")
	float WeaponRecoilPitchScale = 2.5f;

	// Centimetres the held mesh jolts back toward the camera per shot.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon|Recoil")
	float WeaponRecoilKickback = 4.0f;

	// How fast the kick settles back to the resting pose.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon|Recoil",
		meta = (ClampMin = "1", ClampMax = "30"))
	float WeaponRecoilRecoverySpeed = 9.0f;

	// Multiplier from a weapon's RecoilPitch to the camera/view kick (in
	// controller pitch input units). Higher = bigger screen punch per shot.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon|Recoil",
		meta = (ClampMin = "0", ClampMax = "2"))
	float CameraRecoilScale = 0.18f;

	// Dev-only pink pellet lines + cyan impact spheres on top of the
	// real Niagara fire FX. Off by default.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon|Debug")
	bool bDebugTracerLines = false;

	// ── State ────────────────────────────────
	UPROPERTY(BlueprintReadOnly, Replicated, Category = "Character")
	bool bIsSprinting = false;

	UPROPERTY(BlueprintReadOnly, Replicated, Category = "Character")
	bool bIsOverEncumbered = false;

	// A Suture Wisp's filaments are round the legs: a third of the pace, no
	// running, no jumping.
	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_Ensnared, Category = "Character")
	bool bEnsnared = false;

	UFUNCTION()
	void OnRep_Ensnared();

	// Lies at a shelter and waits for the others, or is awake and has agreed.
	UPROPERTY(ReplicatedUsing = OnRep_LiesDown)
	bool bLiesDown = false;
	UPROPERTY(Replicated)
	bool bAgreesToNight = false;
	UFUNCTION()
	void OnRep_LiesDown();

	// Server. False: nothing to hold on to (dead, or in the saddle).
	bool Ensnare(float Seconds);
	void ShakeOffSnare();

	// Unique survivor ID for save/load tracking
	UPROPERTY(BlueprintReadOnly, Category = "Character")
	FName SurvivorId;

	// Player identity — name, pronouns, voice profile. Drives dialogue
	// substitution via UQRPronounLibrary so NPCs greet the player by the
	// correct name + pronouns. Set at character creation; replicated so
	// clients see the same identity the server uses for dialogue subs.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Character|Identity")
	FQRPlayerIdentity PlayerIdentity;

	// ── Events ───────────────────────────────
	UPROPERTY(BlueprintAssignable, Category = "Character|Events")
	FOnInteract OnInteract;

	// Fires every time the Tab/CreativeBrowserAction key is pressed. The
	// browser widget itself owns the open/closed state — it just toggles
	// on this event.
	UPROPERTY(BlueprintAssignable, Category = "Character|Events")
	FOnCreativeBrowserToggled OnCreativeBrowserToggled;

	// ── Interface ────────────────────────────
	UFUNCTION(BlueprintCallable, Category = "Character")
	void TryInteract();

	// Colonist talk menu (UQRColonistTalkWidget) -> the colonist's
	// HandleTalk on the authority; the reply comes back to the open menu.
	// Cmd is an EQRColonistTalkCmd (QRNPCColonist.h).
	void RequestColonistTalk(AQRNPCColonist* Colonist, uint8 Cmd);

	// The name sheet (UQRMountHusbandryNameWidget) -> the tame animal.
	void RequestNameAnimal(class AQRWildlifeBase* Animal, const FString& Wanted);
	// Host: what they answer, into this player's open talk menu.
	void ReplyFrom(AQRNPCColonist* Colonist, const FText& Reply);

	// Fire the equipped weapon along the camera forward vector. Local
	// caller (input event); routes through Server_Fire on a client.
	UFUNCTION(BlueprintCallable, Category = "Character")
	void TryFireWeapon();

	UFUNCTION(Server, Reliable)
	void Server_Fire(FVector TraceStart, FVector TraceForward, bool bIsAimed, bool bIsMoving);

	// Begin reloading the equipped weapon.
	UFUNCTION(BlueprintCallable, Category = "Character")
	void TryReload();

	UFUNCTION(Server, Reliable)
	void Server_Reload();

	// Authority side of R: clears a jam (F10-2), otherwise starts a reload
	// and toasts a refusal ("No Pistol Rounds").
	void DoReload();

	UFUNCTION(BlueprintCallable, Category = "Character")
	void SetSprinting(bool bSprint);

	UFUNCTION(BlueprintPure, Category = "Character")
	bool CanSprint() const;

	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Character")
	void OnInteractableFound(AActor* Interactable);
	virtual void OnInteractableFound_Implementation(AActor* Interactable) {}

	UFUNCTION(BlueprintNativeEvent, Category = "Character")
	void OnDied();
	virtual void OnDied_Implementation();

	// Server-side respawn-in-place: un-ragdolls, restores collision +
	// input, refills vitals via the Survival component, and teleports to
	// the given transform. Reuses this same pawn (inventory + HUD widgets
	// survive) instead of spawning a fresh one.
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Character")
	void Revive(FVector Location, FRotator Rotation);

	// Death feedback on the machine that owns this pawn. The server's own
	// widget and input calls never reach a co-op guest, so the game mode
	// sends these instead (they run locally for the host).
	UFUNCTION(Client, Reliable)
	void Client_ShowDeathScreen(TSubclassOf<UUserWidget> ScreenClass, float RespawnSeconds, bool bFallen);

	// To a player who is down (AQRFallenMark): who helps, for how long. Empty = nobody now.
	UFUNCTION(Client, Reliable)
	void Client_FallenHelp(const FString& Helper, float Seconds, float Left);

	// They would rather wake at the start than wait.
	UFUNCTION(Server, Reliable)
	void Server_GiveUp();

	UFUNCTION(Client, Reliable)
	void Client_HideDeathScreen();

	// The ragdoll and its undo on every client (the server does its own
	// in OnDied / Revive).
	UFUNCTION(NetMulticast, Reliable)
	void Multicast_SetDeathPose(bool bDead);

	UPROPERTY(Transient)
	TObjectPtr<UUserWidget> DeathScreen;

	// Drop the currently-equipped hotbar item into the world. Dispatches
	// by category: Wildlife → spawn wandering actor; building-prefixed
	// (BLD_) → enter build mode with that piece selected; else → drop
	// as world item.
	UFUNCTION(BlueprintCallable, Category = "Character")
	void TryDropHeld();

	UFUNCTION(Server, Reliable)
	void Server_DropHeld(int32 Number, UQRItemInstance* Seen, bool bOne);   // Number: UQRInventoryComponent::Ask

	// "Use" the held item via right-mouse. Press/release pair lets
	// weapons hold-to-aim while consumables fire once on press.
	UFUNCTION(BlueprintCallable, Category = "Character")
	void TryUseHeld(bool bPressed);

	UFUNCTION(Server, Reliable)
	void Server_UseHeld(int32 Number, bool bPressed);

	// Widget classes spawned for the local player on BeginPlay. Default to
	// the C++ HUD / browser; override in BP to swap in a designer-authored
	// WBP_ version.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UI")
	TSubclassOf<class UQRHotbarHUDWidget> HotbarHUDClass;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UI")
	TSubclassOf<class UQRCreativeBrowserWidget> CreativeBrowserClass;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UI")
	TSubclassOf<class UQRVitalsHUDWidget> VitalsHUDClass;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UI")
	TSubclassOf<class UQRPauseMenuWidget> PauseMenuClass;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UI")
	TSubclassOf<class UQRSettingsWidget> SettingsWidgetClass;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UI")
	TSubclassOf<class UQRCraftingWidget> CraftingWidgetClass;

	// Opened instead of the crafting widget at a Research Bench (S6-8).
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UI")
	TSubclassOf<class UQRResearchWidget> ResearchWidgetClass;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UI")
	TSubclassOf<class UQRDialogueWidget> DialogueWidgetClass;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UI")
	TSubclassOf<class UQRBuildPieceSelectorWidget> BuildPieceSelectorClass;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UI")
	TSubclassOf<class UQRInventoryGridWidget> InventoryGridClass;

	UPROPERTY()
	TObjectPtr<class UQRInventoryGridWidget> InventoryGrid = nullptr;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UI")
	TSubclassOf<class UQRCodexWidget> CodexWidgetClass;

	UPROPERTY()
	TObjectPtr<class UQRCodexWidget> CodexWidget = nullptr;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UI")
	TSubclassOf<class UQRMapWidget> MapWidgetClass;

	UPROPERTY()
	TObjectPtr<class UQRMapWidget> MapWidget = nullptr;

	// Unfolds the map on this player's screen. With a board: the board's
	// page beside it (scouts, report cards).
	void OpenMap(class AQRCartographyBoard* Table);

	// Settings opened via QR_OpenSettings (pause menu or console). Tracked
	// so QRUIInput::ReturnToGame can hand focus back to it (UI-0).
	UPROPERTY()
	TObjectPtr<class UQRSettingsWidget> SettingsWidgetOpen = nullptr;

	// The screen on top, or null. Every screen that takes the mouse goes
	// through QRUIInput::EnterUI, which notes it here, so none can be
	// forgotten; none opens behind another one, so the last is the top one.
	// QRUIInput::ReturnToGame gives the keys back to it.
	class UUserWidget* GetTopOpenModal() const;
	void NoteScreen(class UUserWidget* Screen);
	void CloseTopScreen();

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UI")
	TSubclassOf<class UQRScopeOverlayWidget> ScopeOverlayClass;

	UPROPERTY()
	TObjectPtr<class UQRScopeOverlayWidget> ScopeOverlay = nullptr;

	// Top-right active-mission tracker, bound to the GameMode's director.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UI")
	TSubclassOf<class UQRMissionHUDWidget> MissionHUDClass;

	UPROPERTY()
	TObjectPtr<class UQRMissionHUDWidget> MissionHUD = nullptr;

	// Bottom-right ammo readout — held-weapon icon + magazine / reserve.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UI")
	TSubclassOf<class UQRAmmoHUDWidget> AmmoHUDClass;

	UPROPERTY()
	TObjectPtr<class UQRAmmoHUDWidget> AmmoHUD = nullptr;

	// Opens the settings overlay. Routed through ConsoleCommand from
	// the pause / main menu widgets so they don't take a direct C++
	// dep on the character.
	UFUNCTION(Exec, Category = "UI")
	void QR_OpenSettings();

	// Advances a codex entry to the Researched state. Called when the
	// player completes a "study item" recipe at a workbench, or for
	// testing via the in-game console (Tilde → "QR_StudyItem PLT_LATTICE_BULB").
	UFUNCTION(Exec, BlueprintCallable, Category = "QR|Codex")
	void QR_StudyItem(FName Id);

	UPROPERTY()
	TObjectPtr<class UQRHotbarHUDWidget> HotbarHUD = nullptr;

	UPROPERTY()
	TObjectPtr<class UQRCreativeBrowserWidget> CreativeBrowser = nullptr;

	UPROPERTY()
	TObjectPtr<class UQRVitalsHUDWidget> VitalsHUD = nullptr;

	UPROPERTY()
	TObjectPtr<class UQRPauseMenuWidget> PauseMenu = nullptr;

	// ── Footsteps ────────────────────────────
	// Speed threshold (cm/s) above which a step is allowed to play.
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Audio|Footsteps")
	float FootstepSpeedThreshold = 50.0f;

	// Seconds between footsteps at normal walk speed. Sprinting scales
	// this down proportionally so steps cadence with leg movement.
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Audio|Footsteps")
	float FootstepWalkInterval = 0.45f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Audio|Footsteps")
	float FootstepSprintInterval = 0.30f;

	// Played at 100% volume sprinting / scaled down when walking.
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Audio|Footsteps")
	float FootstepVolumeMult = 0.7f;

	virtual void BeginPlay() override;
	// Runs on the owning client after every possession, including the one
	// a map load does before BeginPlay. Puts the controller back in game
	// input (the main menu leaves UIOnly + cursor, and in PIE that survives
	// OpenLevel) unless a QR modal is open.
	virtual void PawnClientRestart() override;
	virtual void Tick(float DeltaTime) override;

	// ── Loading-screen world build hold (2026-12-11) ─────────────────
	// While AQRGameMode builds the world behind the loading screen, the
	// pawn is frozen: no movement (can't fall through ground that isn't
	// there yet), no move/look/pawn input, no vitals drain, no damage.
	// Authority sets it (the GameMode); the input part applies where the
	// controller is local. Re-applied by BeginPlay and PawnClientRestart,
	// which reset tick / movement / input flags.
	void SetHeldForWorldBuild(bool bHeld);
	bool IsHeldForWorldBuild() const { return bHeldForWorldBuild; }
	// Alive and in the world. Everything a player asks the server for goes
	// through it: here for the pawn's own calls, and through
	// UQRInventoryComponent::MayAct for every numbered request.
	bool CanAct() const;
	static bool MayAct(const AActor* Who);
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	// Routes engine damage (wildlife bites, hazards, anything calling
	// AActor::TakeDamage) into the Survival component's vitals so the
	// player actually loses health and dies. Without this override the
	// base AActor::TakeDamage is a no-op for our health model.
	virtual float TakeDamage(float DamageAmount, const struct FDamageEvent& DamageEvent,
		AController* EventInstigator, AActor* DamageCauser) override;

	// Fall damage. Velocity is still the falling velocity here.
	virtual void Landed(const FHitResult& Hit) override;

	// Landing faster than this (cm/s, ~5 m drop) hurts.
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Survival|Fall")
	float FallDamageMinSpeed = 1000.0f;

	// Damage per cm/s above FallDamageMinSpeed.
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Survival|Fall")
	float FallDamagePerSpeed = 0.12f;

	// Landing faster than this (~13 m drop) also breaks a leg.
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Survival|Fall")
	float FallFractureSpeed = 1600.0f;

	// Oxygen drain in the map's outer hazard belt (no biome asset exists
	// for it, so it's keyed by the worldgen macro-biome name).
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Survival|Oxygen")
	float HazardBeltOxygenDrainPerSecond = 0.5f;

	// A line on this player's HUD, wherever they play. Call it on the server
	// or on the player's own machine: the server sends a co-op guest theirs.
	// An empty message plays the note's sound alone.
	void NotifyHUD(const FText& Message, EQRNote Note = EQRNote::Plain);

	// Server: who or what hurt this person within the last Seconds.
	AActor* HurtLately(double Seconds) const;
	// Host. Seconds since a blow meant for them, and since they were in a fight
	// at all: a blow, a shot of their own, or somebody after them right now (0).
	double SecondsSinceHurt() const;
	double SecondsSinceFight() const;
	// ── Sleeping (QRCharacterCamp.cpp, UQRNightDirector) ────
	// What the hours ahead take out of this body.
	struct FNightCost
	{
		float Hours = 0.f, Food = 0.f, Water = 0.f, IllFood = 0.f, IllWater = 0.f;
		double Seconds = 0.;
		bool bNight = false;
	};
	// Host. Empty = this person can let the hours pass now, else what to do
	// first. Shelter: where they lie down; none: they stay awake.
	FString WhyNotRest(const class AQRFieldShelter* Shelter, FNightCost& Out) const;
	void SpendRest(const FNightCost& Cost, bool bAsleep);
	void SetNightPart(bool bLies, bool bAgrees);
	bool LiesDown() const { return bLiesDown; }
	bool AgreesToNight() const { return bAgreesToNight; }

	// Host. Somebody near means this person harm, or did a moment ago: getting
	// things out of the pack takes time then (QRReachRules.h).
	static bool HasToHurry(const AActor* Who);

	// Server: a blow of their own that the animals heard; a guest's noise bar jumps.
	UFUNCTION(Client, Unreliable)
	void Client_OwnBlow(float RadiusCm);
	// Server: a note was read. The journal opens on its page, unless another
	// screen is open or somebody is shooting at this player.
	void ShowPage(FName Page) { Client_OpenJournalAt(Page); }
	// Server: this player was hit from there; their screen shows the side.
	UFUNCTION(Client, Unreliable)
	void Client_HitFrom(FVector_NetQuantize From, float Amount);

	// What using this item does -- Eat, Drink, Treat, Use -- or empty for
	// something you only hold. RMB in the hand, the item menu in the pack.
	static FText UseVerb(const UQRItemInstance* Item);

	// Use one carried item (server, or asks it): eat, drink, treat, clean,
	// purify, unpack. The item needs not be in the hand.
	void RequestUseItem(UQRItemInstance* Item);

private:
	UFUNCTION(Server, Reliable)
	void Server_Interact(int32 Number, AActor* Target);

	// Colonist talk RPCs (Cmd is an EQRColonistTalkCmd).
	UFUNCTION(Server, Reliable)
	void Server_ColonistTalk(int32 Number, AQRNPCColonist* Colonist, uint8 Cmd);
	UFUNCTION(Client, Reliable)
	void Client_ColonistReply(AQRNPCColonist* Colonist, const FText& Reply);
	void DoColonistTalk(AQRNPCColonist* Colonist, uint8 Cmd);
	void ShowColonistReply(AQRNPCColonist* Colonist, const FText& Reply);
	// Shared interact dispatch (dialogue / loot / pickup / crash breach).
	// Runs on authority — called directly by TryInteract on the host and
	// via Server_Interact for remote clients. Before this existed the
	// authority path only broadcast OnInteract (zero subscribers), so
	// F-interact was dead in single-player.
	void DoInteract(AActor* Target);

	// W3: F at a water source -- fill a held canteen that isn't full,
	// else drink from the pool. Authority; DoInteract calls it before the
	// harvest branch (F10-6).
	void InteractWithWater(class AQRWaterSource* Water);

	// A carried, unbroken EQP_WATER_FILTER (hand, offhand or pack), or null.
	UQRItemInstance* FindWorkingWaterFilter() const;

	// W4: drink up to 250 mL from a held canteen. Authority.
	void DrinkFromCanteen(UQRItemInstance* Canteen);

	// W5 / F10-7: holding a canteen of unsafe water while focused on a
	// fire station. TryInteract checks it BEFORE opening the crafting
	// menu and routes F through the server interact path; DoInteract
	// boils; the prompt reads "[F] Boil water".
	bool WantsToBoilAt(const class AQRCraftingBench* Bench) const;

	// W5 / F10-7: using a Filter Pellets Pouch purifies the first canteen
	// of unsafe water and spends one pouch. Authority.
	void UsePurifyPellets(UQRItemInstance* Pouch);

	// Using a Gun Cleaning Kit cleans the most fouled firearm carried
	// (off hand or pack) and spends one kit. Authority.
	void UseCleaningKit(UQRItemInstance* Kit);

	// Unpack a kit into the pack (KIT_MILITIA_BASIC). Authority.
	void UnpackKit(UQRItemInstance* Kit);

	UFUNCTION(Client, Reliable)
	void Client_NotifyHUD(const FText& Message, uint8 Note);
	UFUNCTION(Client, Reliable)
	void Client_OpenJournalAt(FName Page);
	void OpenJournalAt(FName Page, int32 Tries);
	void ShowNote(const FText& Message, EQRNote Note);
	// Redraws the hotbar now, and on a guest again once the item's new
	// numbers have arrived.
	void RedrawBarSoon();

	UFUNCTION(Server, Reliable)
	void Server_UseItem(int32 Number, UQRItemInstance* Item);
	void UseItem(UQRItemInstance* Item, bool bOutOfPack = false);
	// Spends one of a used stack and lets the hotbar move on.
	void SpendOne(UQRItemInstance* Item);

	// Everyone near this pawn: a blow taken, or its last.
	UFUNCTION(NetMulticast, Unreliable)
	void Multicast_BodyCue(bool bDied);

	// Server_Interact trusts the client's focus only within arm's reach.
	bool WithinInteractReach(const AActor* Target) const;

	// "+3 Stone" from what the pack held before and after.
	TMap<FName, int32> CountCarried() const;
	FString DescribeGain(const TMap<FName, int32>& Before) const;
	// Into the pack; what does not fit goes on the ground. Returns how many
	// were dropped. Authority.
	int32 GiveOrDrop(const UQRItemDefinition* Def, int32 Quantity);

	UFUNCTION()
	void HandleWeaponNotice(const FText& Message);
	// The sight on the gun in the hands: scope overlay and zoom.
	void RefreshScopeView();
	void CycleArrowType();
	void OnWhistlePressed();
	void OnLightPressed();
	UFUNCTION(Server, Reliable)
	void Server_Whistle();
	// H on a tame animal in reach gives it a name instead.
	UFUNCTION(Server, Reliable)
	void Server_NameAnimal(class AQRWildlifeBase* Animal, const FString& Wanted);
	double NextWhistleTime = 0.0;
	double LastWhistleTime = -10.0;   // server
	// A dot, or the next shot's cone while a gun or bow is in the hands.
	void PushReticle();

	// Server: gunfire startles or draws wildlife (rate-limited).
	void ReportGunNoise();
	double NextGunNoiseTime = 0.0;

	// True when the character is (all but) fully hydrated: drinking would
	// only roll the infection chance.
	bool IsSlaked() const;

	void Move(const struct FInputActionValue& Value);
	void Look(const struct FInputActionValue& Value);
	// Shift. Holding it only asks: UpdateSprint (QRCharacterMotion.cpp) runs
	// while the player moves forward, stands, has breath and can carry it.
	void StartSprint();
	void StopSprint();
	void UpdateSprint(float DeltaTime);
	void ApplySprint(bool bSprint);
	// The pace a guest's machine moves its own body at, sent in step with its
	// moves, and the host's word when it does not allow that (QRPaceRules.h).
	UFUNCTION(Server, Reliable)
	void Server_Pace(bool bRuns, uint8 Share);
	UFUNCTION(Client, Reliable)
	void Client_Overruled(bool bMayRun, uint8 Share);
	QRPace::FJudge PaceJudge;     // host, one per guest's body
	QRPace::FWalker PaceWalker;   // guest, own body
	bool bSprintHeld = false;
	QRSurvivalRules::FBreath Breath;
	float LoadRatio() const;
	void HandleCrouchPressed();

	// Z: flat on the ground and up to a crouch again (QRProneRules.h). It is a
	// crouch with a lower body, so whatever asks for a crouch is content.
	void HandlePronePressed();
	void LieFlat(bool bDown);
	void SetProne(bool bDown);
	bool MayLieFlat() const;
	UFUNCTION(Server, Reliable)
	void Server_Prone(bool bDown);
	UFUNCTION()
	void OnRep_Prone();
	void ShowProne();   // the body other players see
	virtual void OnStartCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust) override;
	virtual void OnEndCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust) override;
	UPROPERTY(ReplicatedUsing = OnRep_Prone)
	bool bProne = false;
	bool bProneShown = false;
	double ProneShiftEnds = 0.0;
	bool ShiftsStance() const;
	UFUNCTION(Server, Reliable)
	void Server_Vault();
	// The prologue holds the controls during a scene.
	bool AreControlsLocked() const;
	// Its picture comes from another actor's eyes (the cradle, the fall): no screen opens over it.
	bool IsWatchingScene() const;
	// Client-side mirror of DoUseHeld's weapon-ADS branch so the owning
	// client's FPView zooms immediately (the server copy drives spread).
	void ApplyLocalADSPreview(bool bPressed);
	// Fire input: Started = trigger pull (one shot for every mode);
	// Completed = release. Full-auto sustains via Tick polling bFireHeld
	// so no Enhanced Input trigger config is required.
	void OnFirePressed();
	void OnFireReleased();
	// True while the fire key is held; Tick uses this to drive full-auto.
	bool bFireHeld = false;
	float NextLocalFireTime = 0.0f;
	// Paces the "Empty" / "Jammed" click and line, apart from the fire cadence.
	float NextDryFireNoteTime = 0.0f;
	void HandleJumpPressed();
	void HandleJumpReleased();
	void LeanLeftPressed();
	void LeanLeftReleased();
	void LeanRightPressed();
	void LeanRightReleased();
	void OnDropPressed();
	void OnCreativeBrowserPressed();
	void OnUseHeldPressed();
	void OnUseHeldReleased();
	void OnPausePressed();
	void OnInventoryPressed();
	void OnCodexPressed();
	void OnMapPressed();
	void BeginFieldStudy();
	void EndFieldStudy();
	void TickFieldStudy(float DeltaSeconds);
	void TickFirstNight(float DeltaSeconds);
	void RestAtShelter(class AQRFieldShelter* Shelter);
	// This machine: the eyes go down with a body that lies down, and up again.
	void SettleEyes(float DeltaSeconds);
	// Y: yes to the night somebody else asks for; again: no, or gets up.
	void OnNightKeyPressed();
	UFUNCTION(Server, Reliable)
	void Server_AnswerNight(bool bYes);
	void RecordCampTask(FName Task);
	TWeakObjectPtr<AQRFieldShelter> PendingRest;
	double RestConfirmUntil = 0.;
	double NextRest = 0.;
	bool bConfirmedNight = false;
	float ExposureElapsed = 0.f;
	float GatherTimeLeft = 0.f;
	FVector GatherArmOrigin = FVector::ZeroVector;
	AActor* FindStudyTarget() const;
	void LogFieldStudy(AActor* Subject);
	TWeakObjectPtr<AActor> StudyTarget;
	FName LastStudyId;
	double StudyStarted = 0.;
	float StudyPoll = 0.f;
	bool bStudying = false;
	void OnCraftPressed();
	UFUNCTION() void HandleFieldCraft(FName RecipeId, const TArray<FName>& OutputItemIds);

	// Field Notes: everything that enters the pack counts as handled, so
	// the research component can unlock the primitive ideas (cordage
	// from fiber, knapping from stone...). Authority only.
	UFUNCTION()
	void HandleInvItemAdded(UQRItemInstance* Item, int32 SlotIndex);
	UFUNCTION()
	void HandleInvQuantityAdded(FName ItemId, int32 Delta);
	UFUNCTION()
	void HandleTechNodeUnlocked(FName NodeId);
	void NoteItemDiscovered(FName ItemId);

	// Bare-hand pickings per tree this session: a tree gives a few dead
	// twigs by hand without spending its charges, then needs a tool.
	TMap<TWeakObjectPtr<AActor>, int32> TreeHandPicks;

	// Per-category drop dispatch; runs on the server.
	void DoDropHeld(bool bOne);   // G: all of it; crouched, one
	// Per-category use dispatch; runs on the server.
	void DoUseHeld(bool bPressed);
	// Tracks whether the current RMB hold started an ADS so release can clear it.
	bool bUseStartedADS = false;

	// Currently-open interaction overlays. F toggles them closed; without
	// the guards every F press at a bench stacked another widget copy.
	UPROPERTY()
	TObjectPtr<class UQRCraftingWidget> CraftingWidgetOpen = nullptr;

	UPROPERTY()
	TObjectPtr<class UQRResearchWidget> ResearchWidgetOpen = nullptr;

	UPROPERTY()
	TObjectPtr<class UQRDialogueWidget> DialogueWidgetOpen = nullptr;

	UPROPERTY()
	TObjectPtr<UQRColonistTalkWidget> ColonistTalkOpen = nullptr;

	// Everything with the mouse, in the order it opened (GetTopOpenModal).
	TArray<TWeakObjectPtr<UUserWidget>> OpenScreens;

	// Piece picker mounted on entering build mode; G-exit dismisses it.
	UPROPERTY()
	TObjectPtr<class UQRBuildPieceSelectorWidget> BuildSelectorOpen = nullptr;
	UPROPERTY() TObjectPtr<class UQRSettlementWidget> SettlementPanel;

	// Look() multiplier, persisted by the settings widget ("MouseSensitivity").
	float MouseSensitivityMult = 1.0f;

public:
	// Enters build mode and shows the piece picker (one at a time) with a
	// cursor. Called by a held BLD_ item and the crafting bench's Build...
	// button — the survival route into building stations.
	UFUNCTION(BlueprintCallable, Category = "QR|Build")
	void OpenBuildMenu();

	// Settings widget pushes slider changes live through this.
	UFUNCTION(BlueprintCallable, Category = "QR|Controls")
	void SetMouseSensitivity(float NewMult);
	bool HasBiomeAmbience() const;
	// The engine deletes what falls out of the world. Not a player.
	virtual void FellOutOfWorld(const UDamageType& DamageType) override;

	// A respirator over the face, with a filter that still works, keeps thin
	// or fouled air out.
	bool WearsRespirator() const;
	// Breath lost per second: the land's thin air or what Exposure feels,
	// whichever is worse.
	void RefreshAir();

private:

	// Steps of every player close enough to hear (QRCharacterMotion.cpp).
	void TickFootsteps(float DeltaTime);
	void PlayStep(EQRFootGait Gait, float Volume);
	EQRFootSurface SurfaceUnderFoot() const;
	float FootstepTimer = 0.0f;

	// The worldgen biome under the pawn once a second: air on the server
	// and the owner's machine, ambience and Codex on the owner's.
	void TickBiome(float DeltaTime);
	void SetAirDrain(float PerSecond);
	float BiomeAirDrain = 0.0f;

	// The belt of dust at the rim of the world and its wall (QRWorldEdge.h).
	void TickEdge();
	float EdgeDepth = 0.0f;      // 0 on good land, 1 at the wall
	uint8 EdgeSaid  = 0;         // QREdge::EWord, the last thing said about it
	// Server. A hole in the land, or its end: back to where they last stood.
	void MindTheGround();
	bool BackOnGround();
	FVector FirmGround = FVector::ZeroVector;

	// ── Biome ambient ─────────────────────────
	// Played as a looping ambient layer. Swapped when the player moves
	// between cells with different biomes (or enters/exits an
	// AQRBiomeZone). Lives on the character so it follows the listener
	// without needing world placement.
	UPROPERTY(VisibleAnywhere, Category = "Audio|Biome")
	TObjectPtr<class UAudioComponent> BiomeAmbient = nullptr;

public:
	// Called by AQRBiomeZone overlap callbacks.
	UFUNCTION(BlueprintCallable, Category = "QR|Biome")
	void OnBiomeZoneEnter(class UQRBiomeProfile* Profile, int32 Priority);

	UFUNCTION(BlueprintCallable, Category = "QR|Biome")
	void OnBiomeZoneExit(class UQRBiomeProfile* Profile, int32 Priority);

private:
	// Last biome name we activated audio for, so we only swap when it
	// actually changes.
	FName ActiveBiomeName;

	// Stack of overlapping zones, highest priority wins.
	UPROPERTY()
	TArray<TWeakObjectPtr<class UQRBiomeProfile>> ActiveBiomeStack;
	TArray<int32> ActiveBiomeStackPriorities;

	float BiomePollAccum = 0.0f;

	// Apply a biome profile (swap ambient audio, set active name).
	void ApplyBiomeProfile(class UQRBiomeProfile* Profile);

	// Last worldgen cell biome the 1 Hz poll saw. Separate from
	// ActiveBiomeName: cells report bare names ("BasaltShelf") while
	// profiles carry tags ("Biome.BasaltShelf"), so comparing the two
	// never matched and the poll reloaded the profile every second.
	FName LastPolledCellBiome;

	// Pick the highest-priority manual zone still active and apply it.
	void ReapplyBestBiomeZone();

	// Shield block + hit feedback for every damage source. Installed as
	// the survival component's PreDamageFilter in BeginPlay.
	float FilterIncomingDamage(float Amount, AActor* DamageCauser);
	TWeakObjectPtr<AActor> LastHurtBy;
	double LastHurtAt = -1.0e9;
	double LastHitToldAt = -1.0e9;
	// What stops a blow wears: one point per QRSurvivalRules::
	// DamagePerWearPoint, shared by the worn pieces. Broken protects nothing.
	void WearProtection(UQRItemInstance* Item, float DamageStopped);

	// World-build hold state (SetHeldForWorldBuild).
	UPROPERTY(ReplicatedUsing = OnRep_HeldForWorldBuild)
	bool bHeldForWorldBuild      = false;
	UFUNCTION()
	void OnRep_HeldForWorldBuild();
	bool bCanBeDamagedBeforeHold = true;
	void ApplyWorldBuildHoldState();
	void EndWorldBuildHold();
	// Keys, settings and screens of whoever plays this pawn here, once.
	bool bLocalPlayerSetUp = false;
	void SetUpForLocalPlayer();
	double LastHitSfxTime = -1000.0;

	// Energy-shield absorb pool (ShieldMaxHP on the weapon). -1 = full on
	// first block. Refills after 4 s without a blocked hit.
	float ShieldHP = -1.0f;
	double LastShieldHitTime = -1000.0;

	// One place that sets walk + crouch speed: sprint x load x
	// injuries/exhaustion. Re-run on a 0.25 s throttle from Tick.
	void RefreshMovementSpeed();
	FTimerHandle SnareTimer;
	// Listens for "New idea" once the game state (and its research) exists;
	// on a co-op guest that is after BeginPlay.
	void ListenForResearch();
	bool bListensForResearch = false;
	float MoveSpeedRefreshAccum = 0.0f;

	// Use a MED_ item: treat the matching injury. Returns false (item
	// kept) when there was nothing for it to treat.
	bool ApplyMedicine(FName ItemId);

	// Resting relative transform of the third-person mesh, captured in
	// BeginPlay so Revive can put it back after a death ragdoll.
	FVector  MeshBaseRelLocation = FVector::ZeroVector;
	FRotator MeshBaseRelRotation = FRotator::ZeroRotator;

	void OnHotbarSlotInput(int32 SlotIndex);
	void OnHotbarNext();
	void OnHotbarPrev();

	// Any menu open (tracked modals, or a cursor from one that isn't):
	// 1-9 and the wheel must never switch items then (QRCharacterTools.cpp).
	bool IsMenuBlockingHotbar() const;

	// Held pose each frame: rest + recoil + gather reach + tool swing +
	// hotbar lower. Replaces the separate recoil / gather writes.
	void UpdateHeldPose(float DeltaTime);
	bool bHeldPoseOffset = false;
	FVector ArmsRestLocation = FVector::ZeroVector;
	bool bArmsRestCaptured = false;

	// Third-person held item: mesh, grip and hold, refreshed with the hand.
	void RefreshThirdPersonHeld(class UStaticMesh* ItemMesh, float Scale);
	FQuat   TPHoldQuat = FQuat::Identity;
	FVector TPGrip = FVector::ZeroVector;
	float   TPScale = 1.0f;
	bool    bTPPoseOffset = false;

	// Tool swing. TryToolSwing is the local input; the server runs the
	// swing and resolves the hit at contact.
	bool WantsToolSwing() const;
	void TryToolSwing();
	void BeginToolSwing();
	void ResolveToolSwing();
	void StartSwingVisual();
	bool SwingPose(float T, FVector& OutLoc, FRotator& OutRot) const;

	UFUNCTION(Server, Reliable)
	void Server_ToolSwing();

	// Owner feedback: HUD line, held-item jolt, hotbar wear refresh.
	UFUNCTION(Client, Reliable)
	void Client_ToolSwingResult(uint8 Kind, const FText& Message);

	// Everyone in range: the impact sound at the contact point.
	UFUNCTION(NetMulticast, Unreliable)
	void Multicast_ToolSwingImpact(FVector_NetQuantize Point, uint8 Surface, bool bChop);

	// Bumped per swing; other machines replay the third-person arc.
	UPROPERTY(ReplicatedUsing = OnRep_SwingSerial)
	uint8 SwingSerial = 0;

	UFUNCTION()
	void OnRep_SwingSerial();

	double SwingVisStart = -100.0;
	double NextSwingTime = 0.0;
	double ServerNextSwingTime = 0.0;
	FTimerHandle SwingTimer;
	TWeakObjectPtr<UQRItemInstance> SwingItem;

	// Yields into the pack (overflow at the feet) + the disturbance ping.
	// Shared by F gathering and tool swings. Returns the count gathered.
	int32 GrantHarvestYields(class AQRHarvestableBase* Node, const TArray<struct FQRHarvestYield>& Got,
		bool bLoud, TArray<FString>& OutReceived, int32& OutDropped);

	UFUNCTION()
	void HandleStowedWithoutRoom(UQRItemInstance* Item);

	// Refresh HeldItemMesh from the inventory's current HandSlot. Subscribed
	// to inventory OnInventoryChanged in BeginPlay.
	UFUNCTION()
	void RefreshHeldItemMesh();

	// F10-1: the hand instance the weapon component was last configured
	// for. The weapon is re-armed only when this changes -- not on every
	// inventory broadcast (a reload's own TryRemoveItem broadcasts).
	TWeakObjectPtr<UQRItemInstance> LastConfiguredHand;

	// Arms Weapon for the current hand item: fire mode, free-or-real ammo
	// from the game state's mode, and the instance's LoadedRounds (F10-3).
	void ConfigureWeaponForHand(UQRItemInstance* HandInst, const UQRItemDefinition* HandDef);

	// F10-3: writes the magazine count back to the hand instance so each
	// gun keeps its own rounds across swaps, drops and saves.
	UFUNCTION()
	void HandleWeaponAmmoChanged(int32 Remaining);

	// Third-person single-node anim: swap idle/walk/run/crouch on velocity
	// edges. Token stops PlayAnimation restarting the current loop.
	void TickThirdPersonAnim();
public:
	// Another body mesh was put on: its clip starts from nothing.
	void RestartBodyClip() { TPLastPlayed.Reset(); }
private:
	UPROPERTY()
	TSoftObjectPtr<UAnimSequence> TPLastPlayed;
	// QRLocomotion::EGait of the last third-person pick, for hysteresis.
	uint8 TPLastGait = 0;

	// Left-handed players: mirror the held mesh's position, rotation, and
	// geometry (via negative Y scale) across the camera's XZ plane so the
	// weapon reads as being held in the left hand. Default is right-handed.
	// Surface in the settings widget; bound to a per-profile save later.
	UPROPERTY(EditAnywhere, Category = "QR|Controls")
	bool bIsLeftHanded = false;

	// Apply bIsLeftHanded to HeldItemMesh -- mirrors position/rotation and
	// flips Y scale. Called from RefreshHeldItemMesh (after the mesh is
	// loaded + scaled) and from SetLeftHanded.
	void ApplyHandednessToHeldMesh();

public:
	// Settings widget calls this on the local pawn when the Left-Handed
	// checkbox flips -- public on purpose.
	UFUNCTION(BlueprintCallable, Category = "QR|Controls")
	void SetLeftHanded(bool bLeft);

private:

	// Walks every Clothing-category item in the inventory, sums the metal-
	// tier protection from each ARM_<METAL>_<SLOT> id, and stamps the total
	// onto Survival->ArmourDamageReduction. Subscribed to OnInventoryChanged.
	UFUNCTION()
	void RefreshArmour();

	void ScanForInteractable();
	TWeakObjectPtr<AActor> CurrentInteractable;

	// Show "[F] <verb> <name>" for a usable focus target, hide otherwise.
	// Called on focus change and after an interaction (state may change:
	// a plant picked clean, a crate looted, a wreck breached).
	void UpdateInteractPrompt(AActor* Target);
	float LastPromptRefreshTime = 0.0f;

	// Cached view component for lean routing; resolved on BeginPlay.
	UPROPERTY()
	TObjectPtr<UQRFPViewComponent> CachedView = nullptr;

	// Track which lean keys are held so releasing one doesn't cancel the
	// other if both were pressed (e.g. Q held, E tapped and released).
	bool bLeanLeftHeld = false;
	bool bLeanRightHeld = false;
	void UpdateLeanInput();

	// ── Weapon recoil runtime state ───────────
	// Resting transform of HeldItemMesh, captured in the constructor.
	// Recoil offsets are added on top and decayed back to zero each Tick.
	FRotator HeldItemBaseRotation = FRotator::ZeroRotator;
	FVector  HeldItemBaseLocation = FVector::ZeroVector;

	// Photoreal hold (2026-12-10). Meshes from the photoreal pass are real
	// size and carry a "Grip" socket at the hand; they are held at scale 1
	// with that socket on HeldHandAnchor. Meshes without the socket keep
	// the legacy bounds-fit placement. Picked per item in
	// RefreshHeldItemMesh, consumed by ApplyHandednessToHeldMesh.
	bool     bHeldUsesGripSocket = false;
	FVector  HeldGripOffset = FVector::ZeroVector;     // socket, mesh space (cm)
	FVector  HeldHandAnchor = FVector(38.0f, 9.0f, -14.0f);
	FRotator HeldHandRotation = FRotator(-2.0f, -3.0f, 0.0f);

	// Held up to the eye (QRAimRules.h): where the grip goes and how the
	// weapon turns while aiming, then the same for the mesh once handedness
	// is applied. bHeldAimSights = its own sights end up on the middle of
	// the screen, so no crosshair is drawn over them.
	bool     bHeldHasAim = false;
	bool     bHeldAimSights = false;
	float    HeldAimZoom = 0.0f;       // 0 = iron sights
	FVector  HeldAimAnchor = FVector::ZeroVector;
	FRotator HeldAimTurn = FRotator::ZeroRotator;
	FVector  HeldAimLocation = FVector::ZeroVector;
	FRotator HeldAimRotation = FRotator::ZeroRotator;
	float    HeldAimBlend = 0.0f;      // what is on screen, 0 hip .. 1 raised
	void PickAimHold(const UQRItemDefinition* Def, const UStaticMesh* HeldModel);
	// A new item in the hand starts at the hip, whatever button is still down.
	void StopAiming();
	void LowerForHands();
	bool bWasRiding = false;
	// A raised blade or club turns part of a close blow from the front.
	float GuardedDamage(float Incoming, const AActor* Attacker);
	FRotator WeaponRecoilRot = FRotator::ZeroRotator;
	FVector  WeaponRecoilLoc = FVector::ZeroVector;

	// View-recoil recovery (camera climb walked back after the burst).
	float AccumulatedViewRecoilPitch = 0.0f;
	float TimeSinceLastShot = 0.0f;

public:
	// Seconds after the last shot before the camera starts recovering.
	UPROPERTY(EditAnywhere, Category = "QR|Weapon|Recoil",
		meta = (ClampMin = "0", ClampMax = "2"))
	float ViewRecoilRecoveryDelay = 0.18f;

	// Recovery rate in pitch-input units per second. ~8 brings a long
	// burst home in under a second without feeling like aim assist.
	UPROPERTY(EditAnywhere, Category = "QR|Weapon|Recoil",
		meta = (ClampMin = "0.5", ClampMax = "50"))
	float ViewRecoilRecoverySpeed = 8.0f;

private:

	// Kick the held weapon mesh on fire — local cosmetic only.
	void ApplyWeaponRecoilKick(float PitchUnits, float YawUnits);
};
