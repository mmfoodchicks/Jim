#include "QRItemDefinition.h"
#include "Engine/AssetManager.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "AssetRegistry/IAssetRegistry.h"
#include "HAL/PlatformTime.h"

namespace QRItemLookup
{
	// ItemId (== asset name by seeding convention) -> object path. Plain
	// soft paths, so holding them statically is GC-safe.
	static TMap<FName, FSoftObjectPath> GPathById;
	static double GLastScanSeconds = -1.0;
	static bool   GScanComplete    = false;

	static void Rescan()
	{
		IAssetRegistry& Registry =
			FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry")).Get();
		TArray<FAssetData> Assets;
		Registry.GetAssetsByClass(UQRItemDefinition::StaticClass()->GetClassPathName(),
			Assets, /*bSearchSubClasses*/ true);
		GPathById.Reset();
		for (const FAssetData& Asset : Assets)
		{
			GPathById.Add(Asset.AssetName, Asset.ToSoftObjectPath());
		}
		GLastScanSeconds = FPlatformTime::Seconds();
		GScanComplete    = !Registry.IsLoadingAssets();
	}
}

UQRItemDefinition* UQRItemDefinition::FindById(FName ItemId)
{
	if (ItemId.IsNone()) return nullptr;

	// 1. Asset Manager: already-loaded primary asset, then its known path.
	UAssetManager* AM = UAssetManager::GetIfInitialized();
	const FPrimaryAssetId AssetId(TEXT("QRItem"), ItemId);
	if (AM)
	{
		if (UQRItemDefinition* Loaded = Cast<UQRItemDefinition>(AM->GetPrimaryAssetObject(AssetId)))
		{
			return Loaded;
		}
	}

	// 2. Asset-registry index.
	using namespace QRItemLookup;
	const double Now = FPlatformTime::Seconds();
	if (GLastScanSeconds < 0.0 || (!GScanComplete && Now - GLastScanSeconds > 1.0))
	{
		Rescan();
	}
	const FSoftObjectPath* Path = GPathById.Find(ItemId);
	if (!Path && Now - GLastScanSeconds > 60.0)
	{
		Rescan();
		Path = GPathById.Find(ItemId);
	}
	if (Path)
	{
		if (UQRItemDefinition* Def = Cast<UQRItemDefinition>(Path->TryLoad()))
		{
			return Def;
		}
	}

	if (AM)
	{
		const FSoftObjectPath AMPath = AM->GetPrimaryAssetPath(AssetId);
		if (AMPath.IsValid())
		{
			if (UQRItemDefinition* Def = Cast<UQRItemDefinition>(AMPath.TryLoad()))
			{
				return Def;
			}
		}
	}

	// 3. Legacy root-folder layout.
	const FString RootPath = FString::Printf(
		TEXT("/Game/QuietRift/Data/Items/%s.%s"), *ItemId.ToString(), *ItemId.ToString());
	return LoadObject<UQRItemDefinition>(nullptr, *RootPath, nullptr, LOAD_NoWarn | LOAD_Quiet);
}
