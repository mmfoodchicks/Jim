#include "QRWeaponComponent.h"
#include "QRCombatRules.h"
#include "QRCartridgeRules.h"
#include "QRArmoryRules.h"
#include "QRArmoryIds.h"
#include "QRItemInstance.h"
#include "QRItemDefinition.h"
#include "QRInventoryComponent.h"
#include "QRSurvivalComponent.h"
#include "GameplayTagContainer.h"
#include "Net/UnrealNetwork.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "Engine/HitResult.h"
#include "CollisionQueryParams.h"
#include "GameFramework/Actor.h"
#include "NiagaraSystem.h"
#include "NiagaraFunctionLibrary.h"
#include "Sound/SoundBase.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
	// Minimal built-in fire FX so gunfire READS even with no Niagara
	// packs installed — the Fab library ships zero Niagara systems, so
	// MuzzleFlashFX/ImpactFX/TracerFX are null in practice and the only
	// visual used to be the (now off-by-default) debug pellet lines.
	AActor* SpawnTransientMeshFX(UWorld* W, const TCHAR* MeshPath,
		const FVector& Loc, const FRotator& Rot, const FVector& Scale,
		const FLinearColor& Color, float LifeSeconds)
	{
		UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, MeshPath);
		if (!Mesh || !W) return nullptr;
		FActorSpawnParameters SP;
		SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		AActor* A = W->SpawnActor<AActor>(AActor::StaticClass(), Loc, Rot, SP);
		if (!A) return nullptr;
		UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(A);
		C->RegisterComponent();
		C->SetStaticMesh(Mesh);
		C->SetMobility(EComponentMobility::Movable);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetCastShadow(false);
		A->SetRootComponent(C);
		A->SetActorLocation(Loc);
		A->SetActorRotation(Rot);
		A->SetActorScale3D(Scale);
		if (UMaterialInterface* Basic = LoadObject<UMaterialInterface>(nullptr,
			TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial")))
		{
			UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(Basic, A);
			MID->SetVectorParameterValue(TEXT("Color"), Color);
			C->SetMaterial(0, MID);
		}
		A->SetLifeSpan(LifeSeconds);
		return A;
	}
}
#include "Kismet/GameplayStatics.h"
#include "Engine/DamageEvents.h"

UQRWeaponComponent::UQRWeaponComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);

	// FX assets (MuzzleFlashFX / ImpactFX / TracerFX / FireSound) intentionally
	// default to nullptr -- the firing code null-checks every use. Wire them
	// per-weapon in BP defaults, or set them at runtime via LoadObject.
	//
	// Previous behaviour used ConstructorHelpers::FObjectFinder against
	// /Game/Fabs/NiagaraExamples/... Those Niagara systems have internal
	// references to /Game/NiagaraExamples/... (without /Fabs/) which don't
	// exist in this checkout, and FObjectFinder logs LoadErrors warnings
	// for every missing dependent package at CDO load time. Skipping the
	// auto-wire silences that wall of noise without losing any function:
	// when the assets exist the BP can wire them, and when they don't the
	// firing code already degrades gracefully.
}

void UQRWeaponComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UQRWeaponComponent, WeaponState);
	DOREPLIFETIME(UQRWeaponComponent, CurrentAmmo);
	DOREPLIFETIME(UQRWeaponComponent, FoulingFactor);
	DOREPLIFETIME(UQRWeaponComponent, bIsJammed);
	DOREPLIFETIME(UQRWeaponComponent, bHasSuppressor);
	DOREPLIFETIME(UQRWeaponComponent, FireMode);
	DOREPLIFETIME(UQRWeaponComponent, RoundsPerMinute);
	DOREPLIFETIME(UQRWeaponComponent, PelletsPerShot);
	DOREPLIFETIME(UQRWeaponComponent, PelletConeDegrees);
	DOREPLIFETIME(UQRWeaponComponent, bIsPrecisionWeapon);
	DOREPLIFETIME(UQRWeaponComponent, MeleeSweepRadius);
	DOREPLIFETIME(UQRWeaponComponent, WeaponType);
	DOREPLIFETIME(UQRWeaponComponent, bIsShield);
	DOREPLIFETIME(UQRWeaponComponent, ShieldDamageReduction);
	DOREPLIFETIME(UQRWeaponComponent, ShieldMaxHP);
	DOREPLIFETIME(UQRWeaponComponent, EquippedAmmoItemId);
	DOREPLIFETIME(UQRWeaponComponent, bUnlimitedAmmo);
	DOREPLIFETIME(UQRWeaponComponent, AmmoItemId);
	DOREPLIFETIME(UQRWeaponComponent, ActiveParts);
	DOREPLIFETIME(UQRWeaponComponent, bClearingJam);
}

bool UQRWeaponComponent::CanFire() const
{
	if (bIsJammed) return false;
	if (WeaponState == EQRWeaponState::Holstered || WeaponState == EQRWeaponState::Reloading)
		return false;
	// Unlimited-ammo (testing) ignores the magazine entirely. Melee and
	// shields have no magazine at all -- a swing / bash never runs dry.
	if (UsesAmmo() && !bUnlimitedAmmo && CurrentAmmo <= 0) return false;
	return true;
}

bool UQRWeaponComponent::IsFireCadenceReady() const
{
	const UWorld* W = GetWorld();
	if (!W) return true;
	return (W->GetTimeSeconds() - LastFireTimeSeconds) >= GetFireIntervalSeconds();
}

