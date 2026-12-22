#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "Components/PrimitiveComponent.h"
class UBodySetup; class FPrimitiveSceneProxy; class UNavAreaBase;
class UShapeComponent : public UPrimitiveComponent
{
	UE_STUB_CLASS(UShapeComponent, UPrimitiveComponent)
	UShapeComponent(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	UPROPERTY() TSubclassOf<class UNavAreaBase> AreaClass; UPROPERTY() uint8 bDrawOnlyIfSelected:1; UPROPERTY() uint8 bDynamicObstacle:1; UPROPERTY() uint8 bShouldCollideWhenPlacing:1;
	UPROPERTY() TObjectPtr<class UBodySetup> ShapeBodySetup; UPROPERTY() FColor ShapeColor;
	static void DeclareConstructClasses(TArray<FTopLevelAssetPath>& OutConstructClasses, const UClass* SpecificSubclass);
	TSubclassOf<class UNavAreaBase> GetDesiredAreaClass() const; void SetAreaClassOverride(TSubclassOf<class UNavAreaBase> InAreaClassOverride); UFUNCTION() void SetLineThickness(float Thickness);
	void SetUseSystemDefaultObstacleAreaClass(); virtual void UpdateBodySetup(); virtual FPrimitiveSceneProxy* CreateSceneProxy(); virtual UBodySetup* GetBodySetup(); virtual bool GetIgnoreBoundsForEditorFocus() const;
	virtual FBoxSphereBounds CalcBounds(const FTransform& LocalToWorld) const; virtual bool ShouldCollideWhenPlacing() const; virtual bool IsNavigationRelevant() const;
	virtual bool DoCustomNavigableGeometryExport(FNavigableGeometryExport& GeomExport) const; virtual void GetNavigationData(FNavigationRelevantData& Data) const;
protected:
	void AddShapeToGeomArray(); void CreateShapeBodySetupIfNeeded(); bool PrepareSharedBodySetup();
};
