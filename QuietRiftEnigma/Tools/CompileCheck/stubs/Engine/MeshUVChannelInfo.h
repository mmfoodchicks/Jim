#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
struct FMeshUVChannelInfo { UE_STUB_STRUCT(FMeshUVChannelInfo) UPROPERTY() bool bInitialized; UPROPERTY() bool bOverrideDensities; UPROPERTY() float LocalUVDensities[4]; FMeshUVChannelInfo(); FMeshUVChannelInfo(ENoInit); FMeshUVChannelInfo(float DefaultDensity); bool IsInitialized() const; };