void UQRWeaponComponent::ConfigureForWeaponId(FName WeaponId)
{
	WeaponItemId = WeaponId;
	const FString S = WeaponId.ToString().ToUpper();

	// Reset per-weapon fields by default; the branch below sets them.
	PelletsPerShot = 1;
	PelletConeDegrees = 0.0f;
	bIsPrecisionWeapon = false;
	MeleeSweepRadius = 0.0f;
	bIsShield = false;
	ShieldDamageReduction = 0.0f;
	ShieldMaxHP = 0.0f;
	WeaponType = EQRWeaponType::Ranged;
	MagazineCapacity = 10;
	ReloadTimeSeconds = 3.0f;
	AmmoItemId = NAME_None;   // free unless a branch below names a round

	// Magazine + reload, per DT_ArmoryWeapons.csv (Mag / ReloadS columns).
	auto Mag = [this](int32 Capacity, float ReloadS)
	{
		MagazineCapacity = Capacity;
		ReloadTimeSeconds = ReloadS;
	};

	// One place to set every per-weapon stat. EffRange = the distance out
	// to which damage is full; past it ComputeEffectiveDamage falls off.
	// Snipers/DMR get huge EffRange so there's no falloff at normal combat
	// distances (only "mega far"). Recoil is the per-shot view kick.
	auto Apply = [this](EQRFireMode Mode, float Rpm, float Dmg,
	                    float EffRangeM, float MaxRangeM, float Recoil)
	{
		FireMode = Mode;
		RoundsPerMinute = Rpm;
		BaseDamage = Dmg;
		EffectiveRangeMeters = EffRangeM;
		MaxRangeMeters = MaxRangeM;
		RecoilPitch = Recoil;
	};

	// Melee helper: short-range sphere-sweep "swing", no falloff, no recoil.
	// RangeM is the reach; SwingRPM is the swing cadence; Sweep is the hit
	// forgiveness radius (cm).
	auto Melee = [this, &Apply, &Mag](float Dmg, float RangeM, float SwingRPM, float Sweep)
	{
		Apply(EQRFireMode::SemiAuto, SwingRPM, Dmg, 9999.f, RangeM, 0.0f);
		Mag(1, 0.0f);   // no magazine; CanFire() skips the ammo check
		WeaponType = EQRWeaponType::Melee;
		MeleeSweepRadius = Sweep;
	};

	// Exotic-metal damage multiplier, parsed from the id suffix. The
	// planet's metals (see EXOTIC_METALS_ARSENAL.md) ladder up a blade's
	// damage; the same metals feed armour + shields in the recipe data.
	auto MetalMult = [&S]() -> float
	{
		if (S.Contains(TEXT("REMNANT")) || S.Contains(TEXT("EXOTIC"))) return 2.0f;
		if (S.Contains(TEXT("SPARKSTONE")))                            return 1.55f;
		if (S.Contains(TEXT("FROSTSPARK")))                            return 1.40f;
		if (S.Contains(TEXT("SUNWIRE")))                               return 1.25f;
		if (S.Contains(TEXT("BLACKGLASS")))                            return 1.25f;
		if (S.Contains(TEXT("MAGNET")))                                return 1.15f;
		return 1.0f; // ferric / scrap / bone / unspecified
	};

	//        mode                    RPM    dmg  eff   max   recoil
	// ── Firearms ─────────────────────────────
	if      (S.Contains(TEXT("SMG")))
	{
		Apply(EQRFireMode::FullAuto,  750.f, 28.f, 120.f, 300.f, 0.8f);
		Mag(30, 2.1f);
		AmmoItemId = TEXT("AMO_SMG");
	}
	else if (S.Contains(TEXT("CARBINE")))
	{
		Apply(EQRFireMode::FullAuto,  650.f, 44.f, 200.f, 400.f, 1.4f);
		Mag(30, 2.4f);
		AmmoItemId = TEXT("AMO_RIFLE");
	}
	else if (S.Contains(TEXT("LONGRANGE")))
	{
		Apply(EQRFireMode::SingleShot, 35.f, 150.f, 1200.f, 2000.f, 6.5f);
		Mag(5, 3.4f);
		bIsPrecisionWeapon = true;
		AmmoItemId = TEXT("AMO_SNIPER");
	}
	else if (S.Contains(TEXT("BOLT")) && S.Contains(TEXT("SNIPER")))
	{
		Apply(EQRFireMode::SingleShot, 40.f, 120.f, 900.f, 1500.f, 5.5f);
		Mag(5, 3.2f);
		bIsPrecisionWeapon = true;
		AmmoItemId = TEXT("AMO_SNIPER");
	}
	else if (S.Contains(TEXT("PUMP")) || S.Contains(TEXT("SHOTGUN")))
	{
		// 16 dmg x 8 pellets, per DT_ArmoryWeapons (it was 12: a point-blank
		// blast did less than one sniper round). The CSV's 0.8 s ReloadS is
		// per shell, so a full 6-shell tube reload is ~4.8 s (one timer here).
		Apply(EQRFireMode::SingleShot, 90.f, 16.f, 15.f, 60.f, 4.0f);
		Mag(6, 4.8f);
		PelletsPerShot = 8;
		PelletConeDegrees = 6.0f;
		AmmoItemId = TEXT("AMO_SHOTGUN");
	}
	else if (S.Contains(TEXT("DMR")))
	{
		Apply(EQRFireMode::SemiAuto,  240.f, 72.f, 600.f, 1200.f, 3.0f);
		Mag(20, 2.8f);
		bIsPrecisionWeapon = true;
		AmmoItemId = TEXT("AMO_DMR");
	}
	else if (S.Contains(TEXT("SNIPER")))
	{
		Apply(EQRFireMode::SingleShot, 40.f, 120.f, 900.f, 1500.f, 5.5f);
		Mag(5, 3.2f);
		bIsPrecisionWeapon = true;
		AmmoItemId = TEXT("AMO_SNIPER");
	}
	else if (S.Contains(TEXT("PISTOL")))
	{
		Apply(EQRFireMode::SemiAuto,  360.f, 38.f, 80.f, 200.f, 1.0f);
		Mag(15, 1.7f);
		AmmoItemId = TEXT("AMO_PISTOL");
	}

	// ── Bows / drawn ─────────────────────────
	// Single-shot, slow cadence (the "draw"), precise on ADS, hitscan MVP
	// (arrow-arc projectiles are a follow-up). Crossbow hits harder + slower.
	else if (S.Contains(TEXT("CROSSBOW")))
	{
		Apply(EQRFireMode::SingleShot, 50.f, 90.f, 120.f, 400.f, 2.5f);
		Mag(1, 1.2f);   // one bolt, slow crank
		WeaponType = EQRWeaponType::Bow;
		bIsPrecisionWeapon = true;
		AmmoItemId = TEXT("AMO_BOLT_STANDARD");
	}
	else if (S.Contains(TEXT("BOW")))
	{
		Apply(EQRFireMode::SingleShot, 70.f, 55.f, 100.f, 350.f, 2.0f);
		Mag(1, 0.6f);   // nock the next arrow
		WeaponType = EQRWeaponType::Bow;
		bIsPrecisionWeapon = true;
		AmmoItemId = TEXT("AMO_ARROW_STANDARD");
	}
	else if (S.Contains(TEXT("SLING")))
	{
		Apply(EQRFireMode::SingleShot, 80.f, 22.f, 40.f, 150.f, 1.5f);
		Mag(1, 0.8f);
		WeaponType = EQRWeaponType::Bow;
		// No ammo id: stones are free (F10-5).
	}

	// ── Shields ──────────────────────────────
	else if (S.Contains(TEXT("SHIELD")))
	{
		// A shove / bash if you "attack". Go through Apply so fire mode,
		// recoil and falloff range don't leak in from the previous gun.
		Apply(EQRFireMode::SemiAuto, 60.f, 8.f, 9999.f, 2.0f, 0.0f);
		Mag(1, 0.0f);
		WeaponType = EQRWeaponType::Shield;
		bIsShield = true;
		if (S.Contains(TEXT("PLASMA")) || S.Contains(TEXT("ENERGY")) || S.Contains(TEXT("REMNANT")))
		{
			ShieldDamageReduction = 0.92f;   // Halo-style energy shield
			ShieldMaxHP = 200.f;             // regenerating absorb pool (wiring TBD)
		}
		else if (S.Contains(TEXT("RIOT")))
			ShieldDamageReduction = 0.70f;   // ballistic riot shield
		else if (S.Contains(TEXT("SHELL")))
			ShieldDamageReduction = 0.58f;   // plates off a Shellmaw
		else
			ShieldDamageReduction = 0.45f;   // wood / scrap buckler
	}

	// ── Melee: crude + metal-tier blades ─────
	else if (S.Contains(TEXT("DAGGER")) || S.Contains(TEXT("KNIFE")))
		Melee(28.f  * MetalMult(), 1.8f, 200.f, 18.f);
	else if (S.Contains(TEXT("MACHETE")))
		Melee(40.f  * MetalMult(), 2.0f, 150.f, 22.f);
	else if (S.Contains(TEXT("SWORD")))
		Melee(55.f  * MetalMult(), 2.4f, 110.f, 26.f);
	else if (S.Contains(TEXT("AXE")) && !S.Contains(TEXT("PICK")))
		Melee(70.f  * MetalMult(), 2.2f,  85.f, 24.f);
	else if (S.Contains(TEXT("HATCHET")))
		Melee(45.f  * MetalMult(), 1.9f, 130.f, 20.f);
	else if (S.Contains(TEXT("PICKAXE")) || S.Contains(TEXT("PICK")))
		Melee(38.f  * MetalMult(), 2.0f, 100.f, 20.f);   // dual-use tool/weapon
	else if (S.Contains(TEXT("SPEAR")) || S.Contains(TEXT("JAVELIN")))
		Melee(50.f  * MetalMult(), 3.2f, 100.f, 16.f);   // reach
	else if (S.Contains(TEXT("CLUB")) || S.Contains(TEXT("MACE")) || S.Contains(TEXT("MAUL")))
		Melee(60.f  * MetalMult(), 2.0f,  90.f, 28.f);
	else if (S.Contains(TEXT("FIST")) || S.Contains(TEXT("KNUCKLE")))
		Melee(18.f  * MetalMult(), 1.6f, 260.f, 16.f);

	else
	{
		Apply(EQRFireMode::SemiAuto,  360.f, 30.f, 150.f, 300.f, 1.2f);
		Mag(10, 2.0f);
	}

	// The bare gun, then whatever is fitted to it. (On the server the parts
	// still belong to the previous gun until BindItemInstance, which
	// follows at once; parts the new gun has no slot for are ignored.)
	if (BareRecoilYaw < 0.0f) BareRecoilYaw = RecoilYawRandomRange;
	BareRecoilPitch = RecoilPitch;
	BareMagazine    = MagazineCapacity;
	BareReload      = ReloadTimeSeconds;
	if (UWorld* W = GetWorld()) W->GetTimerManager().ClearTimer(JamTimerHandle);
	bClearingJam = false;
	ApplyFittedParts();

	// Never carry more rounds than the new weapon's magazine holds.
	CurrentAmmo = FMath::Min(CurrentAmmo, MagazineCapacity);
}

