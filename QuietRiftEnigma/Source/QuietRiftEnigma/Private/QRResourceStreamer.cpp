#include "QRResourceStreamer.h"
#include "QRCave.h"
#include "QRRemnantSite.h"
#include "QRTileRings.h"
#include "QRCrashClearing.h"
#include "QRClearingLayout.h"
#include "QRWildlands.h"
#include "QRWoodland.h"
#include "QRHarvestableBase.h"
#include "QRMineralNode.h"
#include "QRMinorPOIActor.h"
#include "QRWaterSource.h"
#include "QRWorldGenSubsystem.h"
#include "QRGameMode.h"
#include "QRSaveTypes.h"
#include "QRBootLog.h"
#include "QRPlantRules.h"
#include "Flora/QRFlora_AsterbarkTree.h"
#include "Flora/QRFlora_BlackstemReed.h"
#include "Flora/QRFlora_CinderThorn.h"
#include "Flora/QRFlora_FarPlants.h"
#include "Flora/QRFlora_FerricBloom.h"
#include "Flora/QRFlora_GlasbarkTree.h"
#include "Flora/QRFlora_IronbrineCups.h"
#include "Flora/QRFlora_LatticeBulb.h"
#include "Flora/QRFlora_MawcapBloom.h"
#include "Flora/QRFlora_MeltpodRind.h"
#include "Flora/QRFlora_NullmintNodes.h"
#include "Flora/QRFlora_ResinChimney.h"
#include "Flora/QRFlora_RustcapFungus.h"
#include "Flora/QRFlora_SlagrootTree.h"
#include "Flora/QRFlora_SmokebarkTree.h"
#include "Flora/QRFlora_SourLanternBerry.h"
#include "Flora/QRFlora_SpiralReed.h"
#include "Flora/QRFlora_VelvetspineTree.h"
#include "Wildlife/QREliteRules.h"
#include "Engine/AssetManager.h"
#include "Misc/PackageName.h"
#include "Engine/Brush.h"
#include "Engine/HitResult.h"
#include "Engine/StaticMeshActor.h"
#include "Components/PrimitiveComponent.h"
#include "GameFramework/Volume.h"
#include "Engine/World.h"
#include "CollisionQueryParams.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Math/RandomStream.h"

namespace
{
	// Marks our FQRChunkDelta entries (FGuid D) so other systems can
	// share ChunkDeltas later without their entries being misread.
	constexpr uint32 QRResourceGuidTag = 0x52455331;   // "RES1"

	// Slot index bases: random slots, the tile's water pool, the starter
	// cluster (1000-1008 nodes, 1009 the starter pool), then minor-POI
	// clusters (2000 + poiIndex * 16 + n).
	constexpr int32 QRWaterSlot        = 900;
	constexpr int32 QRStarterSlotBase  = 1000;
	constexpr int32 QRStarterWaterSlot = QRStarterSlotBase + 9;
	constexpr int32 QRPOISlotBase      = 2000;
	constexpr int32 QRCaveSlotBase     = 90000;    // + 32 for each cave
	// Forage litter (sticks / loose stones): 100000 + n, starter litter
	// 1020 + n -- both clear of every range above.
	constexpr int32 QRForageSlotBase        = 100000;
	constexpr int32 QRStarterForageSlotBase = QRStarterSlotBase + 20;

	// W1: chance a tile of this biome holds a pool, and whether it is brine.
	struct FQRWaterChance { const TCHAR* Biome; float Chance; bool bBrine; };
	const FQRWaterChance QRWaterChances[] = {
		{ TEXT("WetBasins"),     0.45f, false },
		{ TEXT("ShallowFens"),   0.45f, false },
		{ TEXT("MeltlineEdges"), 0.30f, false },
		{ TEXT("MossFields"),    0.20f, false },
		{ TEXT("ThermalCracks"), 0.25f, true  },
	};

	// Never-regrowing nodes (RegrowthTimeHours <= 0) remember forever.
	constexpr double QRNeverHours = 1.0e9;

	const FIntPoint QRNoTile(TNumericLimits<int32>::Min(), TNumericLimits<int32>::Min());
}

AQRResourceStreamer::AQRResourceStreamer()
{
	PrimaryActorTick.bCanEverTick = true;
	CenterTile = QRNoTile;
}

void AQRResourceStreamer::BeginPlay()
{
	Super::BeginPlay();
	if (!HasAuthority())
	{
		SetActorTickEnabled(false);
		return;
	}
	BuildRosters();
	PreloadMeshes();
	RefreshWorldInfo();
	if (UQRWorldGenSubsystem* Sub = GetWorld() ? GetWorld()->GetSubsystem<UQRWorldGenSubsystem>() : nullptr)
	{
		Sub->OnWorldGenComplete.AddDynamic(this, &AQRResourceStreamer::HandleWorldGenComplete);
	}
}

void AQRResourceStreamer::RefreshWorldInfo()
{
	if (UQRWorldGenSubsystem* Sub = GetWorld() ? GetWorld()->GetSubsystem<UQRWorldGenSubsystem>() : nullptr)
	{
		WorldSeed = Sub->WorldSeed;
	}
	bHaveStart = false;   // latched on the next Tick from the GameMode
}

void AQRResourceStreamer::HandleWorldGenComplete()
{
	// A different world: old depletion keys point at other ground.
	RefreshWorldInfo();
	ResetAll(/*bForgetDepletion=*/true);
}

