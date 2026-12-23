#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Components/Button.h"
#include "QRTypes.h"
#include "QRCodexWidget.generated.h"

class UWrapBox;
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
	void CommitCourse(uint8 Course);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& Geometry, float DeltaTime) override;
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

	UPROPERTY() TObjectPtr<UWrapBox> CategoryTabs = nullptr;
	UPROPERTY() TObjectPtr<UScrollBox>   EntryList      = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock>   ProgressText   = nullptr;

	FName CurrentCategory;

	// The Last Council page sends the choice to the host and shows the answer.
	void HandleCouncilAnswer(const FString& Message, bool bDone);
	void ShowStoryPage(class UVerticalBox* Body);
	FDelegateHandle CouncilHandle;
	FString CouncilNotice;
	bool bCouncilAsked = false;
	bool bCouncilDone = false;

	// The last undertaking (QRRootCause.cpp): its orders go the same way, and
	// its page follows it while it is open.
	void ShowUndertaking(class UVerticalBox* Body);
	class UQRCodexCategoryButton* AddOrder(class UVerticalBox* Body, uint8 Course, const FString& Title, const FString& Line);
	FString OrderNotice;
	bool bOrderAsked = false;
	// What the list and the open page showed when they were last written
	// (QRJournal::ListMark, PageMark), and the time to the next look.
	FString ListSeen;
	FString PageSeen;
	float LiveCheck = 0.0f;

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
	// Non-zero on a Last Council choice (QRStory::Ending) or an order for the
	// last undertaking (UQRStoryDirector::EOrder).
	UPROPERTY() uint8 Course = 0;
	UPROPERTY() TWeakObjectPtr<UQRCodexWidget> Owner;

	UFUNCTION() void HandleClicked();
};
