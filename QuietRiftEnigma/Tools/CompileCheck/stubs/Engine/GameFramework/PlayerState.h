#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "UObject/CoreNet.h"
#include "Templates/SubclassOf.h"
#include "Engine/EngineTypes.h"
#include "GameFramework/Info.h"
#include "GameFramework/OnlineReplStructs.h"
class AController; class APawn; class APlayerController; class APlayerState; class ULocalMessage;
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FOnPlayerStatePawnSet, APlayerState*, Player, APawn*, NewPawn, APawn*, OldPawn)
struct PingAvgData { uint16 PingSum; uint8 PingCount; PingAvgData(); };
class APlayerState : public AInfo
{
	UE_STUB_CLASS(APlayerState, AInfo) APlayerState(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	uint8 bHasBeenWelcomed:1; uint8 bUseCustomPlayerNames:1; TSubclassOf<ULocalMessage> EngineMessageClass; float ExactPing; UPROPERTY() FOnPlayerStatePawnSet OnPawnSet; FString SavedNetworkAddress; FName SessionName;
private:
	UPROPERTY() uint8 bFromPreviousLevel:1; UPROPERTY() uint8 bIsABot:1; UPROPERTY() uint8 bIsInactive:1; UPROPERTY() uint8 bIsSpectator:1; UPROPERTY() uint8 bOnlySpectator:1; UPROPERTY() uint8 bShouldUpdateReplicatedPing:1; UPROPERTY() uint8 CompressedPing; uint8 CurPingBucket; float CurPingBucketTimestamp; FString OldNamePrivate; UPROPERTY() TObjectPtr<APawn> PawnPrivate; PingAvgData PingBucket;
	UPROPERTY() int32 PlayerId; UPROPERTY() FString PlayerNamePrivate; UPROPERTY() float Score; UPROPERTY() int32 StartTime; UPROPERTY() FUniqueNetIdRepl UniqueId;
public:
	template<class T> T* GetPawn() const { return Cast<T>(PawnPrivate); }
	UFUNCTION() FUniqueNetIdRepl BP_GetUniqueId(); virtual void ClientInitialize(AController* C); void DispatchCopyProperties(APlayerState* PlayerState); void DispatchOverrideWith(APlayerState* PlayerState); virtual APlayerState* Duplicate(); UFUNCTION() uint8 GetCompressedPing() const; virtual FString GetOldPlayerName() const; AController* GetOwningController() const; UFUNCTION() APawn* GetPawn() const;
	UFUNCTION() float GetPingInMilliseconds() const; UFUNCTION() APlayerController* GetPlayerController() const; UFUNCTION() int32 GetPlayerId() const; UFUNCTION() FString GetPlayerName() const; virtual FString GetPlayerNameCustom() const; UFUNCTION() float GetScore() const; int32 GetStartTime() const; const FUniqueNetIdRepl& GetUniqueId() const; UFUNCTION() bool IsABot() const; bool IsFromPreviousLevel() const;
	bool IsInactive() const; UFUNCTION() bool IsOnlyASpectator() const; UFUNCTION() bool IsSpectator() const; virtual void OnDeactivated(); virtual void OnReactivated(); UFUNCTION() virtual void OnRep_bIsInactive(); UFUNCTION() virtual void OnRep_PlayerId(); UFUNCTION() virtual void OnRep_PlayerName(); UFUNCTION() virtual void OnRep_Score(); UFUNCTION() virtual void OnRep_UniqueId(); virtual void OnSetUniqueId();
	virtual void RecalculateAvgPing(); virtual void RegisterPlayerWithSession(bool bWasFromInvite); virtual void SeamlessTravelTo(APlayerState* NewPlayerState); void SetCompressedPing(const uint8 NewPing); void SetIsABot(const bool bNewIsABot); void SetIsFromPreviousLevel(const bool bNewFromPreviousLevel); void SetIsInactive(const bool bNewInactive); void SetIsOnlyASpectator(const bool bNewSpectator);
	void SetIsSpectator(const bool bNewSpectator); virtual void SetOldPlayerName(const FString& S); void SetPlayerId(const int32 NewId); virtual void SetPlayerName(const FString& S); virtual void SetPlayerNameInternal(const FString& S); void SetScore(const float NewScore); void SetStartTime(const int32 NewStartTime); void SetUniqueId(const FUniqueNetIdRepl& NewUniqueId); void SetUniqueId(FUniqueNetIdRepl&& NewUniqueId);
	virtual bool ShouldBroadCastWelcomeMessage(bool bExiting); virtual void UnregisterPlayerWithSession(); virtual void UpdatePing(float InPing); virtual void Destroyed() override; virtual FString GetHumanReadableName() const override; virtual void PostInitializeComponents() override; virtual void Reset() override; virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
protected:
	virtual void CopyProperties(APlayerState* PlayerState); virtual void HandleWelcomeMessage(); virtual void OverrideWith(APlayerState* PlayerState); UFUNCTION(BlueprintImplementableEvent) void ReceiveCopyProperties(APlayerState* NewPlayerState); UFUNCTION(BlueprintImplementableEvent) void ReceiveOverrideWith(APlayerState* OldPlayerState); void SetShouldUpdateReplicatedPing(bool bInShouldUpdateReplicatedPing);
};