void AQRResourceStreamer::BuildRosters()
{
	auto Add = [this](const TCHAR* Biome, std::initializer_list<UClass*> Flora, std::initializer_list<EQRNodeKind> Nodes)
	{
		FQRResourceRoster& R = Rosters.Add(FName(Biome));
		R.Flora = TArray<UClass*>(Flora);
		R.Nodes = TArray<EQRNodeKind>(Nodes);
	};
	using K = EQRNodeKind;
	UClass* Glasbark    = AQRFlora_GlasbarkTree::StaticClass();
	UClass* Lattice     = AQRFlora_LatticeBulb::StaticClass();
	UClass* Smokebark   = AQRFlora_SmokebarkTree::StaticClass();
	UClass* SpiralReed  = AQRFlora_SpiralReed::StaticClass();
	UClass* Velvetspine = AQRFlora_VelvetspineTree::StaticClass();
	UClass* Slagroot    = AQRFlora_SlagrootTree::StaticClass();
	UClass* Cinder      = AQRFlora_CinderThorn::StaticClass();
	UClass* Ironbrine   = AQRFlora_IronbrineCups::StaticClass();
	UClass* Mawcap      = AQRFlora_MawcapBloom::StaticClass();
	UClass* Blackstem   = AQRFlora_BlackstemReed::StaticClass();
	UClass* Meltpod     = AQRFlora_MeltpodRind::StaticClass();
	UClass* Resin       = AQRFlora_ResinChimney::StaticClass();
	UClass* Nullmint    = AQRFlora_NullmintNodes::StaticClass();
	UClass* Rustcap     = AQRFlora_RustcapFungus::StaticClass();
	UClass* Lantern     = AQRFlora_SourLanternBerry::StaticClass();
	UClass* Asterbark   = AQRFlora_AsterbarkTree::StaticClass();
	UClass* Ferric      = AQRFlora_FerricBloom::StaticClass();

	// From the species header comments (slice 5 agreed table). Smokebark
	// is in every Surface biome so a fresh start always has wood. Water
	// pools roll separately (QRWaterChances).
	Add(TEXT("BasaltShelf"),    { Glasbark, Lattice, Smokebark },         { K::Stone, K::Razorstone });
	Add(TEXT("WindPlains"),     { SpiralReed, Velvetspine, Smokebark },   { K::Stone, K::ClearGrit, K::Fiber });
	Add(TEXT("MeltlineEdges"),  { Glasbark, Lattice, Smokebark },         { K::Stone, K::Fluxstone, K::Sunwire });
	Add(TEXT("CraterFloors"),   { Slagroot, Cinder, Smokebark },          { K::Stone, K::Scrap, K::Vitrified, K::ClearGrit });
	Add(TEXT("WetBasins"),      { Ironbrine, Mawcap, Blackstem },         { K::Stone, K::TarSeep });
	Add(TEXT("ShallowFens"),    { SpiralReed, Blackstem, Mawcap },        { K::Stone, K::Fiber });
	Add(TEXT("ThermalCracks"),  { Meltpod, Slagroot, Cinder, Resin },     { K::Fluxstone, K::TarSeep, K::Stone });
	Add(TEXT("GlassDunes"),     { Lattice, SpiralReed },                  { K::ClearGrit, K::Vitrified, K::Stone });
	Add(TEXT("MossFields"),     { Nullmint, Rustcap, Lantern },           { K::Stone, K::Fiber });
	Add(TEXT("MagneticRidges"), { Asterbark, Ferric },                    { K::Magnet, K::Razorstone, K::Stone });
	Add(TEXT("HighRims"),       { Asterbark, Velvetspine },               { K::Darkglass, K::Sunwire, K::Stone });
	Add(TEXT("ColdBasins"),     { Nullmint },                             { K::Frostspark, K::BrineCrust, K::Stone });
	Add(TEXT("CanyonWebs"),     { Rustcap, Velvetspine },                 { K::Razorstone, K::Darkglass, K::Stone });
	Add(TEXT("RidgeShadows"),   { Velvetspine, Lantern, Smokebark },      { K::Darkglass, K::Stone });
	for (const QRPlant::FStand& One : QRPlant::Stands)
	{
		FQRResourceRoster& R = Rosters.FindChecked(FName(UTF8_TO_TCHAR(One.Biome.data())));
		R.RareShare = One.Share;
		R.Rare = One.Plant == "Knifeleaf" ? AQRFlora_KnifeleafFan::StaticClass() : One.Plant == "SilkCyst" ? AQRFlora_SilkCystVine::StaticClass()
			: One.Plant == "EmberLace" ? AQRFlora_EmberLace::StaticClass() : AQRFlora_CrystalLichen::StaticClass();
	}
	// The damp ones of the deep biomes hold a Mawcap Prime now and then.
	for (const TCHAR* Damp : { TEXT("ColdBasins"), TEXT("CanyonWebs") }) Rosters.FindChecked(FName(Damp)).bMawcapPrime = true;
}

void AQRResourceStreamer::PreloadMeshes()
{
	// First-use synchronous loads hitched each new species; warm them all.
	TArray<FSoftObjectPath> Paths;
	TSet<UClass*> Seen;
	for (const TPair<FName, FQRResourceRoster>& Pair : Rosters)
	{
		TArray<UClass*> Kinds = Pair.Value.Flora;
		Kinds.Add(Pair.Value.Rare);
		Kinds.Add(AQRFlora_ThreadmoldSheet::StaticClass());
		for (UClass* C : Kinds)
		{
			if (!C || Seen.Contains(C)) continue;
			Seen.Add(C);
			if (const AQRHarvestableBase* CDO = C->GetDefaultObject<AQRHarvestableBase>())
			{
				// The mesh ApplyBodyMesh will use: DefaultMesh once it is
				// imported, else FallbackMesh (no missing-package warnings).
				for (const TSoftObjectPtr<UStaticMesh>* Soft : { &CDO->DefaultMesh, &CDO->FallbackMesh })
				{
					if (Soft->IsNull()) continue;
					const FSoftObjectPath P = Soft->ToSoftObjectPath();
					if (FPackageName::DoesPackageExist(P.GetLongPackageName()))
					{
						Paths.AddUnique(P);
						break;
					}
				}
				// Codex bodies (qr.CodexArt) are picked per plant; warm every
				// imported one.
				for (const FQRHarvestBodyVariant& V : CDO->BodyVariants)
				{
					const FSoftObjectPath P = V.Mesh.ToSoftObjectPath();
					if (!P.IsNull() && FPackageName::DoesPackageExist(P.GetLongPackageName()))
					{
						Paths.AddUnique(P);
					}
				}
			}
		}
	}
	AQRWaterSource::GetMeshPaths(Paths);
	const UEnum* KE = StaticEnum<EQRNodeKind>();
	for (int32 i = 0; KE && i < KE->NumEnums() - 1; ++i)   // last entry is _MAX
	{
		AQRMineralNode::GetKindMeshPaths(static_cast<EQRNodeKind>(KE->GetValueByIndex(i)), Paths);
		TArray<FQRHarvestBodyVariant> Bodies;
		AQRMineralNode::GetKindBodyVariants(static_cast<EQRNodeKind>(KE->GetValueByIndex(i)), Bodies);
		for (const FQRHarvestBodyVariant& V : Bodies)
		{
			const FSoftObjectPath P = V.Mesh.ToSoftObjectPath();
			if (FPackageName::DoesPackageExist(P.GetLongPackageName())) Paths.AddUnique(P);
		}
	}
	if (Paths.Num() > 0)
	{
		PreloadHandle = UAssetManager::GetStreamableManager().RequestAsyncLoad(Paths, FStreamableDelegate());
	}
}

