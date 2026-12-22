#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "Misc/Guid.h"
#include "BoneIndices.h"
#include "Animation/AnimLinkableElement.h"
#include "Animation/AnimEnums.h"
#include "UObject/ObjectPtr.h"
class UAnimNotify; class UAnimNotifyState; class UMirrorDataTable; class UAnimSequence;
namespace EAnimEventTriggerOffsets { enum Type : int { OffsetBefore, OffsetAfter, NoOffset }; }
namespace EMontageNotifyTickType { enum Type : int { Queued, BranchingPoint }; }
namespace ENotifyFilterType { enum Type : int { NoFiltering, LOD }; }
struct FAnimNotifyEvent : public FAnimLinkableElement
{
	UE_STUB_STRUCT(FAnimNotifyEvent)
	FAnimNotifyEvent(); virtual ~FAnimNotifyEvent(); bool operator==(const FAnimNotifyEvent& Other) const; bool operator<(const FAnimNotifyEvent& Other) const;
	UPROPERTY() bool bCanBeFilteredViaRequest; UPROPERTY() bool bConvertedFromBranchingPoint; UPROPERTY() bool bTriggerOnDedicatedServer; UPROPERTY() bool bTriggerOnFollower; UPROPERTY() float Duration;
	UPROPERTY() FAnimLinkableElement EndLink; UPROPERTY() float EndTriggerTimeOffset; UPROPERTY() FGuid Guid; UPROPERTY() TEnumAsByte<EMontageNotifyTickType::Type> MontageTickType; UPROPERTY() TObjectPtr<class UAnimNotify> Notify;
	UPROPERTY() FColor NotifyColor; UPROPERTY() int32 NotifyFilterLOD; UPROPERTY() TEnumAsByte<ENotifyFilterType::Type> NotifyFilterType; UPROPERTY() FName NotifyName; UPROPERTY() TObjectPtr<class UAnimNotifyState> NotifyStateClass;
	UPROPERTY() float NotifyTriggerChance; UPROPERTY() int32 TrackIndex; UPROPERTY() float TriggerTimeOffset; UPROPERTY() float TriggerWeightThreshold;
	UPROPERTY() UE_DEPRECATED(5.0, "DisplayTime_DEPRECATED") float DisplayTime_DEPRECATED;
	float GetDuration() const; float GetEndTriggerTime() const; FName GetNotifyEventName() const; FName GetNotifyEventName(const UMirrorDataTable* MirrorDataTable) const; float GetTriggerTime() const; bool IsBlueprintNotify() const;
	bool IsBranchingPoint() const; void PostSerialize(const FArchive& Ar); void RefreshEndTriggerOffset(EAnimEventTriggerOffsets::Type PredictedOffsetType); void RefreshTriggerOffset(EAnimEventTriggerOffsets::Type PredictedOffsetType);
	bool Serialize(FArchive& Ar); void SetDuration(float NewDuration); virtual void SetTime(float NewTime, EAnimLinkMethod::Type ReferenceFrame);
protected:
	FName CachedNotifyEventBaseName; FName CachedNotifyEventName;
};
struct FAnimSyncMarker { UE_STUB_STRUCT(FAnimSyncMarker) UPROPERTY() FName MarkerName; UPROPERTY() float Time; FAnimSyncMarker(); bool operator<(const FAnimSyncMarker& Other) const; };
struct FAnimNotifyTrack { UE_STUB_STRUCT(FAnimNotifyTrack) UPROPERTY() FName TrackName; UPROPERTY() FLinearColor TrackColor; TArray<FAnimNotifyEvent*> Notifies; TArray<FAnimSyncMarker*> SyncMarkers; FAnimNotifyTrack(); FAnimNotifyTrack(FName InTrackName, FLinearColor InTrackColor); };
enum EAdditiveAnimationType : int { AAT_None, AAT_LocalSpaceBase, AAT_RotationOffsetMeshSpace, AAT_MAX };
enum class EAnimInterpolationType : uint8 { Linear, Step };
enum ETypeAdvanceAnim : int { ETAA_Default, ETAA_Finished, ETAA_Looped };
struct FPassedMarker { FName PassedMarkerName; float DeltaTimeWhenPassed; };
struct FMarkerPair { int32 MarkerIndex; float TimeToMarker; FMarkerPair(); FMarkerPair(int32 InMarkerIndex, float InTimeToMarker); void Reset(); };
struct FMarkerTickRecord { FMarkerPair PreviousMarker; FMarkerPair NextMarker; bool IsValid(bool bLooping) const; void Reset(); FString ToString() const; };
