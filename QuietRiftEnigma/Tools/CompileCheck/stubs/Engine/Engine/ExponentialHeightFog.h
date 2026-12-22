#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "GameFramework/Info.h"
class UExponentialHeightFogComponent;
class AExponentialHeightFog : public AInfo
{
	UE_STUB_CLASS(AExponentialHeightFog, AInfo)
	AExponentialHeightFog(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	UPROPERTY() uint32 bEnabled:1;
	UExponentialHeightFogComponent* GetComponent() const; virtual void OnRep_bEnabled(); virtual void PostInitializeComponents();
private:
	UPROPERTY() TObjectPtr<class UExponentialHeightFogComponent> Component;
};