FIntPoint AQRResourceStreamer::TileAt(const FVector& P) const
{
	return FIntPoint(FMath::FloorToInt32(P.X / TileCm()), FMath::FloorToInt32(P.Y / TileCm()));
}

double AQRResourceStreamer::NowGameHours() const
{
	UWorld* W = GetWorld();
	if (const AQRGameMode* GM = W ? W->GetAuthGameMode<AQRGameMode>() : nullptr)
	{
		return GM->GetTotalGameHours();
	}
	return W ? W->GetTimeSeconds() / 3600.0 : 0.0;
}

int32 AQRResourceStreamer::GetLiveNodeCount() const
{
	int32 N = 0;
	for (const TPair<FIntPoint, FQRResourceLiveTile>& Pair : LiveTiles)
	{
		for (const TWeakObjectPtr<AQRHarvestableBase>& Weak : Pair.Value.Nodes)
		{
			if (Weak.IsValid()) ++N;
		}
	}
	return N;
}

void AQRResourceStreamer::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	UWorld* W = GetWorld();
	UQRWorldGenSubsystem* Sub = W ? W->GetSubsystem<UQRWorldGenSubsystem>() : nullptr;
	if (!Sub || !Sub->bGenerated) return;

	// Behind the loading screen the world build drives this streamer
	// (PrimeAround + GenerateNextPendingTile).
	if (const AQRGameMode* BuildGM = W->GetAuthGameMode<AQRGameMode>())
	{
		if (BuildGM->IsWorldBuildActive()) return;
	}

	// Every player needs gatherables under them, not just the host
	// (QRTileRings.h: union of rings, shared tiles once, four rings at most).
	TArray<FVector> Viewers;
	GatherViewers(Viewers);
	if (Viewers.Num() == 0) return;

	// The GameMode computes the surface start during its BeginPlay, after
	// this actor spawned; latch it on the first tick.
	if (!bHaveStart)
	{
		if (const AQRGameMode* GM = W->GetAuthGameMode<AQRGameMode>())
		{
			const FVector A = GM->GetStartAnchor();
			StartXY = FVector2D(A.X, A.Y);
			bHaveStart = true;
		}
	}

	ForestCooldown-=DeltaTime;
	if (ForestCooldown<=0.f)
	{
		ForestCooldown=.3f;
		RefreshForestNodes(Viewers);
	}
	TArray<FIntPoint> ViewerTiles;
	for (const FVector& At : Viewers) ViewerTiles.Add(TileAt(At));
	TArray<FIntPoint> NowCenters;
	NowCenters.SetNum(QRTileRings::MaxCenters);
	NowCenters.SetNum(QRTileRings::DistinctCenters(ViewerTiles.GetData(), ViewerTiles.Num(), NowCenters.GetData()));
	// CenterTile doubles as the "rebuild the ring" sentinel (QRNoTile).
	if (CenterTile == QRNoTile || NowCenters != RingCenters)
	{
		CenterTile = NowCenters[0];
		RefreshRing(NowCenters);
	}

	GenCooldown -= DeltaTime;
	if (GenCooldown <= 0.0f && PendingTiles.Num() > 0)
	{
		GenCooldown = TileGenInterval;
		GenerateNextPendingTile();
	}

	RegrowCooldown -= DeltaTime;
	if (RegrowCooldown <= 0.0f)
	{
		RegrowCooldown = 1.0f;
		TickRegrowth();
	}
}

void AQRResourceStreamer::PrimeAround(const FVector& Center)
{
	// Tick latches the start anchor on its first frame; the world build
	// fills tiles before any Tick, and without the anchor the starter
	// cluster (wood, stone, fiber, food, a pool) is missing.
	if (!bHaveStart)
	{
		if (const AQRGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<AQRGameMode>() : nullptr)
		{
			const FVector A = GM->GetStartAnchor();
			StartXY = FVector2D(A.X, A.Y);
			bHaveStart = true;
		}
	}
	const FIntPoint T = TileAt(Center);
	CenterTile = T;
	RefreshRing({ T });
}

void AQRResourceStreamer::GatherViewers(TArray<FVector>& Out) const
{
	const UWorld* W = GetWorld();
	if (!W) return;
	// Controller order: the host is first, so it is never the one the
	// four-ring budget leaves out.
	for (FConstPlayerControllerIterator It = W->GetPlayerControllerIterator(); It; ++It)
	{
		const APlayerController* PC = It->Get();
		if (const APawn* Body = PC ? PC->GetPawn() : nullptr) Out.Add(Body->GetActorLocation());
	}
}

bool AQRResourceStreamer::GenerateNextPendingTile()
{
	while (PendingTiles.Num() > 0)
	{
		const FIntPoint T = PendingTiles[0];
		PendingTiles.RemoveAt(0);
		if (LiveTiles.Contains(T)) continue;

		TUniquePtr<FQRBootScope> Boot;
		if (!bBootFirstTileLogged)
		{
			bBootFirstTileLogged = true;
			Boot = MakeUnique<FQRBootScope>(FString::Printf(
				TEXT("ResourceStreamer first tile fill (%d,%d)"), T.X, T.Y));
		}
		GenerateTile(T);
		return true;
	}
	return false;
}

void AQRResourceStreamer::RefreshRing(const TArray<FIntPoint>& Centers)
{
	RingCenters = Centers;
	const FIntPoint* Data = RingCenters.GetData();
	const int32 Num = RingCenters.Num();

	// Unload only beyond radius + 1 of every player: walking along a tile
	// edge used to destroy and respawn a whole row per crossing.
	TArray<FIntPoint> Drop;
	for (const TPair<FIntPoint, FQRResourceLiveTile>& Pair : LiveTiles)
	{
		if (QRTileRings::ShouldDrop(Pair.Key, Data, Num, RingRadiusTiles)) Drop.Add(Pair.Key);
	}
	for (const FIntPoint& T : Drop) UnloadTile(T);

	PendingTiles.Reset();
	for (const FIntPoint& Center : RingCenters)
	{
		for (int32 Dx = -RingRadiusTiles; Dx <= RingRadiusTiles; ++Dx)
		{
			for (int32 Dy = -RingRadiusTiles; Dy <= RingRadiusTiles; ++Dy)
			{
				const FIntPoint T = Center + FIntPoint(Dx, Dy);
				if (!LiveTiles.Contains(T)) PendingTiles.AddUnique(T);
			}
		}
	}
	// Nearest to any player first; ties in a fixed order.
	PendingTiles.Sort([Data, Num](const FIntPoint& A, const FIntPoint& B)
	{
		const int64 Da = QRTileRings::NearestSq(A, Data, Num);
		const int64 Db = QRTileRings::NearestSq(B, Data, Num);
		if (Da != Db) return Da < Db;
		return A.X != B.X ? A.X < B.X : A.Y < B.Y;
	});
}

