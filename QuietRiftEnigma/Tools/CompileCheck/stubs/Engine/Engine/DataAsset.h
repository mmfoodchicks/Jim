#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "UObject/Object.h"
#include "Templates/SubclassOf.h"
#include "AssetRegistry/AssetData.h"
class UDataAsset : public UObject
{
	UE_STUB_CLASS(UDataAsset, UObject) UDataAsset(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
private:
	UPROPERTY() TSubclassOf<UDataAsset> NativeClass;
};
class UPrimaryDataAsset : public UDataAsset
{
	UE_STUB_CLASS(UPrimaryDataAsset, UDataAsset) UPrimaryDataAsset(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get()); virtual FPrimaryAssetId GetPrimaryAssetId() const override; virtual void PostLoad() override;
#if WITH_EDITORONLY_DATA
	virtual void UpdateAssetBundleData(); virtual void PreSave(FObjectPreSaveContext ObjectSaveContext) override;
#endif
};
