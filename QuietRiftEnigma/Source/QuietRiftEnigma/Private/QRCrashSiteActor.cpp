#include "QRCrashSiteActor.h"
#include "QRCodexArt.h"
#include "QRDifficultyRules.h"
#include "QRGameState.h"
#include "QRScavengedRules.h"
#include "QRWorldItem.h"
#include "QRSalvageLayout.h"
#include "QRItemDefinition.h"
#include "QRInventoryComponent.h"
#include "QRLootedRegistry.h"
#include "QRSaveSnapshotLibrary.h"
#include "QRWreckHatch.h"
#include "QRWreckRooms.h"
#include "Components/SphereComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Net/UnrealNetwork.h"
#include "Engine/World.h"
#include "Engine/HitResult.h"
#include "Engine/StaticMesh.h"
#include "UObject/ConstructorHelpers.h"
#include "CollisionQueryParams.h"
#include "TimerManager.h"

void AQRCrashSiteActor::ApplyArchetypeVisual()
{
	if (!WreckMesh) return;
	const FString Id = ArchetypeId.ToString();
	const TCHAR* MeshName =
		Id.Contains(TEXT("Armory"))      ? TEXT("SM_POI_ArmoryWreck") :
		Id.Contains(TEXT("MedBay"))      ? TEXT("SM_POI_MedBayWreck") :
		Id.Contains(TEXT("Galley"))      ? TEXT("SM_POI_GalleyWreck") :
		Id.Contains(TEXT("Food"))        ? TEXT("SM_POI_FoodWreck") :
		Id.Contains(TEXT("Rover"))       ? TEXT("SM_POI_RoverBayWreck") :
		Id.Contains(TEXT("Power"))       ? TEXT("SM_POI_PowerModuleWreck") :
		Id.Contains(TEXT("Comms"))       ? TEXT("SM_POI_CommsRelayDebris") :
		Id.Contains(TEXT("Cryo"))        ? TEXT("SM_POI_CryoPodCluster") :
		Id.Contains(TEXT("Avionics"))    ? TEXT("SM_POI_AvionicsWreck") :
		Id.Contains(TEXT("CommandBridge")) ? TEXT("SM_POI_AvionicsWreck") :
		Id.Contains(TEXT("Engineering")) ? TEXT("SM_POI_EngineeringWreck") :
		TEXT("SM_POI_LuggageWreck");
	// Codex's landmark exteriors (Art/Crash/Impact01): the low cyan
	// bridge prow and the amber core manifold, once imported by
	// qr_import_art_packs.py. SetWreckVisual fits them to 18 m like any
	// wreck; qr.CodexArt 0 keeps the older hulls.
	const TCHAR* Codex = Id.Contains(TEXT("CommandBridge")) ? TEXT("BridgeProw")
		: Id.Contains(TEXT("EngineeringCore")) ? TEXT("CoreManifold") : nullptr;
	if (UStaticMesh* M = Codex ? QRCodexArt::Mesh(TEXT("POIProps"), Codex) : nullptr)
	{
		SetWreckVisual(M);
		return;
	}
	const FString Path = FString::Printf(
		TEXT("/Game/Meshes/POIProps/%s.%s"), MeshName, MeshName);
	SetWreckVisual(LoadObject<UStaticMesh>(nullptr, *Path));
}

void AQRCrashSiteActor::SetWreckVisual(UStaticMesh* M)
{
	if (WreckMesh && M)
	{
		WreckMesh->SetStaticMesh(M);
		// Normalize to hero-wreck size: the generated FBX imports at
		// wildly inconsistent scales ("extremely small" in playtest).
		// Target ~18 m across regardless of source authoring.
		const float MaxExtent = M->GetBounds().BoxExtent.GetMax();
		if (MaxExtent > 1.0f)
		{
			WreckMesh->SetRelativeScale3D(FVector(900.0f / MaxExtent));
		}
	}
}

AQRCrashSiteActor::AQRCrashSiteActor()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;

	ProximitySphere = CreateDefaultSubobject<USphereComponent>(TEXT("ProximitySphere"));
	SetRootComponent(ProximitySphere);
	ProximitySphere->InitSphereRadius(800.0f);
	ProximitySphere->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	ProximitySphere->SetCollisionResponseToAllChannels(ECR_Overlap);

	WreckMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("WreckMesh"));
	WreckMesh->SetupAttachment(ProximitySphere);
	WreckMesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	// Visible default — no code path ever assigned a mesh, so every
	// wreck rendered as nothing. ApplyArchetypeVisual refines per type.
	static ConstructorHelpers::FObjectFinder<UStaticMesh> DefaultWreck(
		TEXT("/Game/Meshes/POIProps/SM_POI_LuggageWreck"));
	if (DefaultWreck.Succeeded())
	{
		WreckMesh->SetStaticMesh(DefaultWreck.Object);
	}

	WorldItemClass = AQRWorldItem::StaticClass();
}

