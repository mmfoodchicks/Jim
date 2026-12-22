#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "Components/ActorComponent.h"
#include "Templates/SubclassOf.h"
#include "AITypes.h"
#include "AIResourceInterface.h"
class AAIController; class AController; class APawn; class UBlackboardComponent; class UBrainComponent; struct FAIMessage; struct FAIMessageObserver; struct FVisualLogEntry;
DECLARE_DELEGATE_TwoParams(FOnAIMessage, UBrainComponent*, const FAIMessage&);
typedef TSharedPtr<FAIMessageObserver, ESPMode::NotThreadSafe> FAIMessageObserverHandle;
struct FAIMessage
{
	enum EStatus { Failure, Success };
	FAIMessage(); FAIMessage(FName InMessage, UObject* InSender); FAIMessage(FName InMessage, UObject* InSender, EStatus InStatus); FAIMessage(FName InMessage, UObject* InSender, bool bSuccess); FAIMessage(FName InMessage, UObject* InSender, FAIRequestID InID, EStatus InStatus); FAIMessage(FName InMessage, UObject* InSender, FAIRequestID InID, bool bSuccess);
	uint8 MessageFlags; FName MessageName; FAIRequestID RequestID; FWeakObjectPtr Sender; TEnumAsByte<EStatus> Status;
	void ClearFlag(uint8 Flag); bool HasFlag(uint8 Flag) const; void SetFlag(uint8 Flag); void SetFlags(uint8 Flags); static void Broadcast(UObject* WorldContextObject, const FAIMessage& Message); static void Send(AController* Controller, const FAIMessage& Message); static void Send(APawn* Pawn, const FAIMessage& Message); static void Send(UBrainComponent* BrainComp, const FAIMessage& Message);
};
class UBrainComponent : public UActorComponent, public IAIResourceInterface
{
	UE_STUB_CLASS(UBrainComponent, UActorComponent)
	UBrainComponent(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	void CacheBlackboardComponent(UBlackboardComponent* BBComp); virtual void Cleanup(); virtual void DescribeSelfToVisLog(FVisualLogEntry* Snapshot) const; AAIController* GetAIOwner() const; virtual FString GetDebugInfoString() const; virtual void HandleMessage(const FAIMessage& Message); UFUNCTION() virtual bool IsPaused() const; UFUNCTION() virtual bool IsRunning() const; virtual void PauseLogic(const FString& Reason);
	void RequestLogicRestartOnUnlock(); UFUNCTION() virtual void RestartLogic(); virtual EAILogicResuming::Type ResumeLogic(const FString& Reason); UFUNCTION() virtual void StartLogic(); UFUNCTION() virtual void StopLogic(const FString& Reason); virtual void InitializeComponent() override; virtual void OnRegister() override;
	virtual void TickComponent(float DeltaTime, enum ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override; virtual void ClearResourceLock(EAIRequestPriority::Type LockSource) override; virtual void ForceUnlockResource() override; virtual bool IsResourceLocked() const override; virtual void LockResource(EAIRequestPriority::Type LockSource) override; UBlackboardComponent* GetBlackboardComponent();
	const UBlackboardComponent* GetBlackboardComponent() const; static const FName AIMessage_MoveFinished; static const FName AIMessage_RepathFailed; static const FName AIMessage_QueryFinished;
protected:
	uint32 bDoLogicRestartOnUnlock:1;
	UPROPERTY() TObjectPtr<UBlackboardComponent> BlackboardComp; UPROPERTY() TObjectPtr<AAIController> AIOwner;
};
