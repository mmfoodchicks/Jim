#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "UObject/Interface.h"
#include "AI/Navigation/NavigationTypes.h"
#include "AI/Navigation/NavQueryFilter.h"
class UNavigationDataInterface : public UInterface { UE_STUB_CLASS(UNavigationDataInterface, UInterface) UNavigationDataInterface(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get()); };
class INavigationDataInterface
{
	UE_STUB_INTERFACE(NavigationDataInterface)
	virtual bool ProjectPoint(const FVector& Point, FNavLocation& OutLocation, const FVector& Extent, FSharedConstNavQueryFilter Filter = nullptr, const UObject* Querier = nullptr) const = 0; virtual bool IsNodeRefValid(NavNodeRef NodeRef) const = 0;
	virtual bool FindMoveAlongSurface(const FNavLocation& StartLocation, const FVector& TargetPosition, FNavLocation& OutLocation, FSharedConstNavQueryFilter Filter = nullptr, const UObject* Querier = nullptr) const = 0;
};
