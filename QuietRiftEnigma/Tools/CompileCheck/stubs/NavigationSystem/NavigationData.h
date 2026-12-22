#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "Engine/EngineTypes.h"
#include "GameFramework/Actor.h"
#include "AI/Navigation/NavigationTypes.h"
#include "AI/Navigation/NavigationDataInterface.h"
#include "NavigationSystemTypes.h"
enum class ERuntimeGenerationType : uint8 { Static, DynamicModifiersOnly, Dynamic, LegacyGeneration };
// ANavigationData is only as deep as callers of the navigation system need; FNavigationPath is not modelled.
struct FPathFindingResult { FNavPathSharedPtr Path; ENavigationQueryResult::Type Result; FPathFindingResult(ENavigationQueryResult::Type InResult = ENavigationQueryResult::Invalid); bool IsSuccessful() const; bool IsPartial() const; };
class ANavigationData : public AActor, public INavigationDataInterface
{
	UE_STUB_CLASS(ANavigationData, AActor) ANavigationData(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	UPROPERTY() TObjectPtr<class UPrimitiveComponent> RenderingComp; virtual FBox GetBounds() const; bool IsRegistered() const; ERuntimeGenerationType GetRuntimeGenerationMode() const; virtual void RebuildAll(); virtual void EnsureBuildCompletion(); virtual void CancelBuild(); bool IsDrawingEnabled() const; void SetNavRenderingEnabled(bool bEnable); const FNavAgentProperties& GetNavAgentProperties() const;
	virtual bool GetRandomPointInNavigableRadius(const FVector& Origin, float Radius, FNavLocation& OutResult, FSharedConstNavQueryFilter Filter = nullptr, const UObject* Querier = nullptr) const; virtual bool GetRandomReachablePointInRadius(const FVector& Origin, float Radius, FNavLocation& OutResult, FSharedConstNavQueryFilter Filter = nullptr, const UObject* Querier = nullptr) const;
	virtual bool ProjectPoint(const FVector& Point, FNavLocation& OutLocation, const FVector& Extent, FSharedConstNavQueryFilter Filter = nullptr, const UObject* Querier = nullptr) const override; virtual bool IsNodeRefValid(NavNodeRef NodeRef) const override; virtual bool FindMoveAlongSurface(const FNavLocation& StartLocation, const FVector& TargetPosition, FNavLocation& OutLocation, FSharedConstNavQueryFilter Filter = nullptr, const UObject* Querier = nullptr) const override;
};
