#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "UObject/CoreNet.h"
#include "Engine/Channel.h"
class AActor; class FInBunch; class FOutBunch; class UActorComponent; class UNetConnection;
enum class ESetChannelActorFlags : uint32 { None = 0, SkipReplicatorCreation = (1 << 0), SkipMarkActive = (1 << 1) };
class UActorChannel : public UChannel
{
	UE_STUB_CLASS(UActorChannel, UChannel) UActorChannel(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	TObjectPtr<AActor> Actor; uint32 bBlockChannelFailure:1; uint32 bClearRecentActorRefs:1; uint32 bForceCompareProperties:1; uint32 bHoldQueuedExportBunchesAndGUIDs:1; uint32 bIsReplicatingActor:1; TArray<TObjectPtr<UObject>> CreateSubObjects; float CustomTimeDilation; double LastUpdateTime; TArray<int32> PendingObjKeys; TArray<FInBunch*> QueuedBunches; double QueuedBunchStartTime;
	TArray<FOutBunch*> QueuedExportBunches; double RelevantTime; uint32 SpawnAcked; TMap<int32, int32> SubobjectRepKeyMap;
private:
	uint32 bActorIsPendingKill:1; uint32 bIsForcedSerializeFromRPC:1; uint32 bSkipRoleSwap:1; uint32 bSuppressQueuedBunchWarningsDueToHitches:1; uint16 ChannelSubObjectDirtyCount;
public:
	template<typename Type> bool ReplicateSubobjectList(TArray<Type*>& ObjectList, FOutBunch& Bunch, const FReplicationFlags& RepFlags);
	static void AddReferencedObjects(UObject* InThis, FReferenceCollector& Collector); static bool CanIgnoreDeprecatedReplicateSubObjects(); static void SetCurrentSubObjectOwner(UActorComponent* SubObjectOwner); static void SetCurrentSubObjectOwner(AActor* SubObjectOwner); void BreakAndReleaseReferences(); void CleanupReplicators(const bool bKeepReplicators); AActor* GetActor() const;
	const TArray<TObjectPtr<UObject>>& GetCreatedSubObjects() const; bool GetSkipRoleSwap() const; bool IsActorReadyForReplication() const; bool KeyNeedsToReplicate(int32 ObjID, int32 RepKey); virtual void NotifyActorChannelOpen(AActor* InActor, FInBunch& InBunch); void PrepareForRemoteFunction(UObject* TargetObj); void ProcessBunch(FInBunch& Bunch); bool ProcessQueuedBunches();
	void QueueRemoteFunctionBunch(UObject* CallTarget, UFunction* Func, FOutBunch& Bunch); UObject* ReadContentBlockHeader(FInBunch& Bunch, bool& bObjectDeleted, bool& bOutHasRepLayout); void ReleaseReferences(bool bKeepReplicators); int64 ReplicateActor(); bool ReplicateSubobject(UObject* Obj, FOutBunch& Bunch, FReplicationFlags RepFlags);
	bool ReplicateSubobject(UActorComponent* ActorChannel, FOutBunch& Bunch, FReplicationFlags RepFlags); virtual bool ReplicateSubobjectCustom(UObject* Obj, FOutBunch& Bunch, const FReplicationFlags& RepFlags); void SetChannelActor(AActor* InActor, ESetChannelActorFlags Flags); void SetForcedSerializeFromRPC(bool bInFromRPC); void SetSkipRoleSwap(const bool bShouldSkip); virtual void AddedToChannelPool() override;
	virtual void AppendMustBeMappedGuids(FOutBunch* Bunch) override; virtual bool CanStopTicking() const override; virtual int64 Close(EChannelCloseReason Reason) override; virtual FString Describe() override; virtual void Init(UNetConnection* InConnection, int32 InChIndex, EChannelCreateFlags CreateFlags) override; virtual bool ReadyForDormancy(bool debug = false) override;
	virtual void ReceivedBunch(FInBunch& Bunch) override; virtual void ReceivedNak(int32 NakPacketId) override; virtual void SetClosingFlag() override; virtual void StartBecomingDormant() override; virtual void Tick() override; virtual void Serialize(FArchive& Ar) override;
protected:
	void DestroyActorAndComponents(EChannelCloseReason Reason); bool DoSubObjectReplication(FOutBunch& Bunch, FReplicationFlags& OutRepFlags); void MoveMappedObjectToUnmapped(const UObject* Object); bool ObjectHasReplicator(const TWeakObjectPtr<UObject>& Obj) const; virtual void BecomeDormant() override; virtual bool CleanUp(const bool bForDestroy, EChannelCloseReason CloseReason) override;
};
