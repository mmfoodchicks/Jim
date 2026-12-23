#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Engine/EngineTypes.h"
#include "Engine/HitResult.h"
#include "QRTypes.h"
#include "QRWeaponComponent.generated.h"

class UQRItemInstance;
class UQRInventoryComponent;
class UNiagaraSystem;
class USoundBase;

UENUM(BlueprintType)
enum class EQRWeaponType : uint8
{
	Melee       UMETA(DisplayName = "Melee"),       // dagger, sword, axe, spear, pickaxe
	Ranged      UMETA(DisplayName = "Ranged"),       // firearms
	Thrown      UMETA(DisplayName = "Thrown"),       // throwing knife, javelin
	Improvised  UMETA(DisplayName = "Improvised"),
	Bow         UMETA(DisplayName = "Bow / Drawn"),  // bow, crossbow, sling
	Shield      UMETA(DisplayName = "Shield"),       // block instead of attack
};

UENUM(BlueprintType)
enum class EQRWeaponState : uint8
{
	Holstered   UMETA(DisplayName = "Holstered"),
	Ready       UMETA(DisplayName = "Ready"),
	Firing      UMETA(DisplayName = "Firing"),
	Reloading   UMETA(DisplayName = "Reloading"),
	Jammed      UMETA(DisplayName = "Jammed"),
	Empty       UMETA(DisplayName = "Empty"),
};

// How the trigger behaves.
UENUM(BlueprintType)
enum class EQRFireMode : uint8
{
	// One shot per trigger pull AND a slow forced cycle delay between
	// shots (bolt-action rifle, pump shotgun). Holding the trigger does
	// nothing until the action cycles.
	SingleShot  UMETA(DisplayName = "Single Shot (bolt/pump)"),
	// One shot per trigger pull, limited only by rate of fire.
	SemiAuto    UMETA(DisplayName = "Semi-Auto"),
	// Fires continuously while the trigger is held, paced by RPM.
	FullAuto    UMETA(DisplayName = "Full-Auto"),
};

// What a reload request did (A2). The owner turns refusals into toasts.
UENUM(BlueprintType)
enum class EQRReloadResult : uint8
{
	Started     UMETA(DisplayName = "Started"),
	Busy        UMETA(DisplayName = "Busy (firing / already reloading / holstered)"),
	Jammed      UMETA(DisplayName = "Jammed (clear the jam first)"),
	Full        UMETA(DisplayName = "Magazine already full"),
	NoAmmo      UMETA(DisplayName = "No rounds carried"),
	OtherKind   UMETA(DisplayName = "None left of the kind in the magazine, but another kind is carried"),
	NoMagazine  UMETA(DisplayName = "Weapon has no magazine"),
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnWeaponFired,   AActor*, Target, float, Damage);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnWeaponJammed);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnWeaponReloaded);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnAmmoChanged, int32, Remaining);
// A line for the weapon's own player ("Fitted the Suppressor.", "No room
// in your pack."). Raised on the owning machine, host or guest.
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnWeaponNotice, const FText&, Message);

class UQRWeaponComponent;
// Server: an arrow or bolt landed. HitActor is what it struck (the ground
// counts; null only for a shot into the sky). The game module hangs the
// effects that need its types on this (QRArrowEffects.cpp).
DECLARE_MULTICAST_DELEGATE_FourParams(FOnQRArrowLanded, UQRWeaponComponent* /*Weapon*/,
	AActor* /*HitActor*/, const FHitResult& /*Hit*/, FName /*AmmoId*/);

// Where an attachment goes. Order matches QRArmoryRules::ESlot.
UENUM(BlueprintType)
enum class EQRAttachSlot : uint8
{
	None        UMETA(DisplayName = "None"),
	Muzzle      UMETA(DisplayName = "Muzzle"),
	Underbarrel UMETA(DisplayName = "Underbarrel"),
	Stock       UMETA(DisplayName = "Stock"),
	Magazine    UMETA(DisplayName = "Magazine"),
	Optic       UMETA(DisplayName = "Optic"),
};

