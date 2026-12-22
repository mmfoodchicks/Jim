#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "UObject/Object.h"
#include "PerQualityLevelProperties.h"
#include "LODStreamingCallback_Stub.h"
class UPrimitiveComponent; class UStreamableRenderAsset; struct FStreamableRenderResourceState;
enum class EStreamableRenderAssetType : uint8 { None, Texture, StaticMesh, SkeletalMesh, NaniteCoarseMesh };
class UStreamableRenderAsset : public UObject
{
	UE_STUB_CLASS(UStreamableRenderAsset, UObject)
	UStreamableRenderAsset(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	UPROPERTY() uint8 bForceMiplevelsToBeResident:1; UPROPERTY() uint8 bGlobalForceMipLevelsToBeResident:1; UPROPERTY() uint8 bHasStreamingUpdatePending:1; UPROPERTY() uint8 bIgnoreStreamingMipBias:1;
	UPROPERTY() uint8 bMarkAsEditorStreamingPool:1; UPROPERTY() uint8 NeverStream:1; UPROPERTY() int32 NumCinematicMipLevels;
	virtual int32 CalcCumulativeLODSize(int32 NumLODs) const; void CancelPendingStreamingRequest(); virtual bool DoesMipDataExist(const int32 MipIndex) const; virtual int32 GetCachedLODBias() const;
	int32 GetCurrentNoRefStreamingLODBias() const; virtual float GetLastRenderTimeForStreaming() const; virtual int32 GetLODGroupForStreaming() const; const FPerQualityLevelInt& GetNoRefStreamingLODBias() const;
	virtual EStreamableRenderAssetType GetRenderAssetType() const; const FStreamableRenderResourceState& GetStreamableResourceState() const; int32 GetStreamingIndex() const;
	bool HasPendingInitOrStreaming(bool bWaitForLODTransition = false) const; virtual void InvalidateLastRenderTimeForStreaming(); bool IsFullyStreamedIn(); bool IsPendingStreamingRequestLocked() const; bool IsStreamable() const;
	void LinkStreaming(); void RegisterMipLevelChangeCallback(UPrimitiveComponent* Component, int32 LODIdx, float TimeoutSecs, bool bOnStreamIn, FLODStreamingCallback&& Callback);
	void RegisterMipLevelChangeCallback(UPrimitiveComponent* Component, float TimeoutStartSecs, FLODStreamingCallback&& CallbackStreamingStart, float TimeoutDoneSecs, FLODStreamingCallback&& CallbackStreamingDone);
	void RemoveAllMipLevelChangeCallbacks(); void RemoveMipLevelChangeCallback(UPrimitiveComponent* Component); bool RenderResourceSupportsStreaming() const;
	UFUNCTION() void SetForceMipLevelsToBeResident(float Seconds, int32 CinematicLODGroupMask = 0); void SetNoRefStreamingLODBias(FPerQualityLevelInt NewValue); virtual bool ShouldMipLevelsBeForcedResident() const;
	virtual bool StreamIn(int32 NewMipCount, bool bHighPrio); virtual bool StreamOut(int32 NewMipCount); void TickMipLevelChangeCallbacks(TArray<UStreamableRenderAsset*>* DeferredTickCBAssets);
	void TickStreaming(bool bSendCompletionEvents, TArray<UStreamableRenderAsset*>* DeferredTickCBAssets); void UnlinkStreaming();
	void WaitForPendingInitOrStreaming(bool bWaitForLODTransition = false, bool bSendCompletionEvents = false); void WaitForStreaming(bool bWaitForLODTransition = false, bool bSendCompletionEvents = false);
protected:
	virtual bool HasPendingLODTransition() const; virtual bool HasPendingRenderResourceInitialization() const;
};
