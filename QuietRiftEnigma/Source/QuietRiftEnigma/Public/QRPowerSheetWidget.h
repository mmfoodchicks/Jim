#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "QRPowerSheetWidget.generated.h"

class AQRCharacter;
class AQRPowerPiece;
class UTextBlock;
class UVerticalBox;
struct FQRGridNote;

/**
 * The colony's power in one place: for every grid what it makes, what it
 * needs, what is stored, what stands still for want of power and what would
 * help. Opened with F at any power piece while crouched; the grid of that piece
 * comes first. It only reads UQRColonyBoardComponent::Grids, which the host
 * writes, so a guest sees the same page.
 */
UCLASS()
class QUIETRIFTENIGMA_API UQRPowerSheetWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UQRPowerSheetWidget(const FObjectInitializer& OI);

	// On this player's own screen; closes the sheet when it is open already.
	static void Open(AQRCharacter* Me, const AQRPowerPiece* Piece);

	UFUNCTION() void Close();

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual FReply NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Key) override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry&, const FPointerEvent&) override { return FReply::Handled(); }
	virtual FReply NativeOnMouseWheel(const FGeometry&, const FPointerEvent&) override { return FReply::Handled(); }
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	void Fill();
	void Page(const FQRGridNote& Note, const FString& Title);
	void List(const TCHAR* Caption, const TArray<FString>& Lines, const FLinearColor& Tint);

	TWeakObjectPtr<const AQRPowerPiece> From;
	uint32 ShownState = 0;       // what the page was built from
	float RefreshIn = 0.0f;

	UPROPERTY() TObjectPtr<UTextBlock> TitleText = nullptr;
	UPROPERTY() TObjectPtr<UVerticalBox> Book = nullptr;
};
