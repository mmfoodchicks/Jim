#pragma once
#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "QRObjectivePromptWidget.generated.h"

class UTextBlock;
class UBorder;

// One objective line (top left) and one prompt line (above the subtitles).
// Display only: never takes focus or the mouse.
UCLASS()
class QUIETRIFTENIGMA_API UQRObjectivePromptWidget : public UUserWidget
{
	GENERATED_BODY()
public:
	void SetObjective(const FText& Text);                 // empty hides
	void ShowPrompt(const FText& Text, float Seconds);    // 0 = until cleared
	void ClearPrompt();

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	UPROPERTY() TObjectPtr<UTextBlock> ObjectiveText;
	UPROPERTY() TObjectPtr<UBorder> ObjectivePanel;
	UPROPERTY() TObjectPtr<UTextBlock> PromptText;
	UPROPERTY() TObjectPtr<UBorder> PromptPanel;
	FText ObjectiveCopy;
	FText PromptCopy;
	float PromptLeft = 0.f;      // seconds; <= 0 with bPromptTimed false = stays
	bool bPromptTimed = false;

	void Render();
};
