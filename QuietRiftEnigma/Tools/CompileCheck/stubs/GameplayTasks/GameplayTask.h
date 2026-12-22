#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "UObject/Object.h"
#include "UObject/ScriptInterface.h"
#include "Templates/SubclassOf.h"
#include "GameplayTaskOwnerInterface.h"
class UGameplayTaskResource; class UGameplayTasksComponent; class UWorld;
enum class EGameplayTaskState : uint8 { Uninitialized, AwaitingActivation, Paused, Active, Finished };
enum class ETaskResourceOverlapPolicy : uint8 { StartOnTop, StartAtEnd, RequestCancelAndStartOnTop, RequestCancelAndStartAtEnd };
struct FGameplayResourceSet
{
	UE_STUB_STRUCT(FGameplayResourceSet) typedef uint16 FFlagContainer; typedef uint8 FResourceID; enum { MaxResources = sizeof(FFlagContainer) * 8, MaxResourceID = MaxResources - 1, InvalidResourceID = 0xff };
	explicit FGameplayResourceSet(FFlagContainer InFlags = 0); FGameplayResourceSet& AddID(uint8 ResourceID); FGameplayResourceSet& RemoveID(uint8 ResourceID); bool HasID(uint8 ResourceID) const; FGameplayResourceSet& AddSet(FGameplayResourceSet Other); FGameplayResourceSet& RemoveSet(FGameplayResourceSet Other); bool HasAllIDs(FGameplayResourceSet Other) const; bool HasAnyID(FGameplayResourceSet Other) const;
	FGameplayResourceSet GetOverlap(FGameplayResourceSet Other) const; FGameplayResourceSet GetDifference(FGameplayResourceSet Other) const; bool operator==(const FGameplayResourceSet& Other) const; bool operator!=(const FGameplayResourceSet& Other) const; bool IsEmpty() const; void Clear(); FString GetDebugDescription() const; FFlagContainer GetFlags() const; static FGameplayResourceSet AllResources(); static FGameplayResourceSet NoResources();
protected:
	FFlagContainer Flags;
};
class UGameplayTask : public UObject, public IGameplayTaskOwnerInterface
{
	UE_STUB_CLASS(UGameplayTask, UObject)
	UGameplayTask(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	void AddClaimedResourceSet(const TArray<TSubclassOf<UGameplayTaskResource>>& AdditionalResourcesToClaim); void AddClaimedResourceSet(FGameplayResourceSet AdditionalResourcesToClaim); void AddRequiredResourceSet(const TArray<TSubclassOf<UGameplayTaskResource>>& RequiredResourceSet); void AddRequiredResourceSet(FGameplayResourceSet RequiredResourceSet); UFUNCTION() void EndTask(); virtual void ExternalCancel();
	virtual void ExternalConfirm(bool bEndTask); virtual FString GenerateDebugDescription(); AActor* GetAvatarActor() const; UGameplayTask* GetChildTask() const; FGameplayResourceSet GetClaimedResources() const; const FString& GetDebugDescription() const; virtual FString GetDebugString() const; FName GetInstanceName() const; AActor* GetOwnerActor() const; uint8 GetPriority() const;
	FGameplayResourceSet GetRequiredResources() const; ETaskResourceOverlapPolicy GetResourceOverlapPolicy() const; EGameplayTaskState GetState() const; IGameplayTaskOwnerInterface* GetTaskOwner() const; FString GetTaskStateName() const; virtual UWorld* GetWorld() const; bool HasOwnerFinished() const; virtual void InitSimulatedTask(UGameplayTasksComponent& InGameplayTasksComponent); bool IsActive() const;
	bool IsFinished() const; bool IsOwnedByTasksComponent() const; bool IsPausable() const; bool IsPaused() const; bool IsSimulatedTask() const; bool IsSimulating() const; bool IsTickingTask() const; virtual bool IsWaitingOnAvatar() const; virtual bool IsWaitingOnRemotePlayerdata() const; void MarkOwnerFinished(); UFUNCTION() void ReadyForActivation(); bool RequiresPriorityOrResourceManagement(); void TaskOwnerEnded();
	virtual void TickTask(float DeltaTime); virtual bool IsSupportedForNetworking() const override; static IGameplayTaskOwnerInterface* ConvertToTaskOwner(UObject& OwnerObject); static IGameplayTaskOwnerInterface* ConvertToTaskOwner(AActor& OwnerActor); template<class T> static T* NewTask(UObject* WorldContextObject, FName InstanceName = FName());
	template<class T> static T* NewTask(UObject& WorldContextObject, FName InstanceName = FName()); template<class T> static T* NewTask(IGameplayTaskOwnerInterface& TaskOwner, FName InstanceName = FName()); template<class T> static T* NewTask(TScriptInterface<IGameplayTaskOwnerInterface> TaskOwner, FName InstanceName = FName()); template<class T> static T* NewTaskUninitialized();
	void AddRequiredResource(TSubclassOf<UGameplayTaskResource> RequiredResource); void AddClaimedResource(TSubclassOf<UGameplayTaskResource> ClaimedResource); template<class T> void AddRequiredResource(); template<class T> void AddClaimedResource(); UGameplayTasksComponent* GetGameplayTasksComponent();
protected:
	virtual void Activate(); void InitTask(IGameplayTaskOwnerInterface& InTaskOwner, uint8 InPriority); virtual void OnDestroy(bool bInOwnerFinished); virtual void Pause(); virtual void Resume(); virtual AActor* GetGameplayTaskAvatar(const UGameplayTask* Task) const override; virtual uint8 GetGameplayTaskDefaultPriority() const override; virtual AActor* GetGameplayTaskOwner(const UGameplayTask* Task) const override;
	virtual void OnGameplayTaskDeactivated(UGameplayTask& Task) override; virtual void OnGameplayTaskInitialized(UGameplayTask& Task) override; virtual UGameplayTasksComponent* GetGameplayTasksComponent(const UGameplayTask& Task) const override;
};
