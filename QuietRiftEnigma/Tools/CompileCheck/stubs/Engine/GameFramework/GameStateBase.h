#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "UObject/CoreNet.h"
#include "UObject/UObjectGlobals.h"
#include "Templates/SubclassOf.h"
#include "Engine/EngineTypes.h"
#include "GameFramework/Info.h"
#include "GameFramework/GameModeBase.h"
class AController; class AGameModeBase; class APlayerState; class ASpectatorPawn; struct FUniqueNetIdWrapper;
class AGameStateBase : public AInfo
{
	UE_STUB_CLASS(AGameStateBase, AInfo) AGameStateBase(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	UPROPERTY() TObjectPtr<AGameModeBase> AuthorityGameMode; UPROPERTY() TSubclassOf<AGameModeBase> GameModeClass; UPROPERTY() TArray<TObjectPtr<APlayerState>> PlayerArray; UPROPERTY() TSubclassOf<ASpectatorPawn> SpectatorClass;
protected:
	UPROPERTY() bool bReplicatedHasBegunPlay; UPROPERTY() double ReplicatedWorldTimeSecondsDouble; UPROPERTY() float ServerWorldTimeSecondsDelta; UPROPERTY() float ServerWorldTimeSecondsUpdateFrequency; FTimerHandle TimerHandle_UpdateServerTimeSeconds; double SumServerWorldTimeSecondsDelta; uint32 NumServerWorldTimeSecondsDeltas;
public:
	template<class T> const T* GetDefaultGameMode() const { return Cast<T>(GetDefaultGameMode()); }
	virtual void AddPlayerState(APlayerState* PlayerState); virtual void AsyncPackageLoaded(UObject* Package); const AGameModeBase* GetDefaultGameMode() const; UFUNCTION() virtual float GetPlayerRespawnDelay(AController* Controller) const; UFUNCTION() virtual float GetPlayerStartTime(AController* Controller) const; APlayerState* GetPlayerStateFromUniqueNetId(const FUniqueNetIdWrapper& InPlayerId) const;
	UFUNCTION() virtual double GetServerWorldTimeSeconds() const; virtual void HandleBeginPlay(); UFUNCTION() virtual bool HasBegunPlay() const; UFUNCTION() virtual bool HasMatchEnded() const; UFUNCTION() virtual bool HasMatchStarted() const; virtual void ReceivedGameModeClass(); virtual void ReceivedSpectatorClass(); virtual void RemovePlayerState(APlayerState* PlayerState);
	virtual void SeamlessTravelTransitionCheckpoint(bool bToTransitionMap); virtual void PostInitializeComponents() override; virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
protected:
	UFUNCTION() virtual void OnRep_GameModeClass(); UFUNCTION() virtual void OnRep_ReplicatedHasBegunPlay(); UFUNCTION() virtual void OnRep_ReplicatedWorldTimeSecondsDouble(); UFUNCTION() virtual void OnRep_SpectatorClass(); virtual void UpdateServerTimeSeconds();
};
