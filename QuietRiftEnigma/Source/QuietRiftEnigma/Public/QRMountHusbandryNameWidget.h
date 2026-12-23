#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "QRMountHusbandryNameWidget.generated.h"

class AQRCharacter;
class AQRWildlifeBase;
class UEditableTextBox;

/**
 * "What do you call it?" One line to type a tame animal's name in. H on the
 * animal opens it (AQRCharacter::OnWhistlePressed), Enter gives the name, Esc
 * leaves it as it is. The server decides (UQRMountHusbandryComponent::Rename).
 */
UCLASS()
class QUIETRIFTENIGMA_API UQRMountHusbandryNameWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UQRMountHusbandryNameWidget(const FObjectInitializer& OI);

	static void Open(AQRCharacter* Me, AQRWildlifeBase* Animal);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual FReply NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Key) override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry&, const FPointerEvent&) override { return FReply::Handled(); }
	virtual FReply NativeOnMouseWheel(const FGeometry&, const FPointerEvent&) override { return FReply::Handled(); }
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	UFUNCTION() void HandleCommitted(const FText& Text, ETextCommit::Type CommitMethod);
	UFUNCTION() void Give();
	UFUNCTION() void Close();

	TWeakObjectPtr<AQRWildlifeBase> Beast;
	UPROPERTY() TObjectPtr<UEditableTextBox> NameBox;
};
