#pragma once
#include "CoreMinimal.h"
#include "Engine/EngineTypes.h"
class FPrimitiveSceneProxy; class FSceneInterface; class FPrimitiveSceneInfo;
enum class EShadowCacheInvalidationBehavior : uint8 { Auto, Always, Rigid, Static };
struct FCustomPrimitiveData { UE_STUB_STRUCT(FCustomPrimitiveData) static constexpr int32 NumCustomPrimitiveDataFloat4s = 9; static constexpr int32 NumCustomPrimitiveDataFloats = NumCustomPrimitiveDataFloat4s * 4; bool operator==(const FCustomPrimitiveData& Other) const; UPROPERTY() TArray<float> Data; };
class FPrimitiveComponentId { public: FPrimitiveComponentId(); bool IsValid() const; uint32 PrimIDValue; bool operator==(FPrimitiveComponentId OtherId) const; };