// Result of a trace-fire pass. Tells the firer how to apply the recoil.
USTRUCT(BlueprintType)
struct QRCOMBATTHREAT_API FQRFireResult
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly) bool bFired = false;
	UPROPERTY(BlueprintReadOnly) bool bHitSomething = false;
	UPROPERTY(BlueprintReadOnly) TObjectPtr<AActor> HitActor = nullptr;
	UPROPERTY(BlueprintReadOnly) FVector HitLocation = FVector::ZeroVector;
	UPROPERTY(BlueprintReadOnly) FVector HitNormal = FVector::ZeroVector;
	UPROPERTY(BlueprintReadOnly) float Damage = 0.0f;
	UPROPERTY(BlueprintReadOnly) float DistanceMeters = 0.0f;

	// How much pitch / yaw to apply to the firer's view as kick.
	UPROPERTY(BlueprintReadOnly) float RecoilPitch = 0.0f;
	UPROPERTY(BlueprintReadOnly) float RecoilYaw = 0.0f;

	// Per-pellet trace endpoints (one entry per projectile fired in the
	// shot). For a normal single-bullet weapon this has 1 entry; for the
	// shotgun it has PelletsPerShot. The caller can draw a tracer / FX
	// per entry.
	UPROPERTY(BlueprintReadOnly) TArray<FVector> PelletEnds;
};