void AQRResourceStreamer::BuildTileSlots(const FIntPoint& Tile, TArray<FQRResourceSlot>& Out) const
{
	const UQRWorldGenSubsystem* Sub = GetWorld() ? GetWorld()->GetSubsystem<UQRWorldGenSubsystem>() : nullptr;
	if (!Sub) return;

	const float T = TileCm();
	const FVector2D Origin(Tile.X * T, Tile.Y * T);
	FRandomStream Rng(static_cast<int32>(HashCombine(GetTypeHash(Tile),
		static_cast<uint32>(WorldSeed) ^ 0x5EED0F10u)));

	// Ferric Bloom leans toward the local magnetic field (its mesh tilts
	// toward +X): one field yaw per tile, from its own stream so no other
	// draw shifts; each bloom gets it +/- 15 deg (qr_flora_catalog.py).
	const float FieldYaw = FRandomStream(static_cast<int32>(HashCombine(GetTypeHash(Tile),
		static_cast<uint32>(WorldSeed) ^ 0xFE771C0Du))).FRandRange(0.0f, 360.0f);

	// Random slots. Every slot draws the same five numbers whatever it
	// ends up being, so one slot's outcome never shifts another's.
	const int32 Total = FloraPerTile + NodesPerTile;
	for (int32 i = 0; i < Total; ++i)
	{
		const float Px   = Rng.FRand();
		const float Py   = Rng.FRand();
		const float Pick = Rng.FRand();
		const int32 Var  = Rng.RandRange(0, 9999);
		const float Yaw  = Rng.FRandRange(0.0f, 360.0f);

		FQRResourceSlot S;
		S.Slot    = i;
		S.XY      = Origin + FVector2D(Px * T, Py * T);
		S.Variant = Var;
		S.Yaw     = Yaw;

		const FName Biome = Sub->GetBiomeAt(FVector(S.XY.X, S.XY.Y, 0.0f));
		const FQRResourceRoster* R = Rosters.Find(Biome);   // HazardBelt / off-map: none
		if (!R) continue;
		if (i < FloraPerTile)
		{
			if (R->Flora.Num() == 0) continue;
			S.FloraClass = R->Flora[FMath::Min(FMath::FloorToInt(Pick * R->Flora.Num()), R->Flora.Num() - 1)];
			if (S.FloraClass && S.FloraClass->IsChildOf(AQRFlora_FerricBloom::StaticClass()))
			{
				S.Yaw = FieldYaw + (Yaw / 360.0f - 0.5f) * 30.0f;
			}
			else if (R->bMawcapPrime &&
				QRFaunaCells::Depth(S.XY.Size() / 100000.0, Sub->WorldMapSizeKm) >= QRElites::MawcapMinDepth &&
				QRFaunaCells::Unit(QRFaunaCells::Key(WorldSeed, Tile.X, Tile.Y, i, 10)) < QRElites::MawcapShare)
			{
				S.FloraClass = AQRFlora_MawcapBloomPrime::StaticClass();
			}
			else if (R->Rare && QRFaunaCells::Unit(QRFaunaCells::Key(WorldSeed, Tile.X, Tile.Y, i, 23)) < R->RareShare)
			{
				S.FloraClass = R->Rare;
			}
		}
		else
		{
			if (R->Nodes.Num() == 0) continue;
			S.Kind = R->Nodes[FMath::Min(FMath::FloorToInt(Pick * R->Nodes.Num()), R->Nodes.Num() - 1)];
		}
		Out.Add(S);
	}

	// Forage litter: fallen sticks under trees, loose stones everywhere.
	// Own stream (adding it shifted no other slot). Treeless biomes get
	// mostly stones.
	{
		FRandomStream FRng(static_cast<int32>(HashCombine(GetTypeHash(Tile),
			static_cast<uint32>(WorldSeed) ^ 0xF0A6E5A1u)));
		for (int32 n = 0; n < ForagePerTile; ++n)
		{
			const float Px   = FRng.FRand();
			const float Py   = FRng.FRand();
			const float Pick = FRng.FRand();
			const int32 Var  = FRng.RandRange(0, 9999);
			const float Yaw  = FRng.FRandRange(0.0f, 360.0f);
			FQRResourceSlot S;
			S.Slot    = QRForageSlotBase + n;
			S.XY      = Origin + FVector2D(Px * T, Py * T);
			S.Variant = Var;
			S.Yaw     = Yaw;
			const FQRResourceRoster* R = Rosters.Find(Sub->GetBiomeAt(FVector(S.XY.X, S.XY.Y, 0.0f)));
			if (!R) continue;
			const bool bWooded = R->Flora.ContainsByPredicate([](const UClass* C)
			{
				return C && C->GetName().Contains(TEXT("Tree"));
			});
			S.Kind = (Pick < (bWooded ? 0.55f : 0.15f)) ? EQRNodeKind::Sticks : EQRNodeKind::Pebbles;
			Out.Add(S);
		}
	}

	// Water pool: its own stream, so adding it shifted no other slot.
	{
		FRandomStream WRng(static_cast<int32>(HashCombine(GetTypeHash(Tile),
			static_cast<uint32>(WorldSeed) ^ 0x3A7E7001u)));
		const float Px   = WRng.FRand();
		const float Py   = WRng.FRand();
		const float Roll = WRng.FRand();
		const float Yaw  = WRng.FRandRange(0.0f, 360.0f);
		const FVector2D XY = Origin + FVector2D(Px * T, Py * T);
		const FString Biome = Sub->GetBiomeAt(FVector(XY.X, XY.Y, 0.0f)).ToString();
		for (const FQRWaterChance& C : QRWaterChances)
		{
			if (Biome != C.Biome) continue;
			if (Roll < C.Chance)
			{
				FQRResourceSlot S;
				S.Slot       = QRWaterSlot;
				S.XY         = XY;
				S.FloraClass = C.bBrine ? AQRWaterSource_Brine::StaticClass() : AQRWaterSource::StaticClass();
				S.Yaw        = Yaw;
				Out.Add(S);
			}
			break;
		}
	}

	// Near the clearing, use actual harvestable trees. Address each slot
	// by lattice index and its own tile, even when the start straddles tiles.
	const AQRGameMode* GM = GetWorld()->GetAuthGameMode<AQRGameMode>();
	if (bHaveStart && GM && GM->HasCrashClearing() &&
		FMath::Abs(Origin.X + T * .5 - StartXY.X) <= T * .5 + 6600 &&
		FMath::Abs(Origin.Y + T * .5 - StartXY.Y) <= T * .5 + 6600)
	{
		for (int32 Index = 0; Index < QRClearing::TreeCount; ++Index)
		{
			double X, Y;
			if (!QRClearing::Tree(Sub->WorldSeed, Index, X, Y)) continue;
			FQRResourceSlot S;
			S.XY = StartXY + FVector2D(X * 100, Y * 100);
			if (TileAt(FVector(S.XY.X, S.XY.Y, 0)) != Tile) continue;
			S.Slot = 1200 + Index; // 1200..1560, before minor POIs
			S.FloraClass = AQRFlora_GlasbarkTree::StaticClass();
			S.Yaw = static_cast<float>(QRClearing::Random(Sub->WorldSeed, Index, 19) * 360);
			Out.Add(S);
		}
	}

	// Starter cluster: guaranteed wood, stone, fiber, flint and food near
	// the start whatever biome it rolled (band distortion can put the
	// start in a treeless Mid biome). 55-75 m out: past the colony
	// infrastructure (~15 m) and the villager ring (40 m).
	if (bHaveStart && TileAt(FVector(StartXY.X, StartXY.Y, 0.0f)) == Tile)
	{
		struct FStarter { UClass* Flora; EQRNodeKind Kind; };
		const FStarter Starters[] = {
			{ AQRFlora_SmokebarkTree::StaticClass(),   EQRNodeKind::Stone },
			{ nullptr,                                 EQRNodeKind::Stone },
			{ nullptr,                                 EQRNodeKind::Fiber },
			{ AQRFlora_SmokebarkTree::StaticClass(),   EQRNodeKind::Stone },
			{ nullptr,                                 EQRNodeKind::Razorstone },
			{ nullptr,                                 EQRNodeKind::Stone },
			{ AQRFlora_SmokebarkTree::StaticClass(),   EQRNodeKind::Stone },
			{ AQRFlora_SourLanternBerry::StaticClass(), EQRNodeKind::Stone },
			{ nullptr,                                 EQRNodeKind::Fiber },
		};
		const int32 N = UE_ARRAY_COUNT(Starters);
		for (int32 i = 0; i < N; ++i)
		{
			const float Ang = (static_cast<float>(i) / N) * 2.0f * PI + 0.35f;
			const float Rad = (5500.0f + (i % 3) * 1000.0f);
			FQRResourceSlot S;
			S.Slot       = QRStarterSlotBase + i;
			S.XY         = StartXY + FVector2D(FMath::Cos(Ang), FMath::Sin(Ang)) * Rad;
			S.FloraClass = Starters[i].Flora;
			S.Kind       = Starters[i].Kind;
			S.Variant    = i * 7 + 3;
			S.Yaw        = i * 41.0f;
			Out.Add(S);
		}

		// Starter litter, 8-22 m out: the first sticks and stones are in
		// sight of the spawn (knap, twist fiber, haft -- the stone axe in
		// the first few minutes, Vintage Story / Green Hell style).
		for (int32 i = 0; i < 8; ++i)
		{
			const float Ang = 0.9f + i * (2.0f * PI / 8.0f);
			const float Rad = 800.0f + (i % 4) * 450.0f;
			FQRResourceSlot S;
			S.Slot    = QRStarterForageSlotBase + i;
			S.XY      = StartXY + FVector2D(FMath::Cos(Ang), FMath::Sin(Ang)) * Rad;
			S.Kind    = (i % 2 == 0) ? EQRNodeKind::Sticks : EQRNodeKind::Pebbles;
			S.Variant = i * 13 + 5;
			S.Yaw     = i * 67.0f;
			Out.Add(S);
		}

		// Keep existing slots and the seeded rolls above. A close ring
		// gives a knapping shard even when the first random piles are unlucky.
		for (int32 i=0; i<10; ++i)
		{
			const float Ang=.22f+i*(2.f*PI/10.f);
			const float Rad=(i%2==0 ? 360.f : 580.f);
			FQRResourceSlot S;
			S.Slot=QRStarterForageSlotBase+8+i;
			S.XY=StartXY+FVector2D(FMath::Cos(Ang),FMath::Sin(Ang))*Rad;
			S.Kind=(i==3 || i==7) ? EQRNodeKind::Fiber :
				(i==1 || i==6) ? EQRNodeKind::Sticks : EQRNodeKind::Pebbles;
			S.Variant=i*7+2;
			S.Yaw=i*53.f;
			Out.Add(S);
		}

		// A non-hunting food route just beyond the pod. Keep these keys
		// separate so existing players retain depletion on the original ring.
		for (int32 i=0; i<4; ++i)
		{
			const float Angle=.73f+i*(PI*.5f);
			FQRResourceSlot S;
			S.Slot=QRStarterForageSlotBase+18+i;
			S.XY=StartXY+FVector2D(FMath::Cos(Angle),FMath::Sin(Angle))*(i%2 ? 1200. : 950.);
			S.FloraClass=i%2 ? AQRFlora_LatticeBulb::StaticClass() : AQRFlora_SourLanternBerry::StaticClass();
			S.Yaw=i*77.f;
			Out.Add(S);
		}

		// Starter pool, 30 m out (inside the 40 m villager ring, past the
		// ~15 m colony infrastructure): drinkable water from the first minute.
		// First flat-enough point on the ring, so one bad slope doesn't
		// leave the start dry (a pool stores nothing, so its exact spot
		// can move freely).
		for (int32 a = 0; a < 12; ++a)
		{
			const float Ang = 0.35f + PI / N + a * (2.0f * PI / 12.0f);
			const FVector2D XY = StartXY + FVector2D(FMath::Cos(Ang), FMath::Sin(Ang)) * 3000.0f;
			FVector Ground;
			if (!TraceGround(XY, Ground, MaxWaterSlopeDeg)) continue;
			FQRResourceSlot S;
			S.Slot       = QRStarterWaterSlot;
			S.XY         = XY;
			S.FloraClass = AQRWaterSource::StaticClass();
			S.Yaw        = a * 30.0f;
			Out.Add(S);
			break;
		}
	}

	// Minor POI clusters: extra slots of the tile the POI stands in, so
	// they stream and remember depletion like everything else.
	for (int32 k = 0; k < Sub->POIPlacements.Num(); ++k)
	{
		const FQRPOIPlacement& P = Sub->POIPlacements[k];
		if (!AQRMinorPOIActor::IsMinorArchetype(P.ArchetypeId)) continue;
		if (TileAt(P.WorldLocation) != Tile) continue;

		TArray<FQRMinorPOIClusterEntry> Spec;
		AQRMinorPOIActor::GetClusterSpec(P.ArchetypeId, Spec);
		// Bore Eight's ridge: same draws, but keep the nodes off the bay.
		const bool bBoreHost = AQRMinorPOIActor::IsBoreEightHost(Sub->POIPlacements, P);
		const float HostYaw = bBoreHost ? AQRMinorPOIActor::PlacementYaw(Sub->WorldSeed, P.WorldLocation) : 0.0f;
		FRandomStream PRng(static_cast<int32>(HashCombine(static_cast<uint32>(k) * 2654435761u,
			static_cast<uint32>(WorldSeed) ^ 0xC1057E12u)));
		for (int32 n = 0; n < Spec.Num() && n < 16; ++n)
		{
			float Ang = PRng.FRandRange(0.0f, 2.0f * PI);
			if (bBoreHost) Ang = AQRMinorPOIActor::AngleClearOfBoreEight(Ang, HostYaw);
			// Clear of the landmark mesh; an old camp's floors are smaller.
			const bool bOldCamp = P.ArchetypeId == TEXT("AbandonedCamp");
			const float Rad = PRng.FRandRange(bOldCamp ? 750.0f : 1200.0f, bOldCamp ? 1200.0f : 3000.0f);
			FQRResourceSlot S;
			S.Slot       = QRPOISlotBase + k * 16 + n;
			S.XY         = FVector2D(P.WorldLocation.X, P.WorldLocation.Y) + FVector2D(FMath::Cos(Ang), FMath::Sin(Ang)) * Rad;
			S.FloraClass = Spec[n].FloraClass;
			S.Kind       = Spec[n].Kind;
			S.Variant    = PRng.RandRange(0, 9999);
			S.Yaw        = PRng.FRandRange(0.0f, 360.0f);
			Out.Add(S);
		}
	}
	// Ore in the caves that begin or end in this tile.
	TArray<AQRCave*> Caves;
	AQRCave::All(GetWorld(), Caves);
	for (const AQRCave* Cave : Caves)
	{
		if (FVector2D::DistSquared(FVector2D(Cave->GetActorLocation()), Origin + FVector2D(T, T) * 0.5) > FMath::Square(T + 12000.0)) continue;
		TArray<AQRCave::FOre> Ore;
		Cave->ListOre(Ore);
		for (const AQRCave::FOre& One : Ore)
		{
			if (One.Nth >= 20 || TileAt(One.Where) != Tile) continue;
			FQRResourceSlot S;
			S.Slot    = QRCaveSlotBase + Cave->GetIndex() * 32 + One.Nth;
			S.XY      = FVector2D(One.Where);
			S.Kind    = One.Kind;
			S.Variant = One.Nth * 7 + Cave->GetIndex();
			S.Yaw     = float(One.Yaw);
			S.Floor   = One.Where.Z;
			Out.Add(S);
		}
		// What grows in the dark has the last twelve numbers.
		Cave->ListGrowth(Ore);
		for (const AQRCave::FOre& One : Ore)
		{
			if (One.Nth >= 12 || TileAt(One.Where) != Tile) continue;
			FQRResourceSlot S;
			S.Slot       = QRCaveSlotBase + Cave->GetIndex() * 32 + 20 + One.Nth;
			S.XY         = FVector2D(One.Where);
			S.FloraClass = One.bLichen ? AQRFlora_CrystalLichen::StaticClass() : AQRFlora_ThreadmoldSheet::StaticClass();
			S.Yaw        = float(One.Yaw);
			S.Floor      = One.Where.Z;
			Out.Add(S);
		}
	}
	// Same world lattice as the visual canopy. These sparse Glassbarks
	// belong exclusively to the resource streamer, including when felled.
	const AQRCrashClearing* Site = GM ? GM->GetCrashClearing() : nullptr;
	if (Site && Site->HasWildlands())
	{
		const FVector Pod = Site->GetActorLocation() * .01;
		constexpr double CellCm = QRWoodland::Pitch * 100.0;
		const int32 FirstX = FMath::FloorToInt32(Origin.X / CellCm);
		const int32 FirstY = FMath::FloorToInt32(Origin.Y / CellCm);
		const int32 LastX = FMath::FloorToInt32((Origin.X + T) / CellCm);
		const int32 LastY = FMath::FloorToInt32((Origin.Y + T) / CellCm);
		for (int32 J=FirstY; J<=LastY; ++J)
		for (int32 I=FirstX; I<=LastX; ++I)
		{
			const auto P = QRWoodland::Cell(Site->LayoutSeed,I,J);
			if (!P.Harvest || TileAt(FVector(P.X*100,P.Y*100,0)) != Tile) continue;
			if (!QRWoodland::Grow(Site->LayoutSeed,I,J,P,Pod.X,Pod.Y,
				Site->GroveDensity(P.X,P.Y),Site->PadDistance(P.X,P.Y))) continue;
			FQRResourceSlot S;
			S.XY = FVector2D(P.X*100,P.Y*100);
			S.Slot = P.Slot;
			S.FloraClass = AQRFlora_GlasbarkTree::StaticClass();
			S.Yaw = float(QRClearing::Random(Site->LayoutSeed ^ 0x447au,I,J)*360);
			Out.Add(S);
		}
	}

}

