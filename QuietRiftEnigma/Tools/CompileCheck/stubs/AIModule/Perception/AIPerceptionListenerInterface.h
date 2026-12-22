#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "UObject/Interface.h"
class UAIPerceptionComponent;
class UAIPerceptionListenerInterface : public UInterface { UE_STUB_CLASS(UAIPerceptionListenerInterface, UInterface) UAIPerceptionListenerInterface(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get()); };
class IAIPerceptionListenerInterface
{
	UE_STUB_INTERFACE(AIPerceptionListenerInterface)
	virtual UAIPerceptionComponent* GetPerceptionComponent();
};
