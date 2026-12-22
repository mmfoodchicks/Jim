#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Components/Button.h"
#include "QRMissionSheetWidget.generated.h"

class AQRCharacter;
class UQRColonyRelayComponent;
class UQRMissionSheetWidget;
class UScrollBox;
class UTextBlock;
class UVerticalBox;
struct FQRQuestNote;

// One answer on the sheet.
UCLASS()
class QUIETRIFTENIGMA_API UQRMissionAnswerButton : public UButton
{
	GENERATED_BODY()

public:
	TWeakObjectPtr<UQRMissionSheetWidget> Sheet;
	int32 Way = 0;

	UFUNCTION() void Press();
};

/**
 * A side quest that waits for an answer: what is asked, the ways there are and
 * what each of them costs, before anybody chooses. Opened from the talk panel
 * of whoever asks, by F on a stranger at the fence, or by F on a thing out
 * there. The words come from the host (UQRColonyBoardComponent::Quests), the
 * answer goes there (UQRColonyRelayComponent::Server_Order) and what follows
 * comes back as the sentence in the box.
 */
UCLASS()
class QUIETRIFTENIGMA_API UQRMissionSheetWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UQRMissionSheetWidget(const FObjectInitializer& OI);

	// On this player's own screen; closes the sheet when it is open already.
	static void Open(AQRCharacter* Me, FName Quest);
	// The quest this person has to be answered about, null when there is none.
	static const FQRQuestNote* NoteOf(const UObject* WorldContext, const AActor* Holder);
	static const FQRQuestNote* NoteOf(const UObject* WorldContext, FName Quest);

	UFUNCTION() void Close();
	void Answer(int32 Way);

protected:
	virtual void NativeDestruct() override;
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual FReply NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Key) override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry&, const FPointerEvent&) override { return FReply::Handled(); }
	virtual FReply NativeOnMouseWheel(const FGeometry&, const FPointerEvent&) override { return FReply::Handled(); }
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	void Fill();
	void HandleAnswer(const FString& Message, bool bDone);

	FName Shown;
	TWeakObjectPtr<UQRColonyRelayComponent> Relay;
	FDelegateHandle AnswerHandle;
	uint32 ShownState = 0;       // what the answers were built from
	float RefreshIn = 0.0f;
	float LingerFor = 0.0f;      // it is answered: the last words stay this long
	bool bWaiting = false;       // an answer is on its way to the host

	UPROPERTY() TObjectPtr<UTextBlock> TitleText = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> TimeText = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> WordsText = nullptr;
	UPROPERTY() TObjectPtr<UVerticalBox> Answers = nullptr;
};