// Handles weapon logic: firing, jamming, fouling, noise generation, reloading
UCLASS(ClassGroup=(QuietRift), meta=(BlueprintSpawnableComponent))
class QRCOMBATTHREAT_API UQRWeaponComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UQRWeaponComponent();

	// ── Config ───────────────────────────────
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon")
	FName WeaponItemId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Replicated, Category = "Weapon")
	EQRWeaponType WeaponType = EQRWeaponType::Ranged;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon")
	float BaseDamage = 30.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon")
	float EffectiveRangeMeters = 150.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon")
	int32 MagazineCapacity = 10;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon")
	float ReloadTimeSeconds = 3.0f;

	// ── Fire mode + rate of fire ─────────────
	// Replicated so the owning client's hold-to-fire logic and the HUD
	// agree with the server's authoritative cadence.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Weapon|Fire")
	EQRFireMode FireMode = EQRFireMode::SemiAuto;

	// Cyclic rate. Sets the minimum delay between shots (60 / RPM). Bolt /
	// pump guns use a low RPM so there's a clear cycling delay; full-auto
	// weapons use a high RPM.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Weapon|Fire",
		meta = (ClampMin = "1", ClampMax = "1500"))
	float RoundsPerMinute = 360.0f;

	// TESTING SANDBOX: when true the weapon never depletes its magazine and
	// never needs reloading. On by default so every gun is range-ready;
	// flip off per-weapon (or globally) to restore the ammo economy.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Weapon|Fire")
	bool bUnlimitedAmmo = true;

	// Number of projectiles fired per trigger pull. >1 = shotgun pellets:
	// each pellet runs its own spread-cone trace, so all 8 share the same
	// shot but spray independently. ConfigureForWeaponId sets this to 8
	// for a shotgun, 1 for everything else.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Weapon|Fire",
		meta = (ClampMin = "1", ClampMax = "20"))
	int32 PelletsPerShot = 1;

	// Per-pellet spread cone half-angle in degrees, ADDED to the weapon's
	// normal spread. Shotguns use ~6°; non-shotguns leave this at 0.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Weapon|Fire",
		meta = (ClampMin = "0", ClampMax = "20"))
	float PelletConeDegrees = 0.0f;

	// Sniper-class weapon. When true, ADS shots have ZERO spread (tack-driver
	// at any range). Non-ADS shots still suffer the normal hip-fire / movement /
	// fouling multipliers, so you have to actually aim.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Weapon|Fire")
	bool bIsPrecisionWeapon = false;

	// Melee swing forgiveness. When WeaponType == Melee and this is > 1, the
	// attack sweeps a sphere of this radius (cm) instead of a thin line, so a
	// swing connects without pixel-perfect aim. 0 = thin line (ranged).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Weapon|Fire",
		meta = (ClampMin = "0", ClampMax = "80"))
	float MeleeSweepRadius = 0.0f;

	// ── Shield ────────────────────────────────
	// True for shields. A shield doesn't attack; while raised (RMB/ADS) it
	// reduces incoming frontal damage by ShieldDamageReduction. Energy
	// shields add a regenerating absorb pool (ShieldMaxHP); a flat shield
	// (wood/riot) leaves that at 0 and just mitigates by the fraction.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Weapon|Shield")
	bool bIsShield = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Weapon|Shield",
		meta = (ClampMin = "0", ClampMax = "1"))
	float ShieldDamageReduction = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Weapon|Shield",
		meta = (ClampMin = "0"))
	float ShieldMaxHP = 0.0f;

	// ── Ammo / arrow type ────────────────────
	// Selected arrow / round id for the next shot. Bows read this to pick
	// the right injury type (POISON / TRANQ / CRYO / EMP / SMOKE / TRACKER
	// / FIRE / EXPLOSIVE / BLEED) and a damage multiplier. Empty = standard
	// arrow. Set by the character from the hotbar's secondary ammo slot, or
	// directly via the BP for testing.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Weapon|Ammo")
	FName EquippedAmmoItemId;

	// The inventory item a survival reload takes (A2), set by
	// ConfigureForWeaponId. NAME_None on a weapon that uses ammo means free
	// ammo (sling, unrecognised guns -- F10-5), never "can't reload".
	UPROPERTY(BlueprintReadOnly, Replicated, Category = "Weapon|Ammo")
	FName AmmoItemId;

	// Firearms foul as they are fired: each shot wears the bound gun's
	// condition (QRCombatRules), and a fouled gun jams and scatters more.
	// The Gun Cleaning Kit (CON_GUN_CLEANING_KIT) restores it. Never in
	// creative / free-ammo play.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon")
	bool bSimulateFouling = true;

	// Dust or ash in the air gets into the action: times the wear per shot.
	// The character sets it once a second from the weather (server).
	float AirFoulingMult = 1.0f;

	// Noise radius in meters when fired (affects wildlife flee and enemy detection)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon")
	float FireNoiseRadiusMeters = 200.0f;

	// (Jam chance and wear per shot are QRCombatRules::JamChance /
	// ShotConditionLoss; the old BaseJamChance and WearPerShot were a flat
	// 2% on every weapon and a number nothing read. Rough rounds and a
	// suppressor foul more, as the design asks: both are in the loss.)

	// v1.17: seconds required to clear a jam (ClearJam action duration)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon",
		meta = (ClampMin = "0"))
	float MalfunctionClearSeconds = 4.0f;

	// ── Spread + recoil (trace-fire tuning) ─
	// Base cone half-angle in degrees applied to every shot. Aim-down-
	// sights cuts spread; hip-fire / moving / fouling multiply it.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon|Aiming",
		meta = (ClampMin = "0", ClampMax = "30"))
	float BaseSpreadDegrees = 1.0f;

	// Spread multiplier when NOT aiming down sights (hip fire).
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon|Aiming",
		meta = (ClampMin = "1", ClampMax = "10"))
	float HipFireSpreadMult = 3.0f;

	// Additional spread multiplier while the firer is moving.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon|Aiming",
		meta = (ClampMin = "1", ClampMax = "5"))
	float MovingSpreadMult = 1.8f;

	// Additional spread multiplier at full fouling (FoulingFactor == 1.0).
	// Linearly interpolated between 1.0 and this value by FoulingFactor.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon|Aiming",
		meta = (ClampMin = "1", ClampMax = "5"))
	float FoulingSpreadMult = 2.0f;

	// Trace range in meters before the shot is considered a miss into
	// the void. 500m covers all in-game engagement distances; raise for
	// the long-range sniper, lower for shotgun.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon|Aiming",
		meta = (ClampMin = "10", ClampMax = "2000"))
	float MaxRangeMeters = 500.0f;

	// Recoil applied to the firer's controller (degrees).
	// Pitch is always up. Yaw is randomly +/-.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon|Aiming",
		meta = (ClampMin = "0", ClampMax = "15"))
	float RecoilPitch = 1.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon|Aiming",
		meta = (ClampMin = "0", ClampMax = "15"))
	float RecoilYawRandomRange = 0.5f;

	// ── FX ───────────────────────────────────
	// Spawned at the muzzle on each successful fire. Defaults to the
	// NiagaraExamples MuzzleFlash if the Fab pack is present; designer
	// can override per-weapon.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon|FX")
	TObjectPtr<UNiagaraSystem> MuzzleFlashFX;

	// Spawned at the trace's impact point on a hit, oriented to the hit
	// normal. NS_Impact_Metal by default — surface-specific impacts
	// (concrete / wood / glass) can be wired by inspecting the hit
	// physical material later.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon|FX")
	TObjectPtr<UNiagaraSystem> ImpactFX;

	// Optional tracer ribbon spawned from muzzle toward the hit point.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon|FX")
	TObjectPtr<UNiagaraSystem> TracerFX;

	// Socket name on the held weapon mesh used as the muzzle origin.
	// If empty, the trace's start point is used as a fallback.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon|FX")
	FName MuzzleSocketName;

	// Fire SFX played at the muzzle. Defaults to the Free_Sounds_Pack
	// Gunshot_1-1; designer can override per-weapon.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon|FX")
	TObjectPtr<USoundBase> FireSound;

	// Volume multiplier on FireSound (1.0 = pack default).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon|FX",
		meta = (ClampMin = "0", ClampMax = "4"))
	float FireSoundVolume = 1.0f;

	// ── Runtime State ─────────────────────────
	// The three below tell the owner's HUD when they arrive on a client:
	// plain replication changed the numbers and nothing redrew them.
	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_AmmoState, Category = "Weapon")
	EQRWeaponState WeaponState = EQRWeaponState::Holstered;

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_AmmoState, Category = "Weapon")
	int32 CurrentAmmo = 0;

	// Fouling accumulator [0..1] — drives jam chance and accuracy penalty
	UPROPERTY(BlueprintReadOnly, Replicated, Category = "Weapon")
	float FoulingFactor = 0.0f;

	// v1.17: explicit jam flag, separate from WeaponState so Blueprints can query it directly
	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_AmmoState, Category = "Weapon")
	bool bIsJammed = false;

	// Set to true by the attachment system when a suppressor is fitted
	UPROPERTY(BlueprintReadWrite, Replicated, Category = "Weapon")
	bool bHasSuppressor = false;

	// ── Events ───────────────────────────────
	UPROPERTY(BlueprintAssignable, Category = "Weapon|Events")
	FOnWeaponFired OnWeaponFired;

	UPROPERTY(BlueprintAssignable, Category = "Weapon|Events")
	FOnWeaponJammed OnWeaponJammed;

	UPROPERTY(BlueprintAssignable, Category = "Weapon|Events")
	FOnWeaponReloaded OnWeaponReloaded;

	UPROPERTY(BlueprintAssignable, Category = "Weapon|Events")
	FOnAmmoChanged OnAmmoChanged;

	UPROPERTY(BlueprintAssignable, Category = "Weapon|Events")
	FOnWeaponNotice OnWeaponNotice;

	static FOnQRArrowLanded OnArrowLanded;

	// Server: the sight and sound of what an arrow does, on every machine.
	// 1 blast, 2 the tracker's glow on Target for Seconds, 3 the flash of an
	// EMP arrow, 4 frost on Target for Seconds.
	void ShowArrow(const FVector& Point, uint8 Kind, AActor* Target = nullptr, float Seconds = 0.0f);

	// ── Attachments (QRWeaponFitting.cpp, rules in QRArmoryRules.h) ──
	// Fitted parts live on the gun's own item (UQRItemInstance::FittedParts,
	// replicated and saved): one per slot, only on a slot the gun has. The
	// gun need not be in hand; both items must be carried by this owner.
	// The Request calls work from the owning client (a guest) as well as on
	// the server; the answer comes back on OnWeaponNotice.

	// Why not, in words, when false. Safe on the owning client.
	UFUNCTION(BlueprintCallable, Category = "Weapon|Attachments")
	bool CanFit(const UQRItemInstance* Gun, const UQRItemInstance* Part, FText& OutReason) const;

	// Spends one Part from the pack and fits it to Gun.
	UFUNCTION(BlueprintCallable, Category = "Weapon|Attachments")
	void RequestFit(UQRItemInstance* Gun, UQRItemInstance* Part);

	// Takes the part in Slot off Gun and puts it in the pack (needs room).
	UFUNCTION(BlueprintCallable, Category = "Weapon|Attachments")
	void RequestUnfit(UQRItemInstance* Gun, EQRAttachSlot Slot);

	// For menus: a part's slot (None = not an attachment), what a gun has
	// in a slot (NAME_None = empty), and which slots a gun has at all.
	UFUNCTION(BlueprintPure, Category = "Weapon|Attachments")
	static EQRAttachSlot SlotOfPart(FName PartId);
	UFUNCTION(BlueprintPure, Category = "Weapon|Attachments")
	static FName GetFittedPart(const UQRItemInstance* Gun, EQRAttachSlot Slot);
	UFUNCTION(BlueprintPure, Category = "Weapon|Attachments")
	static bool GunHasSlot(FName WeaponId, EQRAttachSlot Slot);

	// Gunshot radius with the fitted muzzle device (0 for a bow or blade).
	UFUNCTION(BlueprintPure, Category = "Weapon|Attachments")
	float GetNoiseRadiusMeters() const;

	// Seconds from the hip to the eye, with the optic that is fitted.
	UFUNCTION(BlueprintPure, Category = "Weapon")
	float GetAimTimeSeconds() const { return AimSeconds; }

	// Magnification of the optic on this gun; 1 = none.
	UFUNCTION(BlueprintPure, Category = "Weapon")
	float GetOpticZoom() const { return PartZoom; }

	// A red dot: an optic with no magnification.
	UFUNCTION(BlueprintPure, Category = "Weapon")
	bool HasDotSight() const { return bPartOptic && PartZoom < 4.0f; }

	// What the first-person view should do on aim for the gun in hand:
	// whether to show the scope, and UQRFPViewComponent's zoom multiplier
	// (1 = its 4x baseline, 2 = 8x, 4 = 16x). Counts a built-in scope
	// (DMR, snipers) and the fitted optic.
	UFUNCTION(BlueprintPure, Category = "Weapon|Attachments")
	void GetScopeView(bool& bOutScope, float& OutZoomMultiplier) const;

	// ── Kinds of arrows, bolts and rounds ────
	// A kind is one word: the item id, with how the rounds are loaded behind
	// it when they are not plain good ones ("AMO_RIFLE+LOAD_ROUGH",
	// QRCartridgeRules.h). A magazine holds one kind.

	// Sets the weapon in hand to shoot a kind of its family that the owner
	// carries. What is in it goes back to the pack (refused without room)
	// and the new kind is loaded. The choice stays with that weapon. Works
	// from a guest.
	UFUNCTION(BlueprintCallable, Category = "Weapon|Ammo")
	void RequestLoadAmmo(FName AmmoKind);

	// The kinds in the owner's pack that this weapon shoots, the plain one
	// first. Empty for a weapon that takes no rounds.
	UFUNCTION(BlueprintCallable, Category = "Weapon|Ammo")
	void GetCarriedAmmoTypes(TArray<FName>& OutAmmoKinds) const;

	// The kind this weapon is set to: what a reload takes.
	UFUNCTION(BlueprintPure, Category = "Weapon|Ammo")
	FName GetLoadedKind() const;

	// "Rough Rifle Rounds" for a kind; and the kind of a stack.
	static FText KindName(FName AmmoKind);
	static FName KindOf(const UQRItemInstance* Rounds);

	// For the ammunition readout: the arrow's name, "Rough", "Match" or the
	// special round's name. Empty for a gun with plain good rounds.
	FText GetKindNote() const;

	// ── Jam clearing ─────────────────────────
	// Starts clearing a jam: it is gone MalfunctionClearSeconds later.
	// Returns the seconds left (0 = nothing to clear). ClearJam stays the
	// instant version.
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Weapon")
	float BeginClearJam();
	UFUNCTION(BlueprintPure, Category = "Weapon")
	bool IsClearingJam() const { return bClearingJam; }

	// ── Interface ────────────────────────────
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Weapon")
	bool TryFire(AActor* Target, UQRItemInstance* AmmoInstance);

	// Trace-fire from a ray. Used by the player's FP camera path —
	// caller passes the camera's location + forward, and we run a
	// line trace through the world with spread offset applied, then
	// (on hit) call the standard TryFire path with the hit actor.
	// Returns a result struct with hit info and recoil deltas the
	// caller should apply to its controller.
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Weapon")
	FQRFireResult TryFireFromTrace(FVector TraceStart, FVector TraceForward,
		bool bIsAimed, bool bIsMoving, UQRItemInstance* AmmoInstance);

	// Compute the current spread cone half-angle in degrees, taking ADS,
	// movement, and fouling into account.
	UFUNCTION(BlueprintPure, Category = "Weapon")
	float GetEffectiveSpreadDegrees(bool bIsAimed, bool bIsMoving) const;

	// Starts the reload timer. Refuses (and says why) when jammed, busy,
	// already full, or -- with real ammo -- when no rounds are carried.
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Weapon")
	EQRReloadResult BeginReload();

	// Ends a reload: takes min(missing, carried) rounds of
	// GetReloadAmmoId() from the owner's inventory (free with unlimited
	// ammo or no ammo id) and loads them. The reload timer and
	// UQRReloadFinishNotify both call this (F10-4). No-op unless Reloading.
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Weapon")
	void CompleteReload();

	// Stops an in-flight reload without loading anything (weapon swapped).
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Weapon")
	void CancelReload();

	// Sets the magazine count and leaves Reloading. Low level: it does not
	// touch the inventory -- gameplay goes through CompleteReload.
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Weapon")
	void FinishReload(int32 NewAmmoCount);

	// The item a reload takes: the selected arrow, bolt or special round
	// (EquippedAmmoItemId), else AmmoItemId.
	UFUNCTION(BlueprintPure, Category = "Weapon|Ammo")
	FName GetReloadAmmoId() const;

	// True when this weapon spends nothing (creative, melee, shields, or a
	// gun with no ammo id).
	UFUNCTION(BlueprintPure, Category = "Weapon|Ammo")
	bool IsAmmoFree() const { return bUnlimitedAmmo || !UsesAmmo() || AmmoItemId.IsNone(); }

	// Rounds of GetLoadedKind() the owner carries (0 without an inventory).
	// With an empty magazine and none left of that kind: those of the kind a
	// reload would change to.
	UFUNCTION(BlueprintPure, Category = "Weapon|Ammo")
	int32 GetReserveAmmo() const;

	// Spare magazines for this gun that hold anything, and the rounds in them
	// (QRMagazineRules.h). A reload puts in the best one.
	int32 CountSpareMagazines(int32& OutRounds) const;

	// Fills a spare magazine from the loose rounds carried, five at a time, or
	// takes everything out of it. From the item menu, by guests too.
	void RequestFill(UQRItemInstance* Magazine, bool bTakeOut);
	// Whether a row for it makes sense now.
	bool CanFill(const UQRItemInstance* Magazine) const;

	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Weapon")
	void ClearJam();

	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Weapon")
	void Clean(); // Remove fouling

	UFUNCTION(BlueprintPure, Category = "Weapon")
	bool CanFire() const;

	// Melee weapons and shields have no magazine: they never run dry,
	// never foul, and never play gunfire FX.
	UFUNCTION(BlueprintPure, Category = "Weapon")
	bool UsesAmmo() const { return WeaponType != EQRWeaponType::Melee && WeaponType != EQRWeaponType::Shield; }

	// Minimum seconds between shots implied by RoundsPerMinute.
	UFUNCTION(BlueprintPure, Category = "Weapon|Fire")
	float GetFireIntervalSeconds() const { return 60.0f / FMath::Max(RoundsPerMinute, 1.0f); }

	UFUNCTION(BlueprintPure, Category = "Weapon|Fire")
	bool IsFullAuto() const { return FireMode == EQRFireMode::FullAuto; }

	// True once enough time has passed since the last shot for the next one
	// to be allowed under the current rate of fire.
	UFUNCTION(BlueprintPure, Category = "Weapon|Fire")
	bool IsFireCadenceReady() const;

	// Sets FireMode + RoundsPerMinute (and leaves unlimited ammo as-is)
	// from a weapon item id. Name-based so it works without the armory
	// DataTable being wired into C++ yet. Safe to call on both server and
	// the owning client.
	UFUNCTION(BlueprintCallable, Category = "Weapon|Fire")
	void ConfigureForWeaponId(FName WeaponId);

	UFUNCTION(BlueprintPure, Category = "Weapon")
	float ComputeEffectiveDamage(float DistanceMeters) const;

	UFUNCTION(BlueprintPure, Category = "Weapon")
	float GetJamChance() const;

	// A gun, as opposed to a bow, sling, blade or shield: it jams, fouls,
	// flashes and is heard.
	UFUNCTION(BlueprintPure, Category = "Weapon")
	bool IsFirearm() const { return WeaponType == EQRWeaponType::Ranged || WeaponType == EQRWeaponType::Improvised; }

	// Whether ConfigureForWeaponId would arm this id as a gun. For code
	// that looks at a weapon that is not the one in hand.
	static bool IsFirearmId(FName WeaponId);

	// The item this component is firing for. Fouling is read from its
	// condition and each shot wears it. Server side; null unbinds.
	void BindItemInstance(UQRItemInstance* Item);

	// v1.17: True when jammed or state is Empty/Reloading
	UFUNCTION(BlueprintPure, Category = "Weapon")
	bool IsReadyToFire() const { return !bIsJammed && WeaponState == EQRWeaponState::Ready && (CurrentAmmo > 0 || !UsesAmmo()); }

	// Plays the muzzle / impact / tracer FX on every client. Called from
	// TryFireFromTrace on the authority. Unreliable — losing one cosmetic
	// burst is fine.
	UFUNCTION(NetMulticast, Unreliable)
	void Multicast_PlayFireFX(FVector MuzzleLoc, FVector HitLoc, FVector HitNormal, bool bHit);

	// The clack of a magazine going in, for everyone near.
	UFUNCTION(NetMulticast, Unreliable)
	void Multicast_PlayReloadFX();

	// Kinds: see ShowArrow.
	UFUNCTION(NetMulticast, Unreliable)
	void Multicast_ArrowFX(FVector_NetQuantize Point, uint8 Kind, AActor* Target, float Seconds);

	// Number: UQRInventoryComponent::Ask.
	UFUNCTION(Server, Reliable)
	void Server_Fit(int32 Number, UQRItemInstance* Gun, UQRItemInstance* Part);
	UFUNCTION(Server, Reliable)
	void Server_Unfit(int32 Number, UQRItemInstance* Gun, EQRAttachSlot Slot);
	UFUNCTION(Server, Reliable)
	void Server_LoadAmmo(int32 Number, FName AmmoId);
	UQRInventoryComponent* Pack() const;
	// Rounds that lie only in the worn pack are got out before the reload
	// starts, when there is a reason to hurry (QRReachRules.h).
	bool ReachForRounds();
	bool bRoundsOut = false;

	// ── Spare magazines (QRWeaponMagazines.cpp) ──
	UFUNCTION(Server, Reliable)
	void Server_Fill(int32 Number, UQRItemInstance* Magazine, bool bTakeOut);
	void DoFill(UQRItemInstance* Magazine, bool bTakeOut);
	void FillSome();
	// The spare a reload would put in now. None: loose rounds.
	UQRItemInstance* FindSpare() const;
	void SwapIn(UQRItemInstance* Magazine);
	float SecondsToReload();
	// Loose rounds of that kind the magazine takes; the first there are if it is empty.
	FName KindToFill(const UQRItemInstance* Magazine) const;
	TWeakObjectPtr<UQRItemInstance> SwapFor;    // while Reloading with a spare
	bool bSwapping = false;
	bool bLooseOnly = false;                    // the player chose a kind of loose round
	bool bToldOfSpares = false;
	TWeakObjectPtr<UQRItemInstance> Filling;
	float FillBegan = 0.0f;
	FTimerHandle FillTimerHandle;
	UFUNCTION(Client, Reliable)
	void Client_Notice(const FText& Message);

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	// Clears the reload timer — destroying the owner mid-reload otherwise
	// leaves the timer firing into a dead component.
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	// Drives FinishReload after ReloadTimeSeconds so a reload completes
	// even when no reload-animation notify is wired up.
	FTimerHandle ReloadTimerHandle;
	void HandleReloadTimerElapsed();

	// Apply per-pellet damage without re-running fouling / jam / cadence
	// checks (those happened once on the first pellet of the shot).
	void ApplyPelletDamage(AActor* HitActor, const FHitResult& Hit);

	// Resolves the equipped ammo id into (injury type, damage multiplier).
	// Plain bullets / un-set ammo return (Bleeding, 1.0).
	void ResolveAmmoEffect(EQRInjuryType& OutInjury, float& OutDmgMult) const;

	UFUNCTION() void OnRep_AmmoState();

	// The ATT_ ids on the gun in hand. Replicated so the owning client
	// applies the same recoil, magazine and zoom as the server.
	UPROPERTY(ReplicatedUsing = OnRep_ActiveParts)
	TArray<FName> ActiveParts;
	UFUNCTION() void OnRep_ActiveParts();

	// The replicated jam-clearing flag (the HUD may show it).
	UPROPERTY(ReplicatedUsing = OnRep_AmmoState)
	bool bClearingJam = false;

	// Recomputes everything the fitted parts change, from the bare gun's
	// numbers ConfigureForWeaponId left in the Bare* fields.
	void ApplyFittedParts();
	void DoFit(UQRItemInstance* Gun, UQRItemInstance* Part);
	void DoUnfit(UQRItemInstance* Gun, EQRAttachSlot Slot);
	void DoLoadAmmo(FName AmmoKind, bool bSayIt);
	// Writes the kind to this component and to the gun itself.
	void SetKind(FName AmmoKind);
	// The kind a gun changes to on its own when its magazine is empty and
	// none of its kind is left. None for a bow: special arrows are chosen.
	FName NextKind() const;
	int32 CountKind(FName AmmoKind) const;
	bool CarriesItem(const UQRItemInstance* Item) const;
	// Tells this weapon's player, wherever they are.
	void Notice(const FText& Message);
	void HandleJamCleared();
	void ApplyArrowHit(AActor* HitActor, const FHitResult& Hit);

	// How the rounds in the gun in hand are loaded: LOAD_ROUGH, LOAD_MATCH, or
	// none for good ones. Read from ActiveParts, so a guest has it too.
	FName LoadedAs;

	float BareRecoilPitch = 1.5f;
	float BareRecoilYaw   = -1.0f;   // captured from the class default on first use
	int32 BareMagazine    = 10;
	float BareReload      = 3.0f;
	float PartSpreadMult    = 1.0f;
	float PartAimSpreadMult = 1.0f;
	float PartNoiseMult     = 1.0f;
	float PartZoom          = 1.0f;
	bool  bPartOptic        = false;
	float AimSeconds        = 0.24f;
	FTimerHandle JamTimerHandle;

	// Sets FoulingFactor from the bound item's condition.
	void RefreshFouling();

	TWeakObjectPtr<UQRItemInstance> BoundItem;

	// World time of the last successful shot, for rate-of-fire pacing.
	// Authoritative (set inside TryFire on the server).
	float LastFireTimeSeconds = -1000.0f;
public:
	// World seconds of the last shot; long ago when there was none.
	float GetLastShotAt() const { return LastFireTimeSeconds; }
};
