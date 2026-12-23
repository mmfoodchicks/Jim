#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "GameFramework/Info.h"
class USkyLightComponent;
class ASkyLight : public AInfo
{
	UE_STUB_CLASS(ASkyLight, AInfo)
	ASkyLight(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	USkyLightComponent* GetLightComponent() const;
};
