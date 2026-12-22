#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "GameFramework/Actor.h"
class ULightComponent; class UMaterialInterface;
class ALight : public AActor
{
	UE_STUB_CLASS(ALight, AActor)
	ALight(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	UPROPERTY() uint32 bEnabled:1;
	UFUNCTION() float GetBrightness() const; UFUNCTION() FLinearColor GetLightColor() const; ULightComponent* GetLightComponent() const; UFUNCTION() bool IsEnabled() const; bool IsToggleable() const; virtual void OnRep_bEnabled();
	UFUNCTION() void SetAffectTranslucentLighting(bool bNewValue); UFUNCTION() void SetBrightness(float NewBrightness); UFUNCTION() void SetCastShadows(bool bNewValue); UFUNCTION() void SetEnabled(bool bSetEnabled);
	UFUNCTION() void SetLightColor(FLinearColor NewLightColor); UFUNCTION() void SetLightFunctionFadeDistance(float NewLightFunctionFadeDistance); UFUNCTION() void SetLightFunctionMaterial(UMaterialInterface* NewLightFunctionMaterial);
	UFUNCTION() void SetLightFunctionScale(FVector NewLightFunctionScale); void SetMobility(EComponentMobility::Type InMobility); UFUNCTION() void ToggleEnabled(); virtual void CheckForErrors(); virtual void Destroyed();
	virtual bool IsLevelBoundsRelevant() const;
private:
	UPROPERTY() TObjectPtr<class ULightComponent> LightComponent;
};
