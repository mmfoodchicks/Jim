#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Components/Button.h"
#include "QRResearchWidget.generated.h"

class UScrollBox;
class UHorizontalBox;
class UVerticalBox;
class UEditableTextBox;
class UProgressBar;
class UTextBlock;
class AQRCraftingBench;
class UQRResearchComponent;

// Selecting a project or a prerequisite is read-only. Only the separate
// action button asks the current research bench to start or pay.
UCLASS()
class QUIETRIFTENIGMA_API UQRResearchWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UQRResearchWidget(const FObjectInitializer& OI);

	UFUNCTION(BlueprintCallable, Category = "QR|UI")
	void Bind(AQRCraftingBench* InBench);

	// Called by a row button.
	void HandleProjectClicked(FName NodeId, bool bJump = false);

	void AskOtherStudies();
	void ChooseFilter(int32 Index);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual FReply NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Key) override;
	virtual void NativeTick(const FGeometry& InGeometry, float DeltaTime) override;
	virtual void NativeDestruct() override;

private:
	// Start / stop / study go to the bench through here (host or guest).
	void SendCommand(FName Command, FName Arg);
	void HandleNotice(FName Command, const FText& Message, bool bFailed);
	TWeakObjectPtr<class UQRCraftingComponent> NoticeSource;
	FDelegateHandle NoticeHandle;

	UPROPERTY() TObjectPtr<UEditableTextBox> Search = nullptr;
	UPROPERTY() TObjectPtr<UHorizontalBox> Filters = nullptr;
	UFUNCTION() void HandleSearch(const FText& Text);
	int32 FilterIndex = 0;
	FString Query;

	UPROPERTY() TObjectPtr<AQRCraftingBench> Bench = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock>   ProjectText = nullptr;
	UPROPERTY() TObjectPtr<UProgressBar> ProjectBar = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock>   StatusText = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock>   ListTitle = nullptr;
	UPROPERTY() TObjectPtr<UScrollBox>   NodeList = nullptr;
	UPROPERTY() TObjectPtr<UButton>      StudyButton = nullptr;
	UPROPERTY() TObjectPtr<UButton>      StopButton = nullptr;
	UPROPERTY() TObjectPtr<UButton>      CloseButton = nullptr;

	UPROPERTY() TObjectPtr<UScrollBox> DetailScroll = nullptr;
	UPROPERTY() TObjectPtr<UVerticalBox> Details = nullptr;
	UPROPERTY() TObjectPtr<UButton> StartButton = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> StartLabel = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> Effort = nullptr;
	FName Selected;
	FString DetailSignature;
	UFUNCTION() void HandleStart();
	void RefreshDetail();
	FString ListSignature;
	bool bListDirty = true;
	float RefreshAccum = 0.0f;

	UQRResearchComponent* GetResearch() const;
	void RebuildList();
	// The Studies tab: colony studies (micro-research) and their effect in words.
	void RebuildStudies();
	void RefreshStudyDetail(const UQRResearchComponent* Research);
	void RefreshDynamic();
	void SetStatus(const FText& Msg, bool bError);

	UFUNCTION() void HandleStudy();
	UFUNCTION() void HandleStop();
	UFUNCTION() void HandleClose();
};

/** Row button: remembers its node and forwards the click. */
UCLASS()
class QUIETRIFTENIGMA_API UQRResearchProjectButton : public UButton
{
	GENERATED_BODY()

public:
	UQRResearchProjectButton();
	int32 FilterIndex = INDEX_NONE;

	UPROPERTY() FName NodeId;
	UPROPERTY() TWeakObjectPtr<UQRResearchWidget> OwningWidget;
	bool bJump = false;
	bool bOthers = false;      // asks the bench for three other studies

	UFUNCTION() void HandleClicked();
};