bool AQRResourceStreamer::TraceGround(const FVector2D& XY, FVector& OutLoc, float MaxSlope) const
{
	UWorld* W = GetWorld();
	if (!W) return false;

	// By object type, and the FIRST thing hit must be real ground: a
	// dressing canopy, wreck, build piece or another node means "no slot
	// here" -- never spawn inside or under it, and never at Z = 0.
	FCollisionObjectQueryParams OP;
	OP.AddObjectTypesToQuery(ECC_WorldStatic);
	OP.AddObjectTypesToQuery(ECC_WorldDynamic);
	FCollisionQueryParams QP(SCENE_QUERY_STAT(QRResourceGround), /*bTraceComplex*/ false, this);
	FHitResult Hit;
	if (!W->LineTraceSingleByObjectType(Hit,
		FVector(XY.X, XY.Y, 100000.0f), FVector(XY.X, XY.Y, -100000.0f), OP, QP))
	{
		return false;
	}
	if (AQRRemnantSite::Covers(W, Hit.ImpactPoint) || AQRCave::Covers(W, Hit.ImpactPoint)) return false;
	const AActor* A = Hit.GetActor();
	// AVolume is an ABrush: a query-enabled volume's top face is not ground.
	const AQRCrashClearing* Site = Cast<AQRCrashClearing>(A);
	const bool bClearingFloor = Site && Site->IsTerrain(Hit.GetComponent());
	if (bClearingFloor && Site->HasWildlands())
	{
		const FVector Local = (Hit.ImpactPoint - Site->GetActorLocation())*.01;
		if (QRWildlands::Bank(Site->LayoutSeed,Local.X,Local.Y) < 2) return false;
	}
	const bool bGround = A && !A->IsA<AVolume>()
		&& (bClearingFloor || A->IsA<AStaticMeshActor>() || A->IsA<ABrush>()
		    || A->GetClass()->GetName().Contains(TEXT("Landscape")));
	if (!bGround) return false;

	const float SlopeDeg = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(Hit.ImpactNormal.Z, -1.0f, 1.0f)));
	if (SlopeDeg > MaxSlope) return false;

	OutLoc = Hit.ImpactPoint;
	return true;
}