bool UQRWeaponComponent::IsFirearmId(FName WeaponId)
{
	// Same order as ConfigureForWeaponId: guns are matched first, then
	// bows, shields and blades; an unrecognised id is armed as a plain gun.
	const FString S = WeaponId.ToString().ToUpper();
	static const TCHAR* const Guns[] = {
		TEXT("SMG"), TEXT("CARBINE"), TEXT("LONGRANGE"), TEXT("SNIPER"), TEXT("PUMP"),
		TEXT("SHOTGUN"), TEXT("DMR"), TEXT("PISTOL") };
	for (const TCHAR* Token : Guns)
	{
		if (S.Contains(Token)) return true;
	}
	static const TCHAR* const NotGuns[] = {
		TEXT("BOW"), TEXT("SLING"), TEXT("SHIELD"), TEXT("DAGGER"), TEXT("KNIFE"), TEXT("MACHETE"),
		TEXT("SWORD"), TEXT("AXE"), TEXT("HATCHET"), TEXT("PICK"), TEXT("SPEAR"), TEXT("JAVELIN"),
		TEXT("CLUB"), TEXT("MACE"), TEXT("MAUL"), TEXT("FIST"), TEXT("KNUCKLE") };
	for (const TCHAR* Token : NotGuns)
	{
		if (S.Contains(Token)) return false;
	}
	return true;
}

float UQRWeaponComponent::GetJamChance() const
{
	return QRCombatRules::JamChance(IsFirearm(), FoulingFactor, QRCartridge::Of(QRCartridge::LoadOf(QRRuleId(LoadedAs))).Jam);
}

void UQRWeaponComponent::BindItemInstance(UQRItemInstance* Item)
{
	BoundItem = Item;

	// What is fitted to this gun, the kind of round it is set to and how the
	// rounds in it are loaded.
	ActiveParts.Reset();
	EquippedAmmoItemId = NAME_None;
	if (Item)
	{
		for (const FName& Fitted : Item->FittedParts)
		{
			const std::string FittedId = QRRuleId(Fitted);
			if (QRArmoryRules::PartFor(FittedId).Slot != QRArmoryRules::ESlot::None
				|| (UsesAmmo() && UQRItemInstance::IsLoadWord(Fitted)))
			{
				ActiveParts.Add(Fitted);
			}
			else if (UsesAmmo() && Fitted != AmmoItemId && QRArmoryRules::SameFamily(QRRuleId(AmmoItemId), FittedId))
			{
				EquippedAmmoItemId = Fitted;
			}
		}
	}
	ApplyFittedParts();
	RefreshFouling();
	// The jam belongs to the gun as well. (Free ammo never jams, and only a
	// firearm can.)
	bIsJammed = Item && Item->bJammed && IsFirearm() && !bUnlimitedAmmo;
}

void UQRWeaponComponent::RefreshFouling()
{
	const UQRItemInstance* Item = BoundItem.Get();
	const UQRItemDefinition* Def = Item ? Item->Definition.Get() : nullptr;
	FoulingFactor = (Def && bSimulateFouling && IsFirearm() && !bUnlimitedAmmo)
		? QRCombatRules::FoulingFromCondition(Item->Durability, Def->MaxDurability)
		: 0.0f;
}

void UQRWeaponComponent::OnRep_AmmoState()
{
	OnAmmoChanged.Broadcast(CurrentAmmo);
}

void UQRWeaponComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* W = GetWorld())
	{
		W->GetTimerManager().ClearTimer(ReloadTimerHandle);
		W->GetTimerManager().ClearTimer(JamTimerHandle);
	}
	Super::EndPlay(EndPlayReason);
}

