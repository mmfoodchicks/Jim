#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "Engine/Light.h"
class UArrowComponent; class UDirectionalLightComponent;
class ADirectionalLight : public ALight
{
	UE_STUB_CLASS(ADirectionalLight, ALight)
	ADirectionalLight(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	UArrowComponent* GetArrowComponent() const; UDirectionalLightComponent* GetComponent() const; virtual bool CanChangeIsSpatiallyLoadedFlag() const;
	virtual void GetStreamingBounds(FBox& OutRuntimeBounds, FBox& OutEditorBounds) const;
protected:
	TObjectPtr<UArrowComponent> ArrowComponent; UPROPERTY() TObjectPtr<UDirectionalLightComponent> DirectionalLightComponent;
};
