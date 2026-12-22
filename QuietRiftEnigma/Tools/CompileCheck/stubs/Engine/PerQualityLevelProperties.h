#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
enum class EPerQualityLevels : uint8 { Low, Medium, High, Epic, Cinematic, Num };
struct FPerQualityLevelInt { UE_STUB_STRUCT(FPerQualityLevelInt) UPROPERTY() int32 Default; UPROPERTY() TMap<int32, int32> PerQuality; FPerQualityLevelInt(); FPerQualityLevelInt(int32 InDefaultValue); int32 MaxType() const; FString ToString() const; int32 GetValue(int32 QualityLevel) const; int32 GetDefault() const; };
struct FPerQualityLevelFloat { UE_STUB_STRUCT(FPerQualityLevelFloat) UPROPERTY() float Default; UPROPERTY() TMap<int32, float> PerQuality; FPerQualityLevelFloat(); FPerQualityLevelFloat(float InDefaultValue); float GetValue(int32 QualityLevel) const; float GetDefault() const; };
