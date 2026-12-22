#pragma once
#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Prologue/QRPrologueRules.h"
#include "QRSubtitleWidget.generated.h"

class UTextBlock;
class UBorder;

// Two rows of subtitles at the bottom of the screen. It knows nothing about
// the prologue: give it a speaker, a line and a time. Never takes focus or
// the mouse.
UCLASS()
class QUIETRIFTENIGMA_API UQRSubtitleWidget : public UUserWidget
{
	GENERATED_BODY()
public:
	// SpeakerName empty = a caption with no name. A third line replaces the older of the two showing.
	UFUNCTION(BlueprintCallable, Category = "Subtitles")
	void ShowLine(const FText& SpeakerName, const FText& Line, float Seconds);

	UFUNCTION(BlueprintCallable, Category = "Subtitles")
	void ClearLines();

	// 1 = 18 pt. Clamped to 0.8..1.6.
	UFUNCTION(BlueprintCallable, Category = "Subtitles")
	void SetTextScale(float NewScale);

	UFUNCTION(BlueprintCallable, Category = "Subtitles")
	void SetShowSpeakerNames(bool bShow);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	UPROPERTY() TObjectPtr<UTextBlock> UpperText;
	UPROPERTY() TObjectPtr<UTextBlock> LowerText;
	UPROPERTY() TObjectPtr<UBorder> UpperPanel;
	UPROPERTY() TObjectPtr<UBorder> LowerPanel;

	QRPrologueRules::FSubtitleStack Lines;
	FText RowName[QRPrologueRules::FSubtitleStack::Rows];
	FText RowLine[QRPrologueRules::FSubtitleStack::Rows];
	float ClockSeconds = 0.f;
	float TextScale = 1.f;
	bool bSpeakerNames = true;

	void Render();
	FText Compose(int32 Row) const;
};
