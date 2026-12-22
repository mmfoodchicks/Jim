#pragma once
#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "QRInteractable.generated.h"

class AQRCharacter;

UINTERFACE(MinimalAPI, Blueprintable)
class UQRInteractable : public UInterface { GENERATED_BODY() };

// Generic interact target. AQRCharacter::DoInteract checks this before its built-in dispatch.
class QUIETRIFTENIGMA_API IQRInteractable
{
	GENERATED_BODY()
public:
	UFUNCTION(BlueprintNativeEvent, Category = "QR|Interact") bool  CanInteract(AQRCharacter* By) const;
	UFUNCTION(BlueprintNativeEvent, Category = "QR|Interact") FText GetInteractPrompt(AQRCharacter* By) const;
	UFUNCTION(BlueprintNativeEvent, Category = "QR|Interact") void  Interact(AQRCharacter* By);
};
