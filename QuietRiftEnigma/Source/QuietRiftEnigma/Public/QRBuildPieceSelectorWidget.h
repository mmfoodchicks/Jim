#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Components/Button.h"
#include "QRBuildPieceSelectorWidget.generated.h"

class UQRBuildModeComponent;
class UScrollBox;
class UHorizontalBox;
class UEditableTextBox;
class UTextBlock;

/**
 * Build piece selector. Shown while UQRBuildModeComponent::bBuildModeActive.
 * Lists every row in the component's PieceCatalog DataTable; clicking a
 * row calls SelectPiece(rowId) and dismisses the picker (mode stays
 * active, ghost updates to the chosen piece).
 *
 * Select a piece to preview even if short of materials. Research locks
 * remain visible. Escape clears search first, then closes the picker.
 */
UCLASS()
class QUIETRIFTENIGMA_API UQRBuildPieceSelectorWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UQRBuildPieceSelectorWidget(const FObjectInitializer& OI);

	UFUNCTION(BlueprintCallable, Category = "QR|UI")
	void Bind(UQRBuildModeComponent* InBuild);

	// Removes the picker and hands input back to the game (cursor off,
	// GameOnly). Build mode itself stays active.
	UFUNCTION(BlueprintCallable, Category = "QR|UI")
	void CloseAndReturnToGame();

	void ChooseFilter(int32 Index);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual FReply NativeOnMouseWheel(const FGeometry&, const FPointerEvent&) override { return FReply::Handled(); }
	virtual FReply NativeOnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual void NativeTick(const FGeometry& Geometry, float DeltaTime) override;
	virtual FReply NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Key) override;

private:
	UPROPERTY() TObjectPtr<UEditableTextBox> Search = nullptr;
	UPROPERTY() TObjectPtr<UHorizontalBox> Filters = nullptr;
	UFUNCTION() void HandleSearch(const FText& Text);
	int32 FilterIndex = 0;
	FString Query;

	UPROPERTY()
	TObjectPtr<UQRBuildModeComponent> Build = nullptr;

	UPROPERTY()
	TObjectPtr<UScrollBox> List = nullptr;

	UPROPERTY()
	TObjectPtr<UTextBlock> TitleText = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> Summary = nullptr;

	UPROPERTY()
	TObjectPtr<UButton> CloseButton = nullptr;

	UFUNCTION() void HandleClose();

	void RebuildList(bool bReset = true);
	float RefreshAccum = 0.f;
	FString LastRows;
};

/**
 * One row in the selector. Carries the piece id + a weak reference to
 * the BuildMode component so the click handler can dispatch directly.
 */
UCLASS()
class QUIETRIFTENIGMA_API UQRBuildPieceButton : public UButton
{
	GENERATED_BODY()

public:
	UQRBuildPieceButton();
	int32 FilterIndex = INDEX_NONE;

	UPROPERTY()
	FName PieceId;

	UPROPERTY()
	TWeakObjectPtr<UQRBuildModeComponent> TargetBuild;

	UPROPERTY()
	TWeakObjectPtr<UUserWidget> OwningWidget;

	UFUNCTION()
	void HandleClicked();
};
