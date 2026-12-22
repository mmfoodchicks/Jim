#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "UObject/Object.h"
#include "Templates/SubclassOf.h"
#include "AI/Navigation/NavigationTypes.h"
#include "AI/Navigation/NavigationDataInterface.h"
class ANavigationDataChunkActor; class AWorldSettings; class UNavAreaBase; class UNavigationSystemBase; class UNavigationSystemConfig; class UWorld;
enum class FNavigationSystemRunMode : uint8 { InvalidMode, GameMode, EditorMode, PIEMode, InferFromWorldMode, EditorWorldPartitionBuildMode };
namespace FNavigationSystem
{
	enum class ECleanupMode : uint8 { CleanupWithWorld, CleanupUnsafe };
	UNavigationSystemBase* CreateNavigationSystem(UWorld& World, const FName NavigationSystemName = NAME_None); void AddNavigationSystemToWorld(UWorld& WorldOwner, const FNavigationSystemRunMode RunMode = FNavigationSystemRunMode::InferFromWorldMode, UNavigationSystemConfig* NavigationSystemConfig = nullptr, const bool bInitializeForWorld = true, const bool bOverridePreviousNavSys = false);
}
// Leaves out the static delegate getters (their signature types are not modelled).
class UNavigationSystemBase : public UObject
{
	UE_STUB_CLASS(UNavigationSystemBase, UObject)
	UNavigationSystemBase(); virtual ~UNavigationSystemBase();
	virtual void AddNavigationDataChunk(ANavigationDataChunkActor& DataChunkActor); virtual void AppendConfig(const UNavigationSystemConfig& NewConfig); virtual void ApplyWorldOffset(const FVector& InOffset, bool bWorldShift); virtual void CleanUp(const FNavigationSystem::ECleanupMode Mode); virtual FBox ComputeNavDataBounds() const; virtual void Configure(const UNavigationSystemConfig& Config);
	virtual bool ContainsNavData(const FBox& Bounds) const; virtual void FillNavigationDataChunkActor(const FBox& QueryBounds, ANavigationDataChunkActor& DataChunkActor, FBox& OutTilesBounds); virtual INavigationDataInterface* GetMainNavData() const; virtual FBox GetNavigableWorldBounds() const; virtual void InitializeForWorld(UWorld& World, FNavigationSystemRunMode Mode);
	virtual bool IsNavigationBuilt(const AWorldSettings* Settings) const; virtual bool IsWorldInitDone() const; virtual void OnInitializeActors(); virtual void RemoveNavigationDataChunk(ANavigationDataChunkActor& DataChunkActor); virtual void SetBuildBounds(const FBox& Bounds); virtual bool ShouldCreateNavigationSystemInstance(const UWorld* World) const; virtual void Tick(float DeltaSeconds);
	static void ResetEventDelegates(); static void SetDefaultObstacleArea(TSubclassOf<UNavAreaBase> InAreaClass); static void SetDefaultWalkableArea(TSubclassOf<UNavAreaBase> InAreaClass); static void SetWantsComponentChangeNotifies(const bool bEnable);
};
