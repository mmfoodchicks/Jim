#pragma once
#include "CoreMinimal.h"
#include "Materials/MaterialParameters.h"
class UTexture; class UTextureCollection; class UFont; class UCurveLinearColor; class UCurveLinearColorAtlas; class URuntimeVirtualTexture; class USparseVolumeTexture; class UMaterialParameterCollection;
enum class EMaterialParameterType : uint8 { Scalar = 0u, Vector, DoubleVector, Texture, TextureCollection, ParameterCollection, Font, RuntimeVirtualTexture, SparseVolumeTexture, StaticSwitch, NumRuntime, StaticComponentMask = NumRuntime, Num, None = 0xff };
struct FMaterialParameterValue; struct FMaterialParameterMetadata;