bool UQRWeaponComponent::TryFire(AActor* Target, UQRItemInstance* AmmoInstance)
{
	if (!CanFire()) return false;

	// Rate-of-fire gate. Authoritative pacing for every fire mode — a
	// full-auto weapon held down only lands shots at its RPM, and a
	// bolt/pump gun is forced to wait out its (slow) cycle delay before
	// the next round. Blocks spam-clicking past the cyclic rate too.
	if (!IsFireCadenceReady()) return false;
	if (const UWorld* W = GetWorld())
	{
		LastFireTimeSeconds = W->GetTimeSeconds();
	}

	// Check jam before firing. Skipped entirely in unlimited-ammo (test)
	// mode so the gun never jams to a stop on the range -- the prior
	// behaviour accumulated fouling -> rising jam chance -> a permanent
	// Jammed state that read as "the gun stopped working".
	if (!bUnlimitedAmmo && FMath::FRand() < GetJamChance())
	{
		bIsJammed   = true;
		WeaponState = EQRWeaponState::Jammed;
		if (UQRItemInstance* Gun = BoundItem.Get()) Gun->bJammed = true;
		OnWeaponJammed.Broadcast();
		OnAmmoChanged.Broadcast(CurrentAmmo);   // the readout shows the jam
		return false;
	}

	float Distance = 0.0f;
	if (Target && GetOwner())
		Distance = FVector::Dist(GetOwner()->GetActorLocation(), Target->GetActorLocation()) / 100.0f;

	// Apply the equipped ammo's damage multiplier + injury type here too —
	// previously only the trace path (ApplyPelletDamage) resolved ammo, so
	// poison/cryo/EMP rounds did nothing through this direct path.
	EQRInjuryType AmmoInjury = EQRInjuryType::Bleeding;
	float AmmoDamageMult = 1.0f;
	ResolveAmmoEffect(AmmoInjury, AmmoDamageMult);

	float Damage = ComputeEffectiveDamage(Distance) * AmmoDamageMult;

	if (Target)
	{
		if (UQRSurvivalComponent* Survival = Target->FindComponentByClass<UQRSurvivalComponent>())
		{
			Survival->ApplyDamage(Damage, AmmoInjury, GetOwner());
		}
		else
		{
			// No survival component (e.g. wildlife, which model health on
			// AQRWildlifeBase). Route through the engine damage pipeline so
			// the target's TakeDamage override handles it. Keeps this lower
			// module free of any game-module type dependency.
			AController* InstigatorController = nullptr;
			if (AActor* MyOwner = GetOwner())
			{
				InstigatorController = MyOwner->GetInstigatorController();
			}
			UGameplayStatics::ApplyDamage(Target, Damage, InstigatorController, GetOwner(), nullptr);
		}
	}

	// v1.17: canonical fouling increment (rough rounds ×5, suppressor ×1.5).
	// Unlimited-ammo (test) mode keeps the bore clean so accuracy + jam
	// chance never degrade during a long range session.
	if (!bUnlimitedAmmo && UsesAmmo())
	{
		// The shot wears the gun itself, so the fouling stays with it.
		UQRItemInstance* Gun = BoundItem.Get();
		if (bSimulateFouling && IsFirearm() && Gun && Gun->Definition && Gun->Definition->MaxDurability > 0.0f)
		{
			const float AmmoWear = QRCartridge::Of(QRCartridge::LoadOf(QRRuleId(LoadedAs))).Wear;
			Gun->ApplyDurabilityDamage(QRCombatRules::ShotConditionLoss(AmmoWear, bHasSuppressor)
				* AirFoulingMult * Gun->Definition->MaxDurability);
			RefreshFouling();
		}

		--CurrentAmmo;
		if (CurrentAmmo <= 0)
			WeaponState = EQRWeaponState::Empty;
	}

	OnWeaponFired.Broadcast(Target, Damage);
	OnAmmoChanged.Broadcast(CurrentAmmo);

	// F10-5: a bow / crossbow holds one round -- nock the next one
	// automatically when one is carried, instead of making R a per-shot
	// chore.
	if (CurrentAmmo <= 0 && MagazineCapacity == 1 && !IsAmmoFree() && GetReserveAmmo() > 0)
	{
		BeginReload();
	}
	return true;
}

float UQRWeaponComponent::ComputeEffectiveDamage(float DistanceMeters) const
{
	if (WeaponType == EQRWeaponType::Melee) return BaseDamage;

	// Linear falloff beyond effective range, which lies farther out for match rounds
	const float FullTo = EffectiveRangeMeters * QRCartridge::Of(QRCartridge::LoadOf(QRRuleId(LoadedAs))).Range;
	const float Falloff = FMath::Clamp(1.0f - (DistanceMeters - FullTo) / FullTo, 0.2f, 1.0f);
	return BaseDamage * Falloff;
}

EQRReloadResult UQRWeaponComponent::BeginReload()
{
	// Cannot reload while jammed (WeaponState check alone is insufficient — bIsJammed can be
	// true while state is Empty, which would let FinishReload silently set state=Ready while
	// the jam persists, creating a soft-lock where CanFire() is permanently false).
	// The owner clears the jam on R instead (F10-2).
	if (bIsJammed) return EQRReloadResult::Jammed;
	if (!UsesAmmo()) return EQRReloadResult::NoMagazine;
	if (WeaponState == EQRWeaponState::Firing || WeaponState == EQRWeaponState::Reloading
		|| WeaponState == EQRWeaponState::Holstered)
	{
		return EQRReloadResult::Busy;
	}
	// F10-5: never charge rounds (or play a reload) into a full magazine.
	if (CurrentAmmo >= MagazineCapacity) return EQRReloadResult::Full;
	// A spare magazine goes in whole, whatever kind of round is in it.
	UQRItemInstance* Spare = IsAmmoFree() || bLooseOnly ? nullptr : FindSpare();
	if (!Spare && !IsAmmoFree() && CountKind(GetLoadedKind()) <= 0)
	{
		// None left of this kind. An empty gun takes the next one; what is
		// still in the magazine is not mixed with another.
		const FName Next = NextKind();
		if (Next.IsNone()) return EQRReloadResult::NoAmmo;
		if (CurrentAmmo > 0) return EQRReloadResult::OtherKind;
		SetKind(Next);
		Notice(FText::Format(NSLOCTEXT("QR", "AmmoNextKind", "Loading {0}."), KindName(Next)));
	}
	if (!bRoundsOut && Spare)
	{
		UQRInventoryComponent* Mine = Pack();
		if (Mine && Mine->ReachSeconds(Spare) > 0.0f)
		{
			Mine->ReachFor(Spare, [this] { TGuardValue<bool> Got(bRoundsOut, true); BeginReload(); });
			return EQRReloadResult::Started;
		}
	}
	else if (!bRoundsOut && ReachForRounds()) return EQRReloadResult::Started;
	WeaponState = EQRWeaponState::Reloading;
	bSwapping = Spare != nullptr;
	SwapFor = Spare;
	if (IsFirearm()) Multicast_PlayReloadFX();

	// Complete the reload after ReloadTimeSeconds. A reload-animation
	// notify may call CompleteReload sooner; it clears this timer.
	if (UWorld* W = GetWorld())
	{
		W->GetTimerManager().SetTimer(ReloadTimerHandle, this,
			&UQRWeaponComponent::HandleReloadTimerElapsed,
			FMath::Max(0.05f, SecondsToReload()), false);
	}
	else
	{
		HandleReloadTimerElapsed();
	}
	return EQRReloadResult::Started;
}

