#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "QRPadSubsystem.generated.h"

class FQRPadInput;

/**
 * Plays the game with a pad, from the main menu on (QRPadInput.cpp).
 *
 * In the world the sticks walk and look and each button does what the table in
 * QRKeyRules.h says; some mean one thing tapped and another held. On a screen
 * the left stick moves the mouse cursor, A clicks, X is the right button, B
 * leaves, Y turns an item and the right stick scrolls. So every screen works
 * with a pad without knowing about it.
 */
UCLASS()
class QUIETRIFTENIGMA_API UQRPadSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

private:
	TSharedPtr<FQRPadInput> Input;
};
