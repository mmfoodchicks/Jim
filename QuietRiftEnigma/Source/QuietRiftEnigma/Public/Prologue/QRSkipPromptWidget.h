#pragma once
#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "QRSkipPromptWidget.generated.h"

class UTextBlock;
class UProgressBar;

// "Hold [key] to skip" with a bar that fills while the key is held. Bottom
// right, display only. Whoever runs the sequence feeds it the fraction.
UCLASS()
class QUIETRIFTENIGMA_API UQRSkipPromptWidget : public UUserWidget
{
	GENERATED_BODY()
public:
	void ShowHold(const FText& Text, float Fraction01);
	void HideHold();

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

private:
	UPROPERTY() TObjectPtr<UTextBlock> Label;
	UPROPERTY() TObjectPtr<UProgressBar> Bar;
	FText Copy;
	float Fraction = 0.f;
};
