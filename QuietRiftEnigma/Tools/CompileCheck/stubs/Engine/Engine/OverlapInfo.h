#pragma once
#include "Engine/HitResult.h"
struct FOverlapInfo { UE_STUB_STRUCT(FOverlapInfo) FOverlapInfo(); explicit FOverlapInfo(const FHitResult& InSweepResult); explicit FOverlapInfo(class UPrimitiveComponent* InComponent, int32 InBodyIndex = INDEX_NONE); int32 GetBodyIndex() const; UPROPERTY() bool bFromSweep; UPROPERTY() FHitResult OverlapInfo; };
