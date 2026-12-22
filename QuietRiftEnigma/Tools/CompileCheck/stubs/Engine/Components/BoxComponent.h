#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "Components/ShapeComponent.h"
// forward declarations: found by compiling alone
struct FEngineShowFlags;
class FPrimitiveSceneProxy;
class UBoxComponent : public UShapeComponent
{
	UE_STUB_CLASS(UBoxComponent, UShapeComponent)
	UBoxComponent(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	UFUNCTION() FVector GetScaledBoxExtent() const; FEngineShowFlags GetShowFlags() const; UFUNCTION() FVector GetUnscaledBoxExtent() const; void InitBoxExtent(const FVector& InBoxExtent);
	UFUNCTION() void SetBoxExtent(FVector InBoxExtent, bool bUpdateOverlaps = true); void SetShowFlags(const FEngineShowFlags& InShowFlags); virtual void UpdateBodySetup(); virtual FPrimitiveSceneProxy* CreateSceneProxy();
	virtual FCollisionShape GetCollisionShape(float Inflation = 0.f) const; virtual bool IsZeroExtent() const; virtual FBoxSphereBounds CalcBounds(const FTransform& LocalToWorld) const;
};
