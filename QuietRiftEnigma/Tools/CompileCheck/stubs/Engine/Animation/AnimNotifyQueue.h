#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "Animation/AnimTypes.h"
class USkeletalMeshComponent; class UMirrorDataTable; struct FAnimTickRecord; namespace UE::Anim { class IAnimNotifyEventContextDataInterface; }
struct FAnimNotifyEventReference
{
	UE_STUB_STRUCT(FAnimNotifyEventReference)
	FAnimNotifyEventReference(); FAnimNotifyEventReference(const FAnimNotifyEvent* InNotify, const UObject* InNotifySource); FAnimNotifyEventReference(const FAnimNotifyEvent* InNotify, const UObject* InNotifySource, const UMirrorDataTable* MirrorDataTable);
	~FAnimNotifyEventReference(); FAnimNotifyEventReference(const FAnimNotifyEventReference&); FAnimNotifyEventReference& operator=(const FAnimNotifyEventReference&); friend bool operator==(const FAnimNotifyEventReference& Lhs, const FAnimNotifyEventReference& Rhs); friend bool operator==(const FAnimNotifyEventReference& Lhs, const FAnimNotifyEvent& Rhs);
	template<typename Type, typename... TArgs> void AddContextData(TArgs&&... Args); template<typename Type> const Type* GetContextData() const;
	void GatherTickRecordData(const FAnimTickRecord& InTickRecord); float GetCurrentAnimationTime() const; const UMirrorDataTable* GetMirrorDataTable() const; const FAnimNotifyEvent* GetNotify() const;
	const UObject* GetSourceObject() const; bool IsActiveContext() const; void SetNotify(const FAnimNotifyEvent* InNotify);
protected:
	bool bActiveContext; float CurrentAnimTime; UPROPERTY() TObjectPtr<const UMirrorDataTable> MirrorTable; const FAnimNotifyEvent* Notify; UPROPERTY() TObjectPtr<const UObject> NotifySource;
};
struct FAnimNotifyArray { UE_STUB_STRUCT(FAnimNotifyArray) UPROPERTY() TArray<FAnimNotifyEventReference> Notifies; };
struct FAnimNotifyContext { FAnimNotifyContext(); FAnimNotifyContext(const FAnimTickRecord& InTickRecord); TArray<FAnimNotifyEventReference> ActiveNotifies; const FAnimTickRecord* TickRecord; };
struct FAnimNotifyQueue
{
	UE_STUB_STRUCT(FAnimNotifyQueue)
	FAnimNotifyQueue(); void AddAnimNotify(const FAnimNotifyEvent* Notify, const UObject* NotifySource, float InstanceWeight); void AddAnimNotifies(bool bSrcIsLeader, const TArray<FAnimNotifyEventReference>& NewNotifies, const float InstanceWeight); void Reset(USkeletalMeshComponent* Component); void Append(const FAnimNotifyQueue& Queue);
	int32 PredictedLODLevel; FRandomStream RandomStream; UPROPERTY() TArray<FAnimNotifyEventReference> AnimNotifies; UPROPERTY() TMap<FName, FAnimNotifyArray> UnfilteredMontageAnimNotifies;
};
