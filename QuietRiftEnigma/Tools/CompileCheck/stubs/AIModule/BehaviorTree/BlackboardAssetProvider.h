#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "UObject/Interface.h"
class UBlackboardData;
class UBlackboardAssetProvider : public UInterface { UE_STUB_CLASS(UBlackboardAssetProvider, UInterface) UBlackboardAssetProvider(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get()); };
class IBlackboardAssetProvider
{
	UE_STUB_INTERFACE(BlackboardAssetProvider)
	DECLARE_MULTICAST_DELEGATE_TwoParams(FBlackboardOwnerChanged, UObject*, UBlackboardData*); static FBlackboardOwnerChanged OnBlackboardOwnerChanged; virtual UBlackboardData* GetBlackboardAsset() const;
};