void AQRCrashSiteActor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AQRCrashSiteActor, ArchetypeId);
	DOREPLIFETIME(AQRCrashSiteActor, RequiredToolItemId);
	DOREPLIFETIME(AQRCrashSiteActor, bUnlocked);
	DOREPLIFETIME(AQRCrashSiteActor, SectionKind);
}

void AQRCrashSiteActor::ClearScatteredLoot()
{
	for (TWeakObjectPtr<AActor>& W : ScatteredLoot)
	{
		if (AActor* A = W.Get()) A->Destroy();
	}
	ScatteredLoot.Reset();
}

FGuid AQRCrashSiteActor::GetWreckGuid() const
{
	const FString WreckKey = FString::Printf(TEXT("WRECK_%s_%d_%d"),
		*ArchetypeId.ToString(),
		FMath::RoundToInt(GetActorLocation().X),
		FMath::RoundToInt(GetActorLocation().Y));
	return FGuid(GetTypeHash(WreckKey),
		GetTypeHash(WreckKey + TEXT("::QR")), 0x57524B21u,
		static_cast<uint32>(WreckKey.Len()));
}

double AQRCrashSiteActor::HullRadiusCm() const
{
	// The fragment is hidden under Ring B: the set's footprint counts, where
	// WorldStatic traces reach the pad.
	if (HasRingB()) return AssemblyRadiusCm;
	if (!WreckMesh || !WreckMesh->GetStaticMesh()) return 0.0;
	const FBoxSphereBounds B = WreckMesh->GetStaticMesh()->GetBounds().TransformBy(WreckMesh->GetComponentTransform());
	return (B.Origin - GetActorLocation()).Size2D() + B.BoxExtent.Size2D();
}

FText AQRCrashSiteActor::NameOf(FName Archetype)
{
	// The encyclopedia's wreck list.
	static const TMap<FName, FText> Names = {
		{TEXT("MajorCrash_CommandBridge"),   NSLOCTEXT("QR", "BridgeWreck", "Command Bridge")},
		{TEXT("MajorCrash_EngineeringCore"), NSLOCTEXT("QR", "CoreWreck", "Engineering Core")},
		{TEXT("MinorCrash_Luggage"),         NSLOCTEXT("QR", "LuggageWreck", "Meridian Hull Scar")},
		{TEXT("MinorCrash_Galley"),          NSLOCTEXT("QR", "RingBWreck", "Galley Rib Three")},
		{TEXT("MinorCrash_MedBay"),          NSLOCTEXT("QR", "MedBayWreck", "Whitebox Medbay")},
		{TEXT("MinorCrash_Avionics"),        NSLOCTEXT("QR", "AvionicsWreck", "Tallfall Avionics Mast")},
		{TEXT("MinorCrash_PowerCore"),       NSLOCTEXT("QR", "PowerWreck", "Nadir Power Cradle")},
		{TEXT("MinorCrash_Armory"),          NSLOCTEXT("QR", "ArmoryWreck", "Blackglass Armory")},
		{TEXT("MinorCrash_RoverBay"),        NSLOCTEXT("QR", "RoverWreck", "Rover Bay")},
		{TEXT("MinorCrash_CommsRelay"),      NSLOCTEXT("QR", "RelayWreck", "Fallen Comms Relay")},
		{TEXT("MinorCrash_CryoBank"),        NSLOCTEXT("QR", "CryoWreck", "Pod Bank")},
	};
	const FText* Known = Names.Find(Archetype);
	return Known ? *Known : NSLOCTEXT("QR", "SomeWreck", "Wreck");
}

void AQRCrashSiteActor::FurnishRooms()
{
	if (!HasAuthority()) return;
	QRWreckRooms::FSite Place;
	Place.Host = this;
	Place.Id = ArchetypeId;
	Place.Guid = GetWreckGuid();
	Place.Middle = GetActorLocation();
	Place.RadiusCm = FMath::Max(150.0, HullRadiusCm());
	if (bSectionBuilt && !HasRingB())
	{
		// The lit section has bare end walls: the easy door beside the way in,
		// the other two at the far end.
		for (const FVector& Spot : {FVector(1445.0, 255.0, 0.0), FVector(3360.0, 255.0, 180.0), FVector(3360.0, -255.0, 180.0)})
			Place.Known.Add(FTransform(FRotator(0.0, Spot.Z, 0.0), FVector(Spot.X, Spot.Y, QRSalvage::Deck * 100.0)) * GetActorTransform());
	}
	if (QRWreckRooms::Furnish(Place, Rooms, RoomTries >= 7)) return;
	if (++RoomTries < 8) GetWorldTimerManager().SetTimer(RoomTimer, this, &AQRCrashSiteActor::FurnishRooms, 5.0f, false);
	else UE_LOG(LogTemp, Warning, TEXT("[QRWreck] %s: %d locked room(s) stand, there is no place for the rest"),
		*GetSiteName().ToString(), Rooms.Num());
}