void UQRWeaponComponent::HandleReloadTimerElapsed()
{
	CompleteReload();
}

FName UQRWeaponComponent::GetReloadAmmoId() const
{
	if (UsesAmmo() && !AmmoItemId.IsNone() && !EquippedAmmoItemId.IsNone())
	{
		return EquippedAmmoItemId;   // the selected arrow, bolt or special round
	}
	return AmmoItemId;
}

int32 UQRWeaponComponent::GetReserveAmmo() const
{
	const int32 Same = CountKind(GetLoadedKind());
	return Same > 0 || CurrentAmmo > 0 ? Same : CountKind(NextKind());
}

void UQRWeaponComponent::CompleteReload()
{
	if (WeaponState != EQRWeaponState::Reloading) return;
	if (UWorld* W = GetWorld())
	{
		W->GetTimerManager().ClearTimer(ReloadTimerHandle);
	}

	if (IsAmmoFree())
	{
		FinishReload(MagazineCapacity);
		return;
	}

	if (bSwapping)
	{
		// Dropped in the meantime: nothing goes in.
		UQRItemInstance* Magazine = SwapFor.Get();
		bSwapping = false;
		SwapFor.Reset();
		if (Magazine && CarriesItem(Magazine)) SwapIn(Magazine);
		else FinishReload(CurrentAmmo);
		return;
	}

	// Survival: load only what is carried of this kind (min(missing, carried)).
	const FName Id = GetReloadAmmoId();
	UQRInventoryComponent* Inv = GetOwner() ? GetOwner()->FindComponentByClass<UQRInventoryComponent>() : nullptr;
	const int32 Taken = Inv && !Id.IsNone() ? Inv->TakeLoad(Id, LoadedAs, FMath::Max(0, MagazineCapacity - CurrentAmmo)) : 0;
	FinishReload(CurrentAmmo + Taken);
}

void UQRWeaponComponent::CancelReload()
{
	if (UWorld* W = GetWorld())
	{
		W->GetTimerManager().ClearTimer(ReloadTimerHandle);
		// Hands that put the gun away stop working on its jam as well. The jam
		// stays in the gun; left running, the timer cleared a stowed gun and
		// called an empty hand ready to fire.
		W->GetTimerManager().ClearTimer(JamTimerHandle);
	}
	bClearingJam = false;
	bSwapping = false;
	SwapFor.Reset();
	if (WeaponState == EQRWeaponState::Reloading)
	{
		WeaponState = CurrentAmmo > 0 ? EQRWeaponState::Ready : EQRWeaponState::Empty;
	}
}

void UQRWeaponComponent::FinishReload(int32 NewAmmoCount)
{
	// Only accept FinishReload if we actually initiated a reload — prevents ammo refill exploit
	if (WeaponState != EQRWeaponState::Reloading) return;

	// Clamp to [0, MagazineCapacity]; negative NewAmmoCount would otherwise soft-lock CanFire()
	CurrentAmmo = FMath::Clamp(NewAmmoCount, 0, MagazineCapacity);
	WeaponState = CurrentAmmo > 0 ? EQRWeaponState::Ready : EQRWeaponState::Empty;
	OnWeaponReloaded.Broadcast();
	OnAmmoChanged.Broadcast(CurrentAmmo);
}

void UQRWeaponComponent::ClearJam()
{
	if (UWorld* W = GetWorld()) W->GetTimerManager().ClearTimer(JamTimerHandle);
	bClearingJam = false;
	if (bIsJammed || WeaponState == EQRWeaponState::Jammed)
	{
		bIsJammed     = false;
		if (UQRItemInstance* Gun = BoundItem.Get()) Gun->bJammed = false;
		if (WeaponState != EQRWeaponState::Holstered)
			WeaponState = (CurrentAmmo > 0 || bUnlimitedAmmo) ? EQRWeaponState::Ready : EQRWeaponState::Empty;
		OnAmmoChanged.Broadcast(CurrentAmmo);
	}
}

void UQRWeaponComponent::Clean()
{
	// Cleaning restores the bound gun's condition (does not clear an active
	// jam: ClearJam first).
	UQRItemInstance* Gun = BoundItem.Get();
	if (Gun && Gun->Definition && Gun->Definition->MaxDurability > 0.0f)
	{
		Gun->Durability = Gun->Definition->MaxDurability;
	}
	FoulingFactor = 0.0f;
}

