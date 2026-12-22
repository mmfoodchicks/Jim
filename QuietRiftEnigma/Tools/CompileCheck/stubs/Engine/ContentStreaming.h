#pragma once
#include "CoreMinimal.h"
enum class EStreamableRenderAssetType : uint8;
class AActor; class APlayerController; class UPrimitiveComponent; class UStreamableRenderAsset; class UTexture2D; class UWorld; class ULevel; class UTexture; class FSoundWaveProxy; class USkeletalMesh; class UStaticMesh; class UTextureCube; class UTexture2DArray; struct IAudioStreamingManager; struct IRenderAssetStreamingManager; struct FStreamingRenderAssetPrimitiveInfo; 
struct FStreamingViewInfo; struct IRenderAssetStreamingManager;
struct IStreamingManager
{
	IStreamingManager(); virtual ~IStreamingManager(); static struct FStreamingManagerCollection& Get(); static void Shutdown(); static bool HasShutdown();
	void AddLevel(ULevel* Level);
	void AddViewInformation(const FVector& ViewOrigin, float ScreenSize, float FOVScreenSize, float BoostFactor, bool bOverrideLocation, float Duration, TWeakObjectPtr<AActor> InActorToBoost, TWeakObjectPtr<UWorld> InWorld);
	void AddViewLocation(const FVector& Location, float BoostFactor, bool bOverrideLocation, float Duration); int32 BlockTillAllRequestsFinished(float TimeLimit, bool bLogResults); void CancelForcedResources();
	virtual bool Exec(UWorld* InWorld, const TCHAR* Cmd, FOutputDevice& Ar); int32 GetNumViews() const; virtual int32 GetNumWantingResources() const; virtual int32 GetNumWantingResourcesID() const;
	const FStreamingViewInfo& GetViewInformation(int32 ViewIndex) const; virtual void NotifyActorDestroyed(AActor* Actor); void NotifyLevelChange(); void NotifyLevelOffset(ULevel* Level, const FVector& Offset);
	virtual void NotifyPrimitiveDetached(const UPrimitiveComponent* Primitive); virtual void NotifyPrimitiveUpdated(const UPrimitiveComponent* Primitive);
	virtual void NotifyPrimitiveUpdated_Concurrent(const UPrimitiveComponent* Primitive); virtual void OnAudioStreamingParamsChanged(); virtual void PropagateLightingScenarioChange(); void RemoveLevel(ULevel* Level);
	void SetDisregardWorldResourcesForFrames(int32 NumFrames); virtual int32 StreamAllResources(float TimeLimit); virtual void Tick(float DeltaTime, bool bProcessEverything);
	void UpdateResourceStreaming(float DeltaTime, bool bProcessEverything);
};
struct FStreamingManagerCollection : public IStreamingManager
{
	FStreamingManagerCollection();
	void AddStreamingManager(IStreamingManager* StreamingManager); void DisableResourceStreaming(); void EnableResourceStreaming(); IAudioStreamingManager& GetAudioStreamingManager() const;
	IRenderAssetStreamingManager& GetRenderAssetStreamingManager() const; IRenderAssetStreamingManager& GetTextureStreamingManager() const; bool IsRenderAssetStreamingEnabled(EStreamableRenderAssetType FilteredAssetType) const;
	bool IsStreamingEnabled() const; bool IsTextureStreamingEnabled() const; void RemoveStreamingManager(IStreamingManager* StreamingManager); void SetNumIterationsForNextFrame(int32 NumIterations);
	virtual void AddLevel(ULevel* Level); virtual int32 BlockTillAllRequestsFinished(float TimeLimit, bool bLogResults); virtual void CancelForcedResources(); virtual bool Exec(UWorld* InWorld, const TCHAR* Cmd, FOutputDevice& Ar);
	virtual int32 GetNumWantingResources() const; virtual int32 GetNumWantingResourcesID() const; virtual void NotifyActorDestroyed(AActor* Actor); virtual void NotifyLevelChange();
	virtual void NotifyLevelOffset(ULevel* Level, const FVector& Offset); virtual void NotifyPrimitiveDetached(const UPrimitiveComponent* Primitive); virtual void NotifyPrimitiveUpdated(const UPrimitiveComponent* Primitive);
	virtual void NotifyPrimitiveUpdated_Concurrent(const UPrimitiveComponent* Primitive); virtual void OnAudioStreamingParamsChanged(); virtual void PropagateLightingScenarioChange(); virtual void RemoveLevel(ULevel* Level);
	virtual void SetDisregardWorldResourcesForFrames(int32 NumFrames); virtual int32 StreamAllResources(float TimeLimit); virtual void Tick(float DeltaTime, bool bProcessEverything);
	virtual void UpdateResourceStreaming(float DeltaTime, bool bProcessEverything);
};
