#pragma once
#include "CoreMinimal.h"
#include "AI/Navigation/NavigationTypes.h"
#include "AI/Navigation/NavQueryFilter.h"
#include "UObject/WeakInterfacePtr.h"
class AActor; class ANavigationData; class INavAgentInterface; class INavigationInvokerInterface; struct FNavigationPath;
typedef TSharedRef<FNavigationPath, ESPMode::ThreadSafe> FNavPathSharedRef; typedef TSharedPtr<FNavigationPath, ESPMode::ThreadSafe> FNavPathSharedPtr; typedef TWeakPtr<FNavigationPath, ESPMode::ThreadSafe> FNavPathWeakPtr;
namespace EPathFindingMode { enum Type : int { Regular, Hierarchical }; }
namespace FNavigationSystem { enum ECreateIfMissing : int { Invalid = -1, DontCreate = 0, Create = 1 }; } // the engine defines this next to FNavLocation
struct FPathFindingQueryData
{
	FPathFindingQueryData(); FPathFindingQueryData(const UObject* InOwner, const FVector& InStartLocation, const FVector& InEndLocation, FSharedConstNavQueryFilter InQueryFilter = nullptr, int32 InNavDataFlags = 0, bool bInAllowPartialPaths = true, const FVector::FReal InCostLimit = TNumericLimits<FVector::FReal>::Max(), const bool bInRequireNavigableEndLocation = true);
	uint32 bAllowPartialPaths:1; uint32 bRequireNavigableEndLocation:1; FVector::FReal CostLimit; FVector EndLocation; int32 NavDataFlags; TWeakObjectPtr<const UObject> Owner; FSharedConstNavQueryFilter QueryFilter; FVector StartLocation;
};
struct FPathFindingQuery : public FPathFindingQueryData
{
	FPathFindingQuery(); FPathFindingQuery(const UObject* InOwner, const ANavigationData& InNavData, const FVector& Start, const FVector& End, FSharedConstNavQueryFilter SourceQueryFilter = nullptr, FNavPathSharedPtr InPathInstanceToFill = nullptr, const FVector::FReal CostLimit = TNumericLimits<FVector::FReal>::Max(), const bool bInRequireNavigableEndLocation = true); FPathFindingQuery(const INavAgentInterface& InNavAgent, const ANavigationData& InNavData, const FVector& Start, const FVector& End, FSharedConstNavQueryFilter SourceQueryFilter = nullptr, FNavPathSharedPtr InPathInstanceToFill = nullptr, const FVector::FReal CostLimit = TNumericLimits<FVector::FReal>::Max(), const bool bInRequireNavigableEndLocation = true); explicit FPathFindingQuery(FNavPathSharedRef PathToRecalculate, const ANavigationData* NavDataOverride = nullptr);
	FNavAgentProperties NavAgentProperties; TWeakObjectPtr<const ANavigationData> NavData; FNavPathSharedPtr PathInstanceToFill;
	FPathFindingQuery& SetAllowPartialPaths(const bool bAllow); FPathFindingQuery& SetNavAgentProperties(const FNavAgentProperties& InNavAgentProperties); FPathFindingQuery& SetPathInstanceToUpdate(FNavPathSharedPtr InPathInstanceToFill); FPathFindingQuery& SetRequireNavigableEndLocation(const bool bRequire);
	static FVector::FReal ComputeCostLimitFromHeuristic(const FVector& StartPos, const FVector& EndPos, const FVector::FReal HeuristicScale, const FVector::FReal CostLimitFactor, const FVector::FReal MinimumCostLimit);
};
