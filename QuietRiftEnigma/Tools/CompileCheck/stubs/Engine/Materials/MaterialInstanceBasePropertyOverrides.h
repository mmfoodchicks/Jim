#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "Engine/EngineTypes.h"
struct FMaterialInstanceBasePropertyOverrides
{
	UE_STUB_STRUCT(FMaterialInstanceBasePropertyOverrides)
	FMaterialInstanceBasePropertyOverrides(); bool operator==(const FMaterialInstanceBasePropertyOverrides& Other) const; bool operator!=(const FMaterialInstanceBasePropertyOverrides& Other) const;
	UPROPERTY() uint8 bOverride_OpacityMaskClipValue:1; UPROPERTY() uint8 bOverride_BlendMode:1; UPROPERTY() uint8 bOverride_ShadingModel:1; UPROPERTY() uint8 bOverride_DitheredLODTransition:1; UPROPERTY() uint8 bOverride_CastDynamicShadowAsMasked:1; UPROPERTY() uint8 bOverride_TwoSided:1; UPROPERTY() uint8 TwoSided:1; UPROPERTY() uint8 DitheredLODTransition:1; UPROPERTY() uint8 bCastDynamicShadowAsMasked:1; UPROPERTY() TEnumAsByte<EBlendMode> BlendMode; UPROPERTY() TEnumAsByte<EMaterialShadingModel> ShadingModel; UPROPERTY() float OpacityMaskClipValue;
};
