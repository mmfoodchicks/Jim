#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "UObject/Interface.h"
#include "AI/Navigation/NavigationTypes.h"
class UBodySetup; struct FNavigableGeometryExport; struct FNavigationRelevantData;
namespace EHasCustomNavigableGeometry { enum Type : int { No, Yes, EvenIfNotCollidable, DontExport }; }
class UNavRelevantInterface : public UInterface { UE_STUB_CLASS(UNavRelevantInterface, UInterface) UNavRelevantInterface(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get()); };
class INavRelevantInterface { UE_STUB_INTERFACE(NavRelevantInterface) virtual void GetNavigationData(FNavigationRelevantData& Data) const; virtual bool SupportsGatheringGeometrySlices() const; virtual void PrepareGeometryExportSync(); virtual bool DoCustomNavigableGeometryExport(FNavigableGeometryExport& GeomExport) const; virtual FBox GetNavigationBounds() const; virtual void UpdateNavigationBounds(); virtual UObject* GetNavigationParent() const; virtual UBodySetup* GetNavigableGeometryBodySetup(); virtual FTransform GetNavigableGeometryTransform() const; virtual EHasCustomNavigableGeometry::Type HasCustomNavigableGeometry() const; virtual bool ShouldSkipDirtyAreaOnAddOrRemove(); };