void UQRWeaponComponent::ResolveAmmoEffect(EQRInjuryType& OutInjury, float& OutDmgMult) const
{
	OutInjury = EQRInjuryType::Bleeding;
	OutDmgMult = 1.0f;
	if (EquippedAmmoItemId.IsNone()) return;

	const FString S = EquippedAmmoItemId.ToString().ToUpper();

	// An arrow or bolt takes its damage from the one table (QRArmoryRules);
	// the branches below still choose the injury a person gets.
	const std::string ArrowId = QRRuleId(EquippedAmmoItemId);
	if (QRArmoryRules::IsArrow(ArrowId) || QRArmoryRules::IsBolt(ArrowId))
	{
		OutDmgMult = QRArmoryRules::ArrowFor(ArrowId).DamageMult;
		switch (QRArmoryRules::ArrowFor(ArrowId).Kind)
		{
		// Only injuries a person's vitals act on. Burning, sleep and the
		// rest are applied by the arrow effects, to animals and people alike.
		case QRArmoryRules::EArrow::Poison:    OutInjury = EQRInjuryType::Toxin; break;
		case QRArmoryRules::EArrow::Explosive: OutInjury = EQRInjuryType::Concussion; break;
		case QRArmoryRules::EArrow::Standard:
		case QRArmoryRules::EArrow::Broadhead:
		case QRArmoryRules::EArrow::ArmorPiercing: OutInjury = EQRInjuryType::Bleeding; break;
		default:                               OutInjury = EQRInjuryType::None; break;
		}
		return;
	}

	OutDmgMult = QRArmoryRules::RoundFor(ArrowId).Damage;   // the quiet round hits a little softer

	// Damage-payload arrows.
	if      (S.Contains(TEXT("POISON")))     { OutInjury = EQRInjuryType::Toxin;        OutDmgMult = 0.6f; }
	else if (S.Contains(TEXT("TOXIN")))      { OutInjury = EQRInjuryType::Toxin;        OutDmgMult = 0.6f; }
	else if (S.Contains(TEXT("TRANQ")) || S.Contains(TEXT("SLEEP")) || S.Contains(TEXT("SEDAT")))
	                                          { OutInjury = EQRInjuryType::Sedated;     OutDmgMult = 0.25f; }
	else if (S.Contains(TEXT("CRYO")) || S.Contains(TEXT("FROST")) || S.Contains(TEXT("ICE")))
	                                          { OutInjury = EQRInjuryType::Frostbite;   OutDmgMult = 0.7f; }
	else if (S.Contains(TEXT("EMP")) || S.Contains(TEXT("SHOCK")) || S.Contains(TEXT("ELEC")))
	                                          { OutInjury = EQRInjuryType::Shock;       OutDmgMult = 0.5f; }
	else if (S.Contains(TEXT("SMOKE")) || S.Contains(TEXT("GAS")))
	                                          { OutInjury = EQRInjuryType::Suffocation; OutDmgMult = 0.1f; }
	else if (S.Contains(TEXT("TRACKER")) || S.Contains(TEXT("MARK")))
	                                          { OutInjury = EQRInjuryType::Marked;      OutDmgMult = 0.1f; }
	else if (S.Contains(TEXT("FIRE")) || S.Contains(TEXT("INCEND")))
	                                          { OutInjury = EQRInjuryType::Burn;        OutDmgMult = 0.85f; }
	else if (S.Contains(TEXT("EXPLOS")) || S.Contains(TEXT("FRAG")))
	                                          { OutInjury = EQRInjuryType::Concussion;  OutDmgMult = 1.6f; }
	else if (S.Contains(TEXT("BLEED")) || S.Contains(TEXT("BROADHEAD")))
	                                          { OutInjury = EQRInjuryType::Bleeding;    OutDmgMult = 1.2f; }
	else if (S.Contains(TEXT("ARMOR")) || S.Contains(TEXT("PIERC")))
	                                          { OutInjury = EQRInjuryType::Bleeding;    OutDmgMult = 1.3f; }
}

void UQRWeaponComponent::ApplyPelletDamage(AActor* HitActor, const FHitResult& Hit)
{
	if (!HitActor) return;

	EQRInjuryType Injury;
	float AmmoMult;
	ResolveAmmoEffect(Injury, AmmoMult);

	const float DistanceMeters = Hit.Distance / 100.0f;
	float Damage = ComputeEffectiveDamage(DistanceMeters) * AmmoMult;

	if (UQRSurvivalComponent* Survival = HitActor->FindComponentByClass<UQRSurvivalComponent>())
	{
		// People are hit on their capsule; a shot into the top of it is a
		// headshot. (Animals resolve their own crit zones in TakeDamage.)
		if (WeaponType != EQRWeaponType::Melee && WeaponType != EQRWeaponType::Shield)
		{
			float Radius = 0.0f, HalfHeight = 0.0f;
			HitActor->GetSimpleCollisionCylinder(Radius, HalfHeight);
			if (QRCombatRules::IsHeadshot(float(Hit.ImpactPoint.Z),
					float(HitActor->GetActorLocation().Z) - HalfHeight, HalfHeight * 2.0f))
			{
				Damage *= QRCombatRules::HeadshotMultiplier;
			}
		}
		// An armour-piercing head skips part of the target's armour.
		if (WeaponType == EQRWeaponType::Bow && !EquippedAmmoItemId.IsNone())
		{
			const float Ignore = QRArmoryRules::ArrowFor(QRRuleId(EquippedAmmoItemId)).ArmorIgnore;
			if (Ignore > 0.0f)
			{
				Damage = QRArmoryRules::PierceDamage(Damage, Survival->ArmourDamageReduction, Ignore);
			}
		}
		Survival->ApplyDamage(Damage, Injury, GetOwner());
	}
	else
	{
		AController* InstigatorController = nullptr;
		if (AActor* MyOwner = GetOwner())
		{
			InstigatorController = MyOwner->GetInstigatorController();
		}
		// Point damage so the hit LOCATION flows to the target's TakeDamage
		// override -- AQRWildlifeBase uses it to detect headshots / crit
		// zones. ShotDir is just the trace direction for impulse / FX.
		const FVector ShotDir = Hit.TraceEnd != Hit.TraceStart
			? (Hit.TraceEnd - Hit.TraceStart).GetSafeNormal()
			: FVector::ForwardVector;
		UGameplayStatics::ApplyPointDamage(HitActor, Damage, ShotDir, Hit,
			InstigatorController, GetOwner(), nullptr);
	}
}

float UQRWeaponComponent::GetEffectiveSpreadDegrees(bool bIsAimed, bool bIsMoving) const
{
	// Precision weapons (DMR + the two snipers) are tack-drivers on ADS:
	// zero spread, no fouling effect, no movement penalty. The trade is
	// they still have the per-weapon slow RPM and a full hip-fire penalty
	// when not aimed, so they're only accurate at the cost of being slow
	// and requiring a stop-aim discipline.
	// Uneven, hand-loaded rounds are the one thing that spoils it.
	const QRCartridge::FLoad Load = QRCartridge::Of(QRCartridge::LoadOf(QRRuleId(LoadedAs)));
	if (bIsPrecisionWeapon && bIsAimed)
	{
		return Load.AimedDegrees;
	}

	float Spread = BaseSpreadDegrees * PartSpreadMult * Load.Spread;
	if (bIsAimed) Spread *= PartAimSpreadMult;   // an optic only helps when you look through it
	if (!bIsAimed) Spread *= HipFireSpreadMult;
	if (bIsMoving) Spread *= MovingSpreadMult;
	const float FoulMult = FMath::Lerp(1.0f, FoulingSpreadMult, FoulingFactor);
	Spread *= FoulMult;
	return Spread;
}

