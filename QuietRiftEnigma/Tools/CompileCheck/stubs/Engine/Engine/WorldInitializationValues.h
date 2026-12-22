#pragma once
#include "CoreMinimal.h"
#include "Templates/SubclassOf.h"
class AGameModeBase;
struct FWorldInitializationValues
{
	FWorldInitializationValues(); uint32 bInitializeScenes:1; uint32 bAllowAudioPlayback:1; uint32 bRequiresHitProxies:1; uint32 bCreatePhysicsScene:1; uint32 bCreateNavigation:1; uint32 bCreateAISystem:1; uint32 bShouldSimulatePhysics:1; uint32 bEnableTraceCollision:1; uint32 bForceUseMovementComponentInNonGameWorld:1; uint32 bTransactional:1; uint32 bCreateFXSystem:1; uint32 bCreateWorldPartition:1; uint32 bEnableWorldPartitionStreaming:1; TSubclassOf<class AGameModeBase> DefaultGameMode;
	FWorldInitializationValues& InitializeScenes(const bool bInitialize); FWorldInitializationValues& AllowAudioPlayback(const bool bAllow); FWorldInitializationValues& RequiresHitProxies(const bool bRequires); FWorldInitializationValues& CreatePhysicsScene(const bool bCreate); FWorldInitializationValues& CreateNavigation(const bool bCreate); FWorldInitializationValues& CreateAISystem(const bool bCreate); FWorldInitializationValues& ShouldSimulatePhysics(const bool bInShouldSimulatePhysics);
	FWorldInitializationValues& EnableTraceCollision(const bool bInEnableTraceCollision); FWorldInitializationValues& ForceUseMovementComponentInNonGameWorld(const bool bInForceUseMovementComponentInNonGameWorld); FWorldInitializationValues& SetTransactional(const bool bInTransactional); FWorldInitializationValues& CreateFXSystem(const bool bCreate); FWorldInitializationValues& CreateWorldPartition(const bool bCreate); FWorldInitializationValues& EnableWorldPartitionStreaming(const bool bEnableStreaming); FWorldInitializationValues& SetDefaultGameMode(TSubclassOf<class AGameModeBase> GameMode);
};
