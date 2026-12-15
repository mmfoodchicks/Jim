#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Components/Button.h"
#include "QRTypes.h"
#include "QRCodexWidget.generated.h"

class UVerticalBox;
class UScrollBox;
class UEditableTextBox;
class UTextBlock;
class UQRCodexSubsystem;

/** Searchable field journal. K opens the journal from the character. */
UCLASS()
class QUIETRIFTENIGMA_API UQRCodexWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UQRCodexWidget(const FObjectInitializer& OI);

	// Called by UQRCodexCategoryButton when clicked.
	UFUNCTION(BlueprintCallable, Category = "QR|Codex")
	void SetCategory(FName Category);
	void SelectEntry(FName Id);
	void OpenStudy(FName Id);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply NativeOnPreviewKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;

private:
	UPROPERTY() TObjectPtr<UEditableTextBox> Search;
	UPROPERTY() TObjectPtr<UScrollBox> Detail;
	FName SelectedId;
	FString Query;
	UFUNCTION() void HandleSearch(const FText& Text);
	void RefreshJournal();
	UFUNCTION() void HandleDiscovery(FName Id, EQRCodexDiscoveryState State);
	void ShowDetail();
	UPROPERTY() TObjectPtr<UQRCodexSubsystem> Codex = nullptr;

	UPROPERTY() TObjectPtr<UVerticalBox> CategoryColumn = nullptr;
	UPROPERTY() TObjectPtr<UScrollBox>   EntryList      = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock>   ProgressText   = nullptr;

	FName CurrentCategory;

	UFUNCTION() void HandleClose();
	void RefreshCategories();
	void RefreshEntryList();
};


/**
 * Internal helper button — carries a category FName so click routes
 * back to the owning widget without per-instance OnClicked plumbing.
 */
UCLASS()
class QUIETRIFTENIGMA_API UQRCodexCategoryButton : public UButton
{
	GENERATED_BODY()

public:
	UQRCodexCategoryButton();

	UPROPERTY() FName Category;
	UPROPERTY() FName EntryId;
	UPROPERTY() TWeakObjectPtr<UQRCodexWidget> Owner;

	UFUNCTION() void HandleClicked();
};