FQRFireResult UQRWeaponComponent::TryFireFromTrace(FVector TraceStart, FVector TraceForward,
	bool bIsAimed, bool bIsMoving, UQRItemInstance* AmmoInstance)
{
	FQRFireResult Result;
	if (!CanFire()) return Result;

	UWorld* W = GetWorld();
	if (!W) return Result;
	if (!TraceForward.Normalize()) return Result;

	const float SpreadDeg = GetEffectiveSpreadDegrees(bIsAimed, bIsMoving);
	const float ConeDeg   = SpreadDeg + PelletConeDegrees;
	const float ConeRad   = FMath::DegreesToRadians(ConeDeg);
	const float TanCone   = FMath::Tan(ConeRad);
	const float RangeCm   = MaxRangeMeters * 100.0f;

	// Orthonormal basis around TraceForward, computed once and reused per
	// pellet so the cone math doesn't drift.
	FVector Right = FVector::CrossProduct(FVector::UpVector, TraceForward);
	if (!Right.Normalize()) Right = FVector::RightVector;
	const FVector Up = FVector::CrossProduct(TraceForward, Right);

	FCollisionQueryParams Params(SCENE_QUERY_STAT(QRWeaponFire), /*bTraceComplex*/ false);
	if (AActor* MyOwner = GetOwner()) Params.AddIgnoredActor(MyOwner);

	const int32 NumPellets = FMath::Clamp(PelletsPerShot, 1, 20);

	bool bAnyHit = false;
	FHitResult BestHit;          // for the cosmetic FX origin
	FVector    BestDir = TraceForward;
	int32      Hits    = 0;
	Result.PelletEnds.Reserve(NumPellets);

	for (int32 p = 0; p < NumPellets; ++p)
	{
		// Sample a random direction inside the (spread + pellet) cone.
		// sqrt-distributed magnitude keeps the spray uniform over area.
		const float Theta     = FMath::FRandRange(0.0f, 2.0f * PI);
		const float Magnitude = FMath::Sqrt(FMath::FRand()) * TanCone;
		const FVector Offset  = (Right * FMath::Cos(Theta) + Up * FMath::Sin(Theta)) * Magnitude;
		const FVector PelletDir = (TraceForward + Offset).GetSafeNormal();
		const FVector TraceEnd  = TraceStart + PelletDir * RangeCm;

		// Melee weapons sweep a sphere instead of a thin line so a swing
		// connects without pixel-perfect aim -- you're hitting with an axe,
		// not threading a needle. Ranged weapons keep the precise line trace.
		FHitResult Hit;
		bool bHit = false;
		if (WeaponType == EQRWeaponType::Melee && MeleeSweepRadius > 1.0f)
		{
			bHit = W->SweepSingleByChannel(Hit, TraceStart, TraceEnd, FQuat::Identity,
				ECC_Visibility, FCollisionShape::MakeSphere(MeleeSweepRadius), Params);
		}
		else
		{
			bHit = W->LineTraceSingleByChannel(Hit, TraceStart, TraceEnd, ECC_Visibility, Params);
		}
		AActor* HitActor = bHit ? Hit.GetActor() : nullptr;

		// First pellet runs the gun mechanics (cadence, jam, ammo, fouling)
		// with a null target -- damage for EVERY pellet (including this one)
		// is applied below through ApplyPelletDamage, which carries the hit
		// location so the target can resolve a headshot / crit zone.
		if (p == 0)
		{
			if (!TryFire(nullptr, AmmoInstance))
			{
				return Result;   // jam / out-of-ammo / cadence: bail
			}
		}
		ApplyPelletDamage(HitActor, Hit);
		if (WeaponType == EQRWeaponType::Bow && !AmmoItemId.IsNone()) ApplyArrowHit(HitActor, Hit);

		// Record this pellet's endpoint (impact if it hit, otherwise the
		// far end of the trace) so the firer can draw N tracer lines.
		Result.PelletEnds.Add(bHit ? Hit.ImpactPoint : TraceEnd);

		if (bHit)
		{
			++Hits;
			if (!bAnyHit)
			{
				bAnyHit = true;
				BestHit = Hit;
				BestDir = PelletDir;
			}
		}
	}

	if (UQRInventoryComponent* Mine = Pack()) Mine->BreakReach(false);   // the hand was in the pack
	Result.bFired = true;
	Result.bHitSomething = bAnyHit;
	Result.HitActor      = bAnyHit ? BestHit.GetActor() : nullptr;
	Result.HitLocation   = bAnyHit ? BestHit.ImpactPoint  : (TraceStart + TraceForward * RangeCm);
	Result.HitNormal     = bAnyHit ? BestHit.ImpactNormal : -TraceForward;
	Result.DistanceMeters = bAnyHit ? (BestHit.Distance / 100.0f) : MaxRangeMeters;
	Result.Damage        = ComputeEffectiveDamage(Result.DistanceMeters) * FMath::Max(Hits, 1);

	// Recoil — aimed shots get reduced kick. Standard FPS feel.
	const float AimMult = bIsAimed ? 0.5f : 1.0f;
	Result.RecoilPitch = RecoilPitch * AimMult * QRArmoryRules::RoundFor(QRRuleId(GetReloadAmmoId())).Kick;
	Result.RecoilYaw   = FMath::FRandRange(-RecoilYawRandomRange, RecoilYawRandomRange) * AimMult;

	// Replicated cosmetic FX. Muzzle origin defaults to TraceStart — a
	// real socket lookup belongs once the held weapon mesh carries a
	// "Muzzle" socket; until then this anchors the flash to the camera.
	Multicast_PlayFireFX(TraceStart, Result.HitLocation, Result.HitNormal, bAnyHit);

	// That was the last arrow of the chosen type: back to the plain one
	// rather than an empty string. (After the hit above, which still
	// belonged to the chosen type.)
	if (WeaponType == EQRWeaponType::Bow && CurrentAmmo <= 0 && !IsAmmoFree()
		&& !EquippedAmmoItemId.IsNone() && GetReserveAmmo() <= 0)
	{
		DoLoadAmmo(AmmoItemId, true);
	}

	return Result;
}

