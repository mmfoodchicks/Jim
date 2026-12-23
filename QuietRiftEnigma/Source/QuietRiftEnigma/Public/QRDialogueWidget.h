#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "QRDialogueWidget.generated.h"

class UQRDialogueComponent;
class UTextBlock;
class UScrollBox;
class UButton;

/**
 * Bottom-screen dialogue box. Binds to a UQRDialogueComponent's
 * OnLineSpoken / OnDialogueEnded events; shows the current speaker
 * and line text, gives the player a Continue button that calls
 * Advance() on the component.
 *
 * Auto-removes itself when the conversation ends.
 */
UCLASS()
class QUIETRIFTENIGMA_API UQRDialogueWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UQRDialogueWidget(const FObjectInitializer& OI);

	UFUNCTION(BlueprintCallable, Category = "QR|UI")
	void Bind(UQRDialogueComponent* InDialogue);

	// Ends the talk itself, so the speaker is free for the next F; the ending
	// closes this box. With nobody talking there is only the box.
	void Leave();

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeDestruct() override;
	virtual FReply NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Key) override;

private:
	UPROPERTY()
	TObjectPtr<UQRDialogueComponent> Dialogue = nullptr;

	UPROPERTY()
	TObjectPtr<UTextBlock> SpeakerText = nullptr;

	UPROPERTY()
	TObjectPtr<UTextBlock> LineText = nullptr;

	UPROPERTY() TObjectPtr<UScrollBox> Lines = nullptr;

	UPROPERTY()
	TObjectPtr<UButton> ContinueButton = nullptr;

	UFUNCTION()
	void HandleLineSpoken(FText Speaker, FText SubstitutedText);

	UFUNCTION()
	void HandleEnded();

	UFUNCTION()
	void HandleContinue();
};
