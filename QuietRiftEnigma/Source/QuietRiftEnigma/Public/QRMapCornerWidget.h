#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "QRMapCornerWidget.generated.h"

class UQRMapSheetView;
class UTextBlock;

/**
 * What the map eyepiece shows: the wearer's own sheet, small, in the upper left
 * corner. North is up, it follows the wearer, takes no mouse and shows only
 * ground that is on the paper map as well. UQREyepieceComponent puts it up and
 * takes it down; how full the eyepiece is stands on it only when that matters.
 */
UCLASS()
class QUIETRIFTENIGMA_API UQRMapCornerWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UQRMapCornerWidget(const FObjectInitializer& OI);

	void ShowCharge(int32 Percent, bool bFilling);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

private:
	UPROPERTY() TObjectPtr<UQRMapSheetView> Paper = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> Charge = nullptr;
};
