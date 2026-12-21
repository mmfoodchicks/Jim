#include "QRWorldGenSeedActor.h"
#include "QRWorldGenSubsystem.h"
#include "QRBootLog.h"
#include "QRGameMode.h"
#include "Engine/World.h"
#include "Engine/Texture2D.h"
#include "Engine/Engine.h"
#include "ImageUtils.h"
#include "Misc/Paths.h"
#include "Misc/FileHelper.h"
#include "HAL/PlatformFileManager.h"

AQRWorldGenSeedActor::AQRWorldGenSeedActor()
{
	PrimaryActorTick.bCanEverTick = false;
}

void AQRWorldGenSeedActor::BeginPlay()
{
	Super::BeginPlay();
	// Skip when something (the GameMode bootstrap) already generated
	// this session: regenerating here, after the world was populated,
	// would leave every spawned POI on a different map.
	const UQRWorldGenSubsystem* Sub = GetWorld() ? GetWorld()->GetSubsystem<UQRWorldGenSubsystem>() : nullptr;
	// A co-op client never generates from the level's own seed: the
	// session seed arrives with the game state (AQRGameState::OnRep_WorldGenNet).
	if (GetNetMode() == NM_Client) return;
	if (bAutoGenerateOnBeginPlay && !(Sub && (Sub->bGenerated || Sub->IsGenerating())))
	{
		// A running loading-screen world build generates incrementally
		// (its WorldGen stage) instead of a one-shot here.
		const AQRGameMode* BuildGM = GetWorld() ? GetWorld()->GetAuthGameMode<AQRGameMode>() : nullptr;
		if (BuildGM && BuildGM->IsWorldBuildActive())
		{
			bAwaitingWorldBuild = true;
			QRBoot::Mark(FString::Printf(TEXT("level seed actor %s: worldgen deferred to the world build"), *GetName()));
			return;
		}
		// Level-placed seed actors BeginPlay before the GameMode does.
		FQRBootScope Boot(FString::Printf(TEXT("level seed actor %s worldgen Generate (%.0f km, %.0f m cells)"),
			*GetName(), WorldMapSizeKm, CellSizeMeters));
		Generate();
	}
}

void AQRWorldGenSeedActor::Generate()
{
	UWorld* W = GetWorld();
	if (!W)
	{
		UE_LOG(LogTemp, Warning, TEXT("[QRWorldGenSeed] no world"));
		return;
	}
	UQRWorldGenSubsystem* Sub = W->GetSubsystem<UQRWorldGenSubsystem>();
	if (!Sub)
	{
		UE_LOG(LogTemp, Warning, TEXT("[QRWorldGenSeed] subsystem not loaded — compile C++"));
		return;
	}
	// Level-actor generation always uses the current worldgen version.
	// AQRGameMode::EnsureWorldBootstrapped regenerates with the saved
	// seed/size/version when a save disagrees.
	Sub->Generate(WorldSeed, WorldMapSizeKm, CellSizeMeters);
}

UQRWorldGenSubsystem* AQRWorldGenSeedActor::GetGeneratedGrid() const
{
	UQRWorldGenSubsystem* Grid = GetWorld() ? GetWorld()->GetSubsystem<UQRWorldGenSubsystem>() : nullptr;
	return Grid && Grid->bGenerated ? Grid : nullptr;
}

void AQRWorldGenSeedActor::ExportMinimap()
{
	UWorld* W = GetWorld();
	if (!W) return;
	UQRWorldGenSubsystem* Sub = W->GetSubsystem<UQRWorldGenSubsystem>();
	if (!Sub || !Sub->bGenerated)
	{
		UE_LOG(LogTemp, Warning, TEXT("[QRWorldGenSeed] Generate() first"));
		return;
	}

	// PNG-encode the raw pixels. Reading them back out of a texture was
	// wrong: the editor path compressed it (BC1, ~W·H/2 bytes) and the
	// W·H·4 memcpy read past the buffer.
	TArray<FColor> Out;
	int32 W2 = 0, H2 = 0;
	if (!Sub->BuildMinimapPixels(MinimapPixelsPerCell, Out, W2, H2))
	{
		UE_LOG(LogTemp, Warning, TEXT("[QRWorldGenSeed] minimap pixel build failed"));
		return;
	}

	// Write as PNG under Saved/QRWorldGen/ for quick inspection. We
	// avoid creating an editor asset so the file can be opened with
	// any image viewer; designer can drag-import to /Game/ if needed.
	const FString Dir = FPaths::ProjectSavedDir() / TEXT("QRWorldGen");
	IPlatformFile& PF = FPlatformFileManager::Get().GetPlatformFile();
	if (!PF.DirectoryExists(*Dir)) PF.CreateDirectoryTree(*Dir);
	const FString FileName = FString::Printf(TEXT("Minimap_seed_%d.png"), Sub->WorldSeed);
	const FString FilePath = Dir / FileName;

	TArray64<uint8> CompressedPng;
	FImageUtils::PNGCompressImageArray(W2, H2, Out, CompressedPng);
	if (FFileHelper::SaveArrayToFile(CompressedPng, *FilePath))
	{
		UE_LOG(LogTemp, Log, TEXT("[QRWorldGenSeed] wrote minimap to %s"), *FilePath);
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("[QRWorldGenSeed] PNG save failed: %s"), *FilePath);
	}
}
