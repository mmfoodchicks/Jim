#pragma once
#include "CoreMinimal.h"
#include "UObject/WeakObjectPtr.h"
#include "Engine/EngineTypes.h"
#include "CollisionQueryParams.h"
#include "CollisionShape.h"
#include "Engine/HitResult.h"
class UWorld; struct FOverlapResult; struct FTraceDatum; struct FOverlapDatum;
struct FTraceHandle { union { uint64 _Handle; struct { uint32 FrameNumber; uint32 Index; } _Data; }; bool bTransactional; FTraceHandle(); FTraceHandle(uint32 InFrameNumber, uint32 InIndex, bool bInTransactional = false); friend uint32 GetTypeHash(const FTraceHandle& Handle); bool operator==(FTraceHandle const& Other) const; bool operator!=(FTraceHandle const& Other) const; bool IsValid() const; void Invalidate(); bool IsTransactional() const; };
enum class EAsyncTraceType { Test, Single, Multi };
DECLARE_DELEGATE_TwoParams(FTraceDelegate, const FTraceHandle&, FTraceDatum&)
DECLARE_DELEGATE_TwoParams(FOverlapDelegate, const FTraceHandle&, FOverlapDatum&)
struct FBaseTraceDatum { TWeakObjectPtr<UWorld> PhysWorld; FCollisionShape CollisionShape; struct FCollisionQueryParams CollisionParams; ECollisionChannel TraceChannel; uint32 UserData; FBaseTraceDatum(); };
struct FTraceDatum : public FBaseTraceDatum { FVector Start; FVector End; FQuat Rot; FTraceDelegate Delegate; TArray<struct FHitResult> OutHits; EAsyncTraceType TraceType; FTraceDatum(); };
struct FOverlapDatum : public FBaseTraceDatum { FVector Pos; FQuat Rot; FOverlapDelegate Delegate; TArray<struct FOverlapResult> OutOverlaps; FOverlapDatum(); ~FOverlapDatum(); };
extern const FName NAME_DefaultComponentTraceTag_Stub;