AQRHarvestableBase* AQRResourceStreamer::SpawnSlot(const FIntPoint& Tile, const FQRResourceSlot& S, double Now)
{
	UWorld* W = GetWorld();
	if (!W) return nullptr;
	FVector Loc;
	const bool bWater = S.FloraClass && S.FloraClass->IsChildOf(AQRWaterSource::StaticClass());
	if (S.Floor.IsSet()) Loc = FVector(S.XY, S.Floor.GetValue());
	else if (!TraceGround(S.XY, Loc, bWater ? MaxWaterSlopeDeg : MaxSlopeDeg)) return nullptr;

	UClass* Cls = S.FloraClass ? S.FloraClass : AQRMineralNode::StaticClass();
	const FTransform Xf(FRotator(0.0f, S.Yaw, 0.0f), Loc);
	AQRHarvestableBase* Node = W->SpawnActorDeferred<AQRHarvestableBase>(Cls, Xf, this, nullptr,
		ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!Node) return nullptr;

	// Before BeginPlay: the stable id (keeps BeginPlay from rolling a
	// random GUID), game-hour regrowth, and the mineral's kind.
	Node->NodeId = FName(*FString::Printf(TEXT("RN_%d_%d_%d"), Tile.X, Tile.Y, S.Slot));
	Node->bClockedExternally = true;
	if (AQRMineralNode* M = Cast<AQRMineralNode>(Node))
	{
		M->bStarterShard=S.Kind==EQRNodeKind::Pebbles && S.Slot>=QRStarterForageSlotBase+8 &&
			S.Slot<QRStarterForageSlotBase+18;
		M->Kind    = S.Kind;
		M->Variant = S.Variant;
	}
	Node->FinishSpawning(Xf);

	const FIntVector Key(Tile.X, Tile.Y, S.Slot);
	if (bWater)
	{
		Memory.Remove(Key);   // pools never deplete; nothing to restore
	}
	else if (const FQRResourceMemory* Mem = Memory.Find(Key))
	{
		if (Mem->RegrowAtHour >= 0.0 && Now >= Mem->RegrowAtHour)
		{
			Memory.Remove(Key);   // grew back while nobody was here
		}
		else
		{
			const int32 Max = FMath::Max(1, Node->MaxHarvestCharges);
			const int32 Charges = (Mem->Fraction <= 0.0f) ? 0
				: FMath::Clamp(FMath::RoundToInt(Mem->Fraction * Max), 1, Max);
			if (Charges < Max) Node->RestoreCharges(Charges);
			if (Charges > 0) Node->RestoreWork(Mem->Work);
		}
	}
	if (S.Floor.IsSet() && !S.FloraClass)   // cutting a plant loosens no roof
		if (AQRCave* Cave = AQRCave::At(W, Loc + FVector(0.0, 0.0, 70.0))) Cave->Mind(Node);
	return Node;
}

