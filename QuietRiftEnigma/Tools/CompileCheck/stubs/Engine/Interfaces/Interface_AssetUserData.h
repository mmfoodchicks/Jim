#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "UObject/Interface.h"
#include "Templates/SubclassOf.h"
#include "Engine/AssetUserData.h"
class UInterface_AssetUserData : public UInterface { UE_STUB_CLASS(UInterface_AssetUserData, UInterface) UInterface_AssetUserData(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get()); };
class IInterface_AssetUserData
{
	UE_STUB_INTERFACE(Interface_AssetUserData) virtual void AddAssetUserData(UAssetUserData* InUserData); virtual void RemoveUserDataOfClass(TSubclassOf<UAssetUserData> InUserDataClass); virtual UAssetUserData* GetAssetUserDataOfClass(TSubclassOf<UAssetUserData> InUserDataClass); virtual const TArray<UAssetUserData*>* GetAssetUserDataArray() const; template<typename T> T* GetAssetUserData(); template<typename T> T* GetAssetUserDataChecked();
};