void AQRCrashSiteActor::RearmIfNotLooted()
{
	if (!HasAuthority()) return;
	if (PendingLootTemplate.Entries.Num() == 0) return;
	UWorld* W = GetWorld();
	UQRLootedRegistry* Registry = W ? W->GetSubsystem<UQRLootedRegistry>() : nullptr;
	if (!Registry) return;
	ScatteredLoot.Reset();
	bUnlocked = Registry->HasBeenLooted(GetWreckGuid());
	bHasPendingLoot = !bUnlocked;
}

bool AQRCrashSiteActor::TryUnlockWithInventory(UQRInventoryComponent* Inventory)
{
	if (!HasAuthority()) return false;
	if (bUnlocked) return true;
	if (!RequiredToolItemId.IsNone())
	{
		if (!Inventory) return false;
		if (Inventory->CountItem(RequiredToolItemId) <= 0) return false;
	}
	bUnlocked = true;

	// First unlock scatters the held-back interior loot. The tool is a
	// KEY, not a consumable -- breaching the armory with a cutting torch
	// doesn't destroy the torch.
	if (bHasPendingLoot)
	{
		bHasPendingLoot = false;
		PopulateLoot(PendingLootTemplate, PendingLootSeed);
	}
	return bUnlocked;
}


void AQRCrashSiteActor::PopulateLoot(const FQRCrashLootTemplate& Template, int32 Seed)
{
	if (!HasAuthority() || (!RequiredToolItemId.IsNone() && !bUnlocked)) return;
	UWorld* W = GetWorld();
	if (!W || !WorldItemClass) return;

	// One scatter per wreck per SAVE, ever. Resume regeneration re-runs
	// SpawnAll → PopulateLoot; without this guard every reload re-rolled
	// the full hero-wreck haul (an infinite loot exploit). Keyed by a
	// deterministic id from the wreck's placement, persisted through
	// UQRLootedRegistry alongside container looted-state.
	const FGuid WreckGuid = GetWreckGuid();
	UQRLootedRegistry* Registry = W->GetSubsystem<UQRLootedRegistry>();
	if (Registry && Registry->HasBeenLooted(WreckGuid))
	{
		bUnlocked = true;
		bHasPendingLoot = false;
		return;
	}
	const bool bNeedsKey = ArchetypeId == TEXT("MajorCrash_CommandBridge");
	bool bKeyPlaced = false;

	ClearScatteredLoot();
	FRandomStream Rng(Seed);
	const FVector Center = GetActorLocation();
	const double Inner = 125.0 + HullRadiusCm();
	FCollisionQueryParams Params(SCENE_QUERY_STAT(QRCrashScatter));
	Params.AddIgnoredActor(this);
	const FCollisionObjectQueryParams Ground(ECC_WorldStatic);
	TArray<FVector> Occupied;

	for (const FQRCrashLootEntry& Entry : Template.Entries)
	{
		if (Entry.ItemId.IsNone()) continue;
		// Reference parts, keys and data are as likely on every difficulty.
		const float Chance = QRScavenged::Left(TCHAR_TO_ANSI(*Entry.ItemId.ToString())) ? Entry.SpawnChance
			: QRDifficulty::LootChance(Entry.SpawnChance, AQRGameState::DifficultyOf(this));
		if (Rng.FRand() > Chance) continue;

		// Asset-registry resolver — seeders put every definition in a
		// bucket subfolder (Items/<Bucket>/<Id>), so the old flat-path
		// LoadObject returned null for EVERY entry and no wreck ever
		// scattered a single item (including the only TOL_MED_KEY).
		UQRItemDefinition* Def = FQRSaveSnapshot::ResolveItemDefinition(Entry.ItemId);
		if (!Def)
		{
			UE_LOG(LogTemp, Warning, TEXT("[QRCrash] no item def for '%s' — entry skipped"),
				*Entry.ItemId.ToString());
			continue;
		}

		const int32 Quantity = Rng.RandRange(Entry.MinQty, FMath::Max(Entry.MinQty, Entry.MaxQty));

		// Keep one RNG draw per angle, radius and yaw. Retries are local
		// so a blocked slot cannot reroll later items in the template.
		const float Angle = Rng.FRandRange(0.0f, 2.0f * PI);
		const float Radius = Rng.FRandRange(80.0f, FMath::Max(100.0f, ScatterRadiusCm));
		const FRotator SpawnRot(0.0f, Rng.FRandRange(0.0f, 360.0f), 0.0f);
		FVector SpawnLoc = FVector::ZeroVector;
		bool bFound = false;
		if (bSectionBuilt && !HasRingB())
		{
			// Relocate two existing drops. No extra rolls or bonus copies.
			// The key stays in the open ring even if an interior is blocked.
			int32 Bay = INDEX_NONE;
			if (SectionKind == 1)
			{
				if (Entry.ItemId == TEXT("REF_SURVIVAL_MANUAL")) Bay = 0;
				if (Entry.ItemId == TEXT("TEC_DATA_CORE")) Bay = 1;
			}
			else
			{
				if (Entry.ItemId == TEXT("REF_TOOLMAKING_JIG")) Bay = 0;
				if (Entry.ItemId == TEXT("REF_FORGE_DIE_SET")) Bay = 1;
			}
			if (Bay != INDEX_NONE)
			{
				SpawnLoc = GetActorTransform().TransformPosition(FVector(QRSalvage::BayX[Bay]*100,
					QRSalvage::BayY[Bay]*100,QRSalvage::Deck*100+3));
				bFound = !Occupied.ContainsByPredicate([&](const FVector& Other)
					{ return FVector::DistSquared2D(SpawnLoc,Other) < 10000.0; });
			}
		}
		for (int32 Attempt = 0; !bFound && Attempt < 48; ++Attempt)
		{
			const double A = Angle + Attempt * 2.39996323;
			const double Dist = Inner + Radius + (Attempt / 16) * 125.0;
			const FVector At = Center + FVector(FMath::Cos(A) * Dist, FMath::Sin(A) * Dist, 0);
			if (bSectionBuilt && !HasRingB())
			{
				const FVector Local = GetActorTransform().InverseTransformPosition(At)*.01;
				if (QRSalvage::InSection(Local.X,Local.Y)) continue;
			}
			if (Occupied.ContainsByPredicate([&](const FVector& Other)
				{ return FVector::DistSquared2D(At, Other) < 10000.0; })) continue;
			FHitResult Hit;
			const FVector Up(0, 0, 1500);
			if (!W->LineTraceSingleByObjectType(Hit, At + Up, At - Up, Ground, Params) ||
				!Hit.GetComponent() || Hit.GetComponent()->GetCollisionResponseToChannel(ECC_Pawn) != ECR_Block ||
				Hit.ImpactNormal.Z < 0.75) continue;
			SpawnLoc = Hit.ImpactPoint + FVector(0, 0, 3);
			bFound = true;
			break;
		}
		if (!bFound)
		{
			UE_LOG(LogTemp, Warning, TEXT("[QRWreck] %s has no ground slot for %s at %s"),
				*ArchetypeId.ToString(), *Entry.ItemId.ToString(), *Center.ToString());
			continue;
		}

		FActorSpawnParameters SpawnParams;
		SpawnParams.Owner = this;
		SpawnParams.SpawnCollisionHandlingOverride =
			ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		AQRWorldItem* Spawned = W->SpawnActor<AQRWorldItem>(
			WorldItemClass, SpawnLoc, SpawnRot, SpawnParams);
		if (Spawned)
		{
			Spawned->InitializeFrom(Def, Quantity);
			Spawned->bWreckLoot = true;
			// One ration in six came down hard: the package leaks, eat it soon
			// (UQRItemInstance::IsSealed). Its own stream, the others stay as they were.
			if (Def->FoodOriginClass == EQRFoodOriginClass::EarthSealed || Def->FoodOriginClass == EQRFoodOriginClass::ShipRation)
			{
				FRandomStream Torn(static_cast<int32>(HashCombine(GetTypeHash(Entry.ItemId.ToString()), static_cast<uint32>(Seed + Occupied.Num()))));
				if (Torn.FRand() < 1.0f / 6.0f) Spawned->SpoilProgress = Torn.FRandRange(0.25f, 0.5f);
			}
			ScatteredLoot.Add(Spawned);
			Occupied.Add(SpawnLoc);
			if (Entry.ItemId == TEXT("TOL_MED_KEY")) bKeyPlaced = true;
		}
	}

	// Keep a failed attempt atomic. F can retry once collision is ready.
	// Never save a "looted" bridge with its only key missing.
	if ((bNeedsKey && !bKeyPlaced) || (Occupied.IsEmpty() && !Template.Entries.IsEmpty()))
	{
		ClearScatteredLoot();
		bUnlocked = false;
		bHasPendingLoot = true;
		UE_LOG(LogTemp, Warning, TEXT("[QRWreck] Scatter failed for %s. Search to retry."), *ArchetypeId.ToString());
		return;
	}
	if (Registry) Registry->MarkLooted(WreckGuid);
	bUnlocked = true;
	bHasPendingLoot = false;
}
