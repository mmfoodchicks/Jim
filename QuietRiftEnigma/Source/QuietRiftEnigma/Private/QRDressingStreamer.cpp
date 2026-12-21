#include "QRDressingStreamer.h"
#include "QRTileRings.h"
#include "QRBiomeProfile.h"
#include "Engine/StreamableManager.h"
#include "Engine/AssetManager.h"
#include "GameFramework/PlayerController.h"
#include "QRProceduralScatterActor.h"
#include "QRWorldGenSubsystem.h"
#include "QRBootLog.h"
#include "QRGameMode.h"
#include "Components/BoxComponent.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"


AQRDressingStreamer::AQRDressingStreamer()
{
	// Per-frame tick is fine: the hot path is one FIntPoint compare;
	// actual generation is metered by TileGenInterval.
	PrimaryActorTick.bCanEverTick = true;
}


void AQRDressingStreamer::BeginPlay()
{
	Super::BeginPlay();
	if (UQRWorldGenSubsystem* Sub = GetWorld() ? GetWorld()->GetSubsystem<UQRWorldGenSubsystem>() : nullptr)
	{
		Sub->OnWorldGenComplete.AddDynamic(this, &AQRDressingStreamer::HandleWorldGenComplete);
	}
	PreloadPalettes();
}


void AQRDressingStreamer::PreloadPalettes()
{
	// Tiles resolve their meshes with LoadSynchronous as they place them.
	// Asking for every palette entry up front (async) turns that into a
	// lookup: without it the first tile of each biome hitched mid-walk.
	if (PalettePreload.IsValid()) return;
	TArray<FSoftObjectPath> Paths;
	for (const TPair<FName, TObjectPtr<UQRBiomeProfile>>& Pair : BiomeProfileMap)
	{
		const UQRBiomeProfile* Profile = Pair.Value.Get();
		if (!Profile) continue;
		for (const FQRScatterEntry& Entry : Profile->Palette)
		{
			if (!Entry.Mesh.IsNull() && !Entry.Mesh.Get()) Paths.AddUnique(Entry.Mesh.ToSoftObjectPath());
			if (!Entry.ActorClass.IsNull() && !Entry.ActorClass.Get()) Paths.AddUnique(Entry.ActorClass.ToSoftObjectPath());
		}
	}
	if (Paths.Num() == 0) return;
	// The handle keeps the assets in memory for as long as this streamer lives.
	PalettePreload = UAssetManager::GetStreamableManager().RequestAsyncLoad(Paths, FStreamableDelegate());
}


void AQRDressingStreamer::HandleWorldGenComplete()
{
	// Follow the regenerated world's seed so per-tile scatter varies
	// with it too (the biomes already come from the subsystem).
	if (UWorld* W = GetWorld())
	{
		if (UQRWorldGenSubsystem* Sub = W->GetSubsystem<UQRWorldGenSubsystem>())
		{
			if (Sub->bGenerated) WorldSeed = Sub->WorldSeed;
		}
	}
	DestroyAllTiles();
	// Sentinel: the next Tick rebuilds the ring around the player.
	CenterTile = FIntPoint(TNumericLimits<int32>::Min(), TNumericLimits<int32>::Min());
}


void AQRDressingStreamer::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	// Behind the loading screen the server's world build drives this
	// streamer (PrimeAround + GenerateNextPendingTile). Clients have no
	// auth GameMode and keep streaming.
	if (const AQRGameMode* BuildGM = GetWorld() ? GetWorld()->GetAuthGameMode<AQRGameMode>() : nullptr)
	{
		if (BuildGM->IsWorldBuildActive()) return;
	}

	// The server dresses round every player: scatter has collision, so a
	// guest must not walk through rocks the server never built. A client
	// dresses round its own player only (QRTileRings.h has the rules).
	TArray<FVector> Viewers;
	if (HasAuthority())
	{
		for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
		{
			const APlayerController* PC = It->Get();
			if (const APawn* Body = PC ? PC->GetPawn() : nullptr) Viewers.Add(Body->GetActorLocation());
		}
	}
	else
	{
		// Wait for the server's seed (AQRGameState::OnRep_WorldGenNet):
		// tiles built before it arrives would not match the server's.
		const UQRWorldGenSubsystem* Grid = GetWorld()->GetSubsystem<UQRWorldGenSubsystem>();
		if (!Grid || !Grid->bGenerated) return;
		if (const APawn* Local = UGameplayStatics::GetPlayerPawn(this, 0)) Viewers.Add(Local->GetActorLocation());
	}
	if (Viewers.Num() == 0) return;   // editor world / dedicated lull -- idle cheaply

	TArray<FIntPoint> ViewerTiles;
	for (const FVector& At : Viewers) ViewerTiles.Add(TileAt(At));
	TArray<FIntPoint> NowCenters;
	NowCenters.SetNum(QRTileRings::MaxCenters);
	NowCenters.SetNum(QRTileRings::DistinctCenters(ViewerTiles.GetData(), ViewerTiles.Num(), NowCenters.GetData()));
	// CenterTile doubles as the "rebuild the ring" sentinel.
	if (CenterTile.X == TNumericLimits<int32>::Min() || NowCenters != RingCenters)
	{
		CenterTile = NowCenters[0];
		RefreshRing(NowCenters);
	}

	GenCooldown -= DeltaTime;
	if (GenCooldown <= 0.0f && PendingTiles.Num() > 0)
	{
		GenCooldown = TileGenInterval;
		// The tile's trace window sits at the height of the player it is for.
		const FVector TileCenter((PendingTiles[0].X + 0.5f) * TileSizeCm, (PendingTiles[0].Y + 0.5f) * TileSizeCm, 0.0f);
		FVector Nearest = Viewers[0];
		for (const FVector& At : Viewers)
		{
			if (FVector::DistSquared2D(At, TileCenter) < FVector::DistSquared2D(Nearest, TileCenter)) Nearest = At;
		}
		GenerateNextPendingTile(Nearest);
	}
}