void UQRWeaponComponent::Multicast_PlayFireFX_Implementation(
	FVector MuzzleLoc, FVector HitLoc, FVector HitNormal, bool bHit)
{
	UWorld* W = GetWorld();
	if (!W) return;

	// What kind of "shot" this is decides the FX. Only firearms get a
	// muzzle flash, flash light, tracer and gunshot; bows / slings get a
	// faint arrow streak; melee swings and shield bashes get nothing but
	// the impact puff where they connect.
	const bool bFirearm  = (WeaponType == EQRWeaponType::Ranged || WeaponType == EQRWeaponType::Improvised);
	const bool bDrawn    = (WeaponType == EQRWeaponType::Bow || WeaponType == EQRWeaponType::Thrown);

	// Muzzle flash. Prefer attaching to the owner's mesh at MuzzleSocketName
	// when both are present so the flash follows weapon motion; otherwise
	// just spawn at the supplied muzzle location.
	if (bFirearm && MuzzleFlashFX)
	{
		USceneComponent* AttachMesh = nullptr;
		if (AActor* OwnerActor = GetOwner())
		{
			AttachMesh = OwnerActor->FindComponentByClass<USkeletalMeshComponent>();
			if (!AttachMesh) AttachMesh = OwnerActor->FindComponentByClass<UStaticMeshComponent>();
		}

		if (AttachMesh && MuzzleSocketName != NAME_None && AttachMesh->DoesSocketExist(MuzzleSocketName))
		{
			UNiagaraFunctionLibrary::SpawnSystemAttached(
				MuzzleFlashFX, AttachMesh, MuzzleSocketName,
				FVector::ZeroVector, FRotator::ZeroRotator,
				EAttachLocation::SnapToTarget, /*bAutoDestroy*/ true);
		}
		else
		{
			UNiagaraFunctionLibrary::SpawnSystemAtLocation(
				W, MuzzleFlashFX, MuzzleLoc, FRotator::ZeroRotator);
		}
	}

	// Impact FX at the hit point, oriented to the hit normal.
	if (bHit && ImpactFX)
	{
		const FRotator ImpactRot = HitNormal.Rotation();
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(W, ImpactFX, HitLoc, ImpactRot);
	}

	// Tracer ribbon from muzzle to hit point (or trace end if miss).
	if (bFirearm && TracerFX)
	{
		const FVector Delta = HitLoc - MuzzleLoc;
		const FRotator TracerRot = Delta.Rotation();
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(W, TracerFX, MuzzleLoc, TracerRot);
	}

	// ── Built-in fallbacks (no Niagara assets in the library) ──────
	if (bFirearm && !MuzzleFlashFX)
	{
		// Hot flash sphere + a one-frame warm point light so shots kick
		// light onto nearby walls, which sells the fire far more than
		// the mesh itself.
		SpawnTransientMeshFX(W, TEXT("/Engine/BasicShapes/Sphere.Sphere"),
			MuzzleLoc, FRotator::ZeroRotator, FVector(0.10f),
			FLinearColor(1.0f, 0.85f, 0.45f), 0.05f);
		FActorSpawnParameters SP;
		SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		if (AActor* LightHolder = W->SpawnActor<AActor>(AActor::StaticClass(),
			MuzzleLoc, FRotator::ZeroRotator, SP))
		{
			UPointLightComponent* PL = NewObject<UPointLightComponent>(LightHolder);
			PL->RegisterComponent();
			PL->SetMobility(EComponentMobility::Movable);
			PL->SetIntensity(3000.0f);
			PL->SetLightColor(FLinearColor(1.0f, 0.8f, 0.5f));
			PL->SetAttenuationRadius(600.0f);
			PL->SetCastShadows(false);
			LightHolder->SetRootComponent(PL);
			LightHolder->SetActorLocation(MuzzleLoc);
			LightHolder->SetLifeSpan(0.06f);
		}
	}
	if (((bFirearm && !TracerFX) || bDrawn) && bHit)
	{
		// Thin emissive beam from muzzle to impact, one frame's worth of
		// travel — reads as a tracer streak at fire cadence. Bows get a
		// thinner, pale, slightly longer-lived streak (the arrow's path).
		const FVector Delta = HitLoc - MuzzleLoc;
		const float Len = Delta.Size();
		if (Len > 150.0f)
		{
			const FVector Mid = MuzzleLoc + Delta * 0.5f;
			const FRotator BeamRot = FRotationMatrix::MakeFromZ(Delta.GetSafeNormal()).Rotator();
			const float Thick = bDrawn ? 0.012f : 0.025f;
			const FLinearColor Tint = bDrawn ? FLinearColor(0.85f, 0.9f, 1.0f) : FLinearColor(1.0f, 0.75f, 0.35f);
			// Engine cylinder is 100 cm tall / 100 cm wide at scale 1.
			SpawnTransientMeshFX(W, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"),
				Mid, BeamRot, FVector(Thick, Thick, Len / 100.0f),
				Tint, bDrawn ? 0.10f : 0.07f);
		}
	}
	if (!ImpactFX && bHit)
	{
		SpawnTransientMeshFX(W, TEXT("/Engine/BasicShapes/Sphere.Sphere"),
			HitLoc + HitNormal * 4.0f, FRotator::ZeroRotator, FVector(0.14f),
			FLinearColor(1.0f, 0.6f, 0.25f), 0.12f);
	}

	// Weapon fire SFX at the muzzle. If no FireSound is wired on this
	// weapon, lazy-load the bundled Gunshot cue on first fire and cache
	// it process-wide. This replaces the prior CDO-time auto-wire
	// (removed because the Niagara siblings cascaded into LoadErrors)
	// while keeping the audio default working when the Fab pack is
	// present. LoadObject simply returns null when the asset is missing
	// and we play nothing in that case.
	// The default gunshot is for firearms only -- a sword swing or a bow
	// release playing a rifle crack was the old behaviour.
	USoundBase* SoundToPlay = FireSound;
	if (!SoundToPlay && bFirearm)
	{
		// Weak pointer: the cue isn't rooted by anything, so a raw static
		// pointer could dangle after a GC (e.g. across PIE sessions). If
		// it was collected, reload it; if the pack is missing, stop
		// retrying after the first failure.
		static TWeakObjectPtr<USoundBase> CachedDefault;
		static bool bDefaultMissing = false;
		if (!CachedDefault.IsValid() && !bDefaultMissing)
		{
			// Root layout (packs live at /Game/<Pack> since 2026-06-11)
			// and Gunshot_7-1 is the cue the pack actually ships -- the
			// old "/Game/Fabs/.../Gunshot_1-1_Cue" was doubly wrong
			// (stale prefix + nonexistent cue), so no shot ever sounded.
			USoundBase* Loaded = LoadObject<USoundBase>(nullptr,
				TEXT("/Game/Free_Sounds_Pack/cue/Gunshot_7-1_Cue.Gunshot_7-1_Cue"),
				nullptr, LOAD_NoWarn | LOAD_Quiet);
			CachedDefault = Loaded;
			bDefaultMissing = (Loaded == nullptr);
		}
		SoundToPlay = CachedDefault.Get();
	}
	if (SoundToPlay)
	{
		UGameplayStatics::PlaySoundAtLocation(W, SoundToPlay, MuzzleLoc, FireSoundVolume);
	}
}

void UQRWeaponComponent::Multicast_PlayReloadFX_Implementation()
{
	UWorld* W = GetWorld();
	const AActor* MyOwner = GetOwner();
	if (!W || !MyOwner || W->GetNetMode() == NM_DedicatedServer) return;
	// Same lazy weak cache as the default gunshot above.
	static TWeakObjectPtr<USoundBase> CachedReload;
	static bool bReloadMissing = false;
	if (!CachedReload.IsValid() && !bReloadMissing)
	{
		USoundBase* Loaded = LoadObject<USoundBase>(nullptr,
			TEXT("/Game/Free_Sounds_Pack/cue/Draw_Weapon_Metal_1-1_Cue.Draw_Weapon_Metal_1-1_Cue"),
			nullptr, LOAD_NoWarn | LOAD_Quiet);
		CachedReload = Loaded;
		bReloadMissing = (Loaded == nullptr);
	}
	if (USoundBase* Cue = CachedReload.Get())
	{
		UGameplayStatics::PlaySoundAtLocation(W, Cue, MyOwner->GetActorLocation(), 0.8f);
	}
}
