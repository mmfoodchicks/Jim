#pragma once
#include "GameplayTagContainer.h"
#include "UObject/Interface.h"
class UGameplayTagAssetInterface : public UInterface { UE_STUB_CLASS(UGameplayTagAssetInterface, UInterface) UGameplayTagAssetInterface(const FObjectInitializer& O = FObjectInitializer::Get()); }; class IGameplayTagAssetInterface { UE_STUB_INTERFACE(GameplayTagAssetInterface) virtual void GetOwnedGameplayTags(FGameplayTagContainer& TagContainer) const = 0; };