void AQRDressingStreamer::PrimeAround(const FVector& Center)
{
	const FIntPoint T = TileAt(Center);
	CenterTile = T;
	RefreshRing({ T });
}


bool AQRDressingStreamer::GenerateNextPendingTile(const FVector& RefLoc)
{
	if (PendingTiles.Num() == 0) return false;
	TUniquePtr<FQRBootScope> Boot;
	if (!bBootFirstTileLogged)
	{
		bBootFirstTileLogged = true;
		Boot = MakeUnique<FQRBootScope>(TEXT("DressingStreamer first tile fill"));
	}
	GenerateOnePending(RefLoc);
	return true;
}


int32 AQRDressingStreamer::GetPendingTileCountWithin(int32 RadiusTiles) const
{
	if (CenterTile.X == TNumericLimits<int32>::Min()) return PendingTiles.Num();   // not primed yet
	int32 N = 0;
	for (const FIntPoint& T : PendingTiles)
	{
		const FIntPoint D = T - CenterTile;
		if (FMath::Max(FMath::Abs(D.X), FMath::Abs(D.Y)) <= RadiusTiles) ++N;
	}
	return N;
}


FIntPoint AQRDressingStreamer::TileAt(const FVector& WorldPos) const
{
	return FIntPoint(
		FMath::FloorToInt(WorldPos.X / TileSizeCm),
		FMath::FloorToInt(WorldPos.Y / TileSizeCm));
}


void AQRDressingStreamer::RefreshRing(const TArray<FIntPoint>& Centers)
{
	RingCenters = Centers;
	const FIntPoint* Data = RingCenters.GetData();
	const int32 Num = RingCenters.Num();

	// Stream out everything more than one tile past every player's ring
	// (the spare tile stops a row flickering along a tile edge).
	// ClearGenerated first: HISM components die with the actor but
	// palette-spawned sub-ACTORS (flora nodes etc.) are independent and
	// must be destroyed explicitly or they'd leak behind the player forever.
	for (auto It = LiveTiles.CreateIterator(); It; ++It)
	{
		if (QRTileRings::ShouldDrop(It->Key, Data, Num, RingRadiusTiles))
		{
			if (AQRProceduralScatterActor* Tile = It->Value)
			{
				Tile->ClearGenerated();
				Tile->Destroy();
			}
			It.RemoveCurrent();
		}
	}

	// Queue the gaps, nearest to a player first so the ground under
	// their feet dresses before the horizon does.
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
	PendingTiles.Sort([Data, Num](const FIntPoint& A, const FIntPoint& B)
	{
		const int64 Da = QRTileRings::NearestSq(A, Data, Num);
		const int64 Db = QRTileRings::NearestSq(B, Data, Num);
		if (Da != Db) return Da < Db;
		return A.X != B.X ? A.X < B.X : A.Y < B.Y;
	});
}


void AQRDressingStreamer::GenerateOnePending(const FVector& PlayerLoc)
{
	UWorld* W = GetWorld();
	if (!W || PendingTiles.Num() == 0) return;

	const FIntPoint T = PendingTiles[0];
	PendingTiles.RemoveAt(0);
	if (LiveTiles.Contains(T)) return;

	// Tile box straddles the player's current altitude -- placements
	// trace top-to-bottom of the box, so this window is where ground
	// can be found.
	const FVector Center(
		(T.X + 0.5f) * TileSizeCm,
		(T.Y + 0.5f) * TileSizeCm,
		PlayerLoc.Z);

	const FTransform SpawnXform(FRotator::ZeroRotator, Center);
	AQRProceduralScatterActor* Tile = W->SpawnActorDeferred<AQRProceduralScatterActor>(
		AQRProceduralScatterActor::StaticClass(), SpawnXform, this,
		nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!Tile) return;

	Tile->bAutoGenerateOnBeginPlay = false;   // we call Generate() ourselves
	Tile->bUseWorldGenSubsystem    = true;
	Tile->BiomeProfileMap          = BiomeProfileMap;
	Tile->TargetCount              = InstancesPerTile;
	Tile->CullStartDistance        = CullStartDistance;
	Tile->CullEndDistance          = CullEndDistance;

	// Same shape as qr_world_dressing's per-tile formula: a pure
	// function of the tile coordinate + world seed, so leaving and
	// returning rebuilds the identical dressing.
	const int64 Mixed = (static_cast<int64>(T.X) * 7919)
	                  ^ (static_cast<int64>(T.Y) * 6151)
	                  ^ static_cast<int64>(WorldSeed);
	Tile->Seed = static_cast<int32>(Mixed & 0x7FFFFFFF);

	Tile->FinishSpawning(SpawnXform);

	if (Tile->Bounds)
	{
		Tile->Bounds->SetBoxExtent(
			FVector(TileSizeCm * 0.5f, TileSizeCm * 0.5f, TileHalfHeightCm));
	}
	Tile->Generate();

	LiveTiles.Add(T, Tile);
}


void AQRDressingStreamer::DestroyAllTiles()
{
	for (TPair<FIntPoint, TObjectPtr<AQRProceduralScatterActor>>& Pair : LiveTiles)
	{
		if (AQRProceduralScatterActor* Tile = Pair.Value)
		{
			Tile->ClearGenerated();
			Tile->Destroy();
		}
	}
	LiveTiles.Empty();
	PendingTiles.Reset();
}


void AQRDressingStreamer::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	DestroyAllTiles();
	PalettePreload.Reset();
	Super::EndPlay(EndPlayReason);
}
