#pragma once
#include "CoreMinimal.h"
#include "Templates/SharedPointer.h"
class INavigationQueryFilterInterface; struct FNavigationQueryFilter;
typedef TSharedPtr<const FNavigationQueryFilter, ESPMode::ThreadSafe> FSharedConstNavQueryFilter; typedef TSharedPtr<FNavigationQueryFilter, ESPMode::ThreadSafe> FSharedNavQueryFilter;
struct FNavigationQueryFilter : public TSharedFromThis<FNavigationQueryFilter, ESPMode::ThreadSafe>
{
	FNavigationQueryFilter(const FNavigationQueryFilter* Source); FNavigationQueryFilter(const FSharedNavQueryFilter Source); FNavigationQueryFilter(const FNavigationQueryFilter& Source); FNavigationQueryFilter();
	FVector GetAdjustedEndLocation(const FVector& EndPoint) const; void GetAllAreaCosts(float* CostArray, float* FixedCostArray, const int32 Count) const; FSharedNavQueryFilter GetCopy() const; uint16 GetExcludeFlags() const; float GetHeuristicScale() const; INavigationQueryFilterInterface* GetImplementation(); const INavigationQueryFilterInterface* GetImplementation() const; uint16 GetIncludeFlags() const;
	uint32 GetMaxSearchNodes() const; bool IsBacktrackingEnabled() const; void Reset(); void SetAllAreaCosts(const float* CostArray, const int32 Count); void SetAllAreaCosts(const TArray<float>& CostArray); void SetAreaCost(uint8 AreaType, float Cost); void SetBacktrackingEnabled(const bool bBacktracking); void SetExcludedArea(uint8 AreaType); void SetExcludeFlags(uint16 Flags);
	void SetFilterImplementation(const INavigationQueryFilterInterface* InQueryFilterImpl); template<typename FilterType> void SetFilterType(); void SetFixedAreaEnteringCost(uint8 AreaType, float Cost); void SetIncludeFlags(uint16 Flags); void SetMaxSearchNodes(const uint32 MaxNodes); FNavigationQueryFilter& operator=(const FNavigationQueryFilter& Source); bool operator==(const FNavigationQueryFilter& Other) const;
protected:
	void Assign(const FNavigationQueryFilter& Source);
};
