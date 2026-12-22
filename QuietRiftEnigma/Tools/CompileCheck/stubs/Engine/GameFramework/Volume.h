#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "Engine/Brush.h"
DECLARE_DELEGATE_OneParam(FOnVolumeShapeChanged, class AVolume&)
class AVolume : public ABrush
{
	UE_STUB_CLASS(AVolume, ABrush) AVolume(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
public:
	bool EncompassesPoint(FVector Point, float SphereRadius = 0.f, float* OutDistanceToPoint = nullptr) const; FBoxSphereBounds GetBounds() const; virtual bool IsStaticBrush() const override; virtual bool IsVolumeBrush() const override; virtual bool IsLevelBoundsRelevant() const override;
#if WITH_EDITOR
	static FOnVolumeShapeChanged& GetOnVolumeShapeChangedDelegate(); virtual bool ShouldCheckCollisionComponentForErrors() const; virtual void CheckForErrors() override; virtual FName GetCustomIconName() const override; virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override; virtual void PostEditImport();
#endif
};