void AQRResourceStreamer::GenerateTile(const FIntPoint& Tile)
{
	TArray<FQRResourceSlot> Slots;
	BuildTileSlots(Tile, Slots);

	const double Now = NowGameHours();
	FQRResourceLiveTile& Live = LiveTiles.Add(Tile);
	for (const FQRResourceSlot& S : Slots)
	{
		if (AQRHarvestableBase* Node = SpawnSlot(Tile, S, Now))
		{
			Live.Slots.Add(S.Slot);
			Live.Nodes.Add(Node);
		}
	}
}

void AQRResourceStreamer::UnloadTile(const FIntPoint& Tile)
{
	FQRResourceLiveTile* Live = LiveTiles.Find(Tile);
	if (!Live) return;
	const double Now = NowGameHours();
	for (int32 i = 0; i < Live->Nodes.Num(); ++i)
	{
		if (AQRHarvestableBase* Node = Live->Nodes[i].Get())
		{
			SyncMemory(FIntVector(Tile.X, Tile.Y, Live->Slots[i]), Node, Now);
			Node->Destroy();
		}
	}
	LiveTiles.Remove(Tile);
}

void AQRResourceStreamer::SyncMemory(const FIntVector& Key, AQRHarvestableBase* Node, double Now)
{
	if (!IsValid(Node)) return;
	const int32 Max = FMath::Max(1, Node->MaxHarvestCharges);
	const double RegrowAt = (Node->RegrowthTimeHours > 0.0f) ? Now + Node->RegrowthTimeHours : QRNeverHours;
	if (Node->bIsDepleted || Node->RemainingCharges <= 0)
	{
		FQRResourceMemory& M = Memory.FindOrAdd(Key);
		// Restart the clock on the pick that emptied it (a partial entry
		// may already carry an earlier refill hour).
		if (M.RegrowAtHour < 0.0 || M.Fraction > 0.0f) M.RegrowAtHour = RegrowAt;
		M.Fraction = 0.0f;
		M.Work = 0;
	}
	else if (Node->RemainingCharges < Max || Node->GetWorkDone() > 0)
	{
		// Partly picked or half chopped: whole again one regrowth period
		// after the last pick or stroke, so a bush picked once doesn't stay
		// short forever.
		FQRResourceMemory& M = Memory.FindOrAdd(Key);
		const float NewFraction = static_cast<float>(Node->RemainingCharges) / Max;
		if (M.RegrowAtHour < 0.0 || NewFraction < M.Fraction || Node->GetWorkDone() > M.Work) M.RegrowAtHour = RegrowAt;
		M.Fraction = NewFraction;
		M.Work = Node->GetWorkDone();
	}
	else
	{
		Memory.Remove(Key);
	}
}

