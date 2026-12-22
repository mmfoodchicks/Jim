#pragma once
#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Prologue/QRPrologueTypes.h"
#include "QRPrologueCardWidget.generated.h"

class UTextBlock;
class UBorder;

// Full-screen text card. ShipLog: black behind, small type written out a
// character at a time. GameTitle: large type over the world, faded in and out.
// Display only; it hides itself when its time is up.
UCLASS()
class QUIETRIFTENIGMA_API UQRPrologueCardWidget : public UUserWidget
{
	GENERATED_BODY()
public:
	void ShowCard(const FText& Text, float Seconds, EQRCardStyle Style);
	void HideCard();
	bool IsShowing() const { return bShowing; }

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	UPROPERTY() TObjectPtr<UBorder> Backing;
	UPROPERTY() TObjectPtr<UTextBlock> CardText;
	FString FullCopy;
	EQRCardStyle CardStyle = EQRCardStyle::ShipLog;
	float Elapsed = 0.f;
	float Duration = 0.f;
	int32 ShownChars = -1;
	bool bShowing = false;

	void Render();
};
