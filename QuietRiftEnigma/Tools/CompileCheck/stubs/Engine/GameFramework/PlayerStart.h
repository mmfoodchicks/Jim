#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "UObject/UObjectGlobals.h"
#include "Engine/NavigationObjectBase.h"
class UArrowComponent;
class APlayerStart : public ANavigationObjectBase
{
	UE_STUB_CLASS(APlayerStart, ANavigationObjectBase) APlayerStart(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	UPROPERTY() FName PlayerStartTag;
private:
#if WITH_EDITORONLY_DATA
	TObjectPtr<UArrowComponent> ArrowComponent;
#endif
public:
#if WITH_EDITOR
	UArrowComponent* GetArrowComponent() const;
#endif
};
