#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "UObject/Object.h"
#include "Templates/SubclassOf.h"
#include "AI/Navigation/NavQueryFilter.h"
#include "NavAreas/NavArea.h"
class ANavigationData;
struct FNavigationFilterArea
{
	UE_STUB_STRUCT(FNavigationFilterArea)
	FNavigationFilterArea();
	UPROPERTY() TSubclassOf<UNavArea> AreaClass; UPROPERTY() uint32 bIsExcluded:1; UPROPERTY() uint32 bOverrideEnteringCost:1; UPROPERTY() uint32 bOverrideTravelCost:1; UPROPERTY() float EnteringCostOverride; UPROPERTY() float TravelCostOverride;
};
struct FNavigationFilterFlags;
class UNavigationQueryFilter : public UObject
{
	UE_STUB_CLASS(UNavigationQueryFilter, UObject)
	UNavigationQueryFilter(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	UPROPERTY() TArray<FNavigationFilterArea> Areas;
	FSharedConstNavQueryFilter GetQueryFilter(const ANavigationData& NavData, const UObject* Querier) const; static FSharedConstNavQueryFilter GetQueryFilter(const ANavigationData& NavData, TSubclassOf<UNavigationQueryFilter> FilterClass); static FSharedConstNavQueryFilter GetQueryFilter(const ANavigationData& NavData, const UObject* Querier, TSubclassOf<UNavigationQueryFilter> FilterClass);
	template<class T> static FSharedConstNavQueryFilter GetQueryFilter(const ANavigationData& NavData, TSubclassOf<UNavigationQueryFilter> FilterClass = T::StaticClass());
#if WITH_EDITOR
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
#endif
protected:
	void AddEnteringCostOverride(TSubclassOf<UNavArea> AreaClass, float EnteringCost); void AddExcludedArea(TSubclassOf<UNavArea> AreaClass); void AddTravelCostOverride(TSubclassOf<UNavArea> AreaClass, float TravelCost); int32 FindAreaOverride(TSubclassOf<UNavArea> AreaClass) const; virtual TSubclassOf<UNavigationQueryFilter> GetSimpleFilterForAgent(const UObject& Querier) const;
	virtual void InitializeFilter(const ANavigationData& NavData, const UObject* Querier, FNavigationQueryFilter& Filter) const;
};
