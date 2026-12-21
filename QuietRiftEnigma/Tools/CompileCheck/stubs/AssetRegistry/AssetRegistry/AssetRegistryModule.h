#pragma once
#include "Modules/ModuleManager.h"
#include "AssetRegistry/IAssetRegistry.h"
#include "AssetRegistry/AssetData.h"
namespace AssetRegistryConstants { const FName ModuleName("AssetRegistry"); }
class FAssetRegistryModule : public IModuleInterface { public: virtual IAssetRegistry& Get() const; static IAssetRegistry& GetRegistry(); static void AssetCreated(UObject* NewAsset); static void AssetDeleted(UObject* DeletedAsset); };