void AQRResourceStreamer::SyncAllLive(double Now)
{
	for (auto& Pair:ForestNodes)
		if (auto* Node=Pair.Value.Node.Get()) SyncMemory(Pair.Key,Node,Now);
	for (TPair<FIntPoint, FQRResourceLiveTile>& Pair : LiveTiles)
	{
		FQRResourceLiveTile& Live = Pair.Value;
		for (int32 i = 0; i < Live.Nodes.Num(); ++i)
		{
			if (AQRHarvestableBase* Node = Live.Nodes[i].Get())
			{
				SyncMemory(FIntVector(Pair.Key.X, Pair.Key.Y, Live.Slots[i]), Node, Now);
			}
		}
	}
}

void AQRResourceStreamer::TickRegrowth()
{
	const double Now = NowGameHours();
	for (TPair<FIntPoint, FQRResourceLiveTile>& Pair : LiveTiles)
	{
		FQRResourceLiveTile& Live = Pair.Value;
		for (int32 i = 0; i < Live.Nodes.Num(); ++i)
		{
			AQRHarvestableBase* Node = Live.Nodes[i].Get();
			if (!Node) continue;
			const FIntVector Key(Pair.Key.X, Pair.Key.Y, Live.Slots[i]);
			SyncMemory(Key, Node, Now);
			const FQRResourceMemory* M = Memory.Find(Key);   // depleted or partly picked
			if (M && M->RegrowAtHour >= 0.0 && Now >= M->RegrowAtHour)
			{
				Node->ForceRegrow();
				Memory.Remove(Key);
			}
		}
	}
}

void AQRResourceStreamer::ResetAll(bool bForgetDepletion)
{
	if (!bForgetDepletion) SyncAllLive(NowGameHours());
	ClearForestNodes();
	for (TPair<FIntPoint, FQRResourceLiveTile>& Pair : LiveTiles)
	{
		for (const TWeakObjectPtr<AQRHarvestableBase>& Weak : Pair.Value.Nodes)
		{
			if (AQRHarvestableBase* Node = Weak.Get()) Node->Destroy();
		}
	}
	LiveTiles.Reset();
	PendingTiles.Reset();
	CenterTile = QRNoTile;   // next Tick rebuilds the ring
	if (bForgetDepletion) Memory.Reset();
}

void AQRResourceStreamer::CaptureChunkDeltas(TArray<FQRChunkDelta>& Out)
{
	const double Now = NowGameHours();
	SyncAllLive(Now);

	TMap<FIntPoint, int32> TileToDelta;
	for (auto It = Memory.CreateIterator(); It; ++It)
	{
		const FQRResourceMemory& M = It->Value;
		// Expired: it would regrow on the next spawn anyway.
		if (M.RegrowAtHour >= 0.0 && Now >= M.RegrowAtHour)
		{
			It.RemoveCurrent();
			continue;
		}
		const FIntVector& Key = It->Key;
		const FIntPoint Tile(Key.X, Key.Y);
		int32* Idx = TileToDelta.Find(Tile);
		if (!Idx)
		{
			FQRChunkDelta& D = Out.AddDefaulted_GetRef();
			D.ChunkCoord = FIntVector(Key.X, Key.Y, 0);
			Idx = &TileToDelta.Add(Tile, Out.Num() - 1);
		}
		FQRHarvestNodeSaveData& N = Out[*Idx].HarvestNodes.AddDefaulted_GetRef();
		N.NodeGuid = FGuid(static_cast<uint32>(Key.X), static_cast<uint32>(Key.Y),
			static_cast<uint32>(Key.Z), QRResourceGuidTag);
		N.RemainingYield = M.Fraction;
		N.Work = M.Work;
		// Hours LEFT (not an absolute hour) so a clock change can't strand it.
		N.RegrowthTimeHours = (M.RegrowAtHour >= 0.0) ? static_cast<float>(M.RegrowAtHour - Now) : 0.0f;
	}
}

void AQRResourceStreamer::ApplyChunkDeltas(const TArray<FQRChunkDelta>& In)
{
	ResetAll(/*bForgetDepletion=*/true);
	const double Now = NowGameHours();
	int32 Applied = 0;
	for (const FQRChunkDelta& D : In)
	{
		for (const FQRHarvestNodeSaveData& N : D.HarvestNodes)
		{
			if (N.NodeGuid.D != QRResourceGuidTag) continue;   // someone else's entry
			const FIntVector Key(static_cast<int32>(N.NodeGuid.A), static_cast<int32>(N.NodeGuid.B),
				static_cast<int32>(N.NodeGuid.C));
			FQRResourceMemory& M = Memory.FindOrAdd(Key);
			M.Fraction = FMath::Clamp(N.RemainingYield, 0.0f, 1.0f);
			M.Work = FMath::Max(0, N.Work);
			// Partial entries carry a refill hour too; an old partial entry
			// with none gets one on its first sync after it respawns.
			M.RegrowAtHour = (M.Fraction <= 0.0f || N.RegrowthTimeHours > 0.0f)
				? Now + FMath::Max(0.0f, N.RegrowthTimeHours) : -1.0;
			++Applied;
		}
	}
	UE_LOG(LogTemp, Log, TEXT("[QRResourceStreamer] restored %d harvested node(s)"), Applied);
}
