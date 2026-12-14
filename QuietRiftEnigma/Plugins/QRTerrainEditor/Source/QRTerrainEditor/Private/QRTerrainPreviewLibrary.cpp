#include "QRTerrainPreviewLibrary.h"

#include "Editor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/FileManager.h"
#include "Landscape.h"
#include "LandscapeComponent.h"
#include "LandscapeProxy.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Modules/ModuleManager.h"
#include "ScopedTransaction.h"

IMPLEMENT_MODULE(FDefaultModuleImpl, QRTerrainEditor)

DEFINE_LOG_CATEGORY_STATIC(LogQRTerrainPreview, Log, All);

AActor* UQRTerrainPreviewLibrary::ImportPreview(const FString& FilePath, int32 Resolution,
	FVector CornerCm, double QuadCm, const FString& Label)
{
	if (!IsInGameThread() || !GEditor || GEditor->PlayWorld) return nullptr;
	UWorld* World = GEditor->GetEditorWorldContext().World();
	if (!World || World->WorldType != EWorldType::Editor || World->GetWorldPartition()
		|| World->GetCurrentLevel() != World->PersistentLevel)
	{
		UE_LOG(LogQRTerrainPreview, Error, TEXT("Use a non-partitioned preview map with the persistent level active."));
		return nullptr;
	}
	for (TActorIterator<ALandscapeProxy> It(World); It; ++It)
	{
		UE_LOG(LogQRTerrainPreview, Error, TEXT("Existing Landscape found. Import declined."));
		return nullptr;
	}

	// Exactly the three tested 2x2-section layouts. Validate all input
	// before starting the transaction or adding anything to the level.
	if ((Resolution != 505 && Resolution != 1009 && Resolution != 2017)
		|| CornerCm.ContainsNaN() || CornerCm.Z != 0.0 || !FMath::IsFinite(QuadCm)
		|| QuadCm <= 0.0 || QuadCm > 3200.0
		|| FMath::Abs(CornerCm.X) > 12800000.0 || FMath::Abs(CornerCm.Y) > 12800000.0)
	{
		UE_LOG(LogQRTerrainPreview, Error, TEXT("Unsupported preview dimensions or location."));
		return nullptr;
	}
	const FString Root = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("QRWorldGen"));
	const FString Path = FPaths::ConvertRelativePathToFull(FilePath);
	const int32 Samples = Resolution * Resolution;
	const int32 Bytes = Samples * 2;
	TArray<uint8> Raw;
	if (!FPaths::IsUnderDirectory(Path, Root) || FPaths::GetCleanFilename(Path) != TEXT("Heightmap.r16")
		|| IFileManager::Get().FileSize(*Path) != Bytes
		|| !FFileHelper::LoadFileToArray(Raw, *Path) || Raw.Num() != Bytes)
	{
		UE_LOG(LogQRTerrainPreview, Error, TEXT("Invalid QRWorldGen heightmap: %s"), *Path);
		return nullptr;
	}

	// Both maps describe the base import. Their empty key is separate
	// from the new Landscape's identity. Keep paint data for the later
	// layer-blend pass, once the material and LayerInfo assets exist.
	TMap<FGuid, TArray<uint16>> Heights;
	TArray<uint16>& Values = Heights.Add(FGuid());
	Values.SetNumUninitialized(Samples);
	for (int32 I = 0; I < Samples; ++I)
	{
		Values[I] = static_cast<uint16>(Raw[2 * I] | (Raw[2 * I + 1] << 8));
	}
	TMap<FGuid, TArray<FLandscapeImportLayerInfo>> Paint;
	Paint.Add(FGuid());

	const FScopedTransaction Transaction(NSLOCTEXT("QRTerrain", "ImportPreview", "Import Quiet Rift terrain preview"));
	FActorSpawnParameters Params;
	Params.ObjectFlags |= RF_Transactional;
	ALandscape* Terrain = World->SpawnActor<ALandscape>(CornerCm, FRotator::ZeroRotator, Params);
	if (!Terrain) return nullptr;
	Terrain->Modify();
	Terrain->SetActorLabel(Label);
	Terrain->SetActorScale3D(FVector(QuadCm, QuadCm, 100.0));
	Terrain->Import(FGuid::NewGuid(), 0, 0, Resolution - 1, Resolution - 1,
		2, 63, Heights, *Path, Paint, ELandscapeImportAlphamapType::Additive,
		TArrayView<const FLandscapeLayer>());
	Terrain->RegisterAllComponents();
	Terrain->PostEditChange();

	TArray<ULandscapeComponent*> Components;
	Terrain->GetComponents(Components);
	const int32 Side = (Resolution - 1) / 126;
	if (Components.Num() != Side * Side)
	{
		UE_LOG(LogQRTerrainPreview, Error, TEXT("Expected %d components, got %d. Removing incomplete preview."),
			Side * Side, Components.Num());
		World->EditorDestroyActor(Terrain, true);
		return nullptr;
	}
	GEditor->RedrawLevelEditingViewports();
	UE_LOG(LogQRTerrainPreview, Display, TEXT("Created %s with %d components. Level remains unsaved."),
		*Label, Components.Num());
	return Terrain;
}
