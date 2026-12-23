#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Components/Button.h"
#include "QRTypes.h"
#include "QRParleyWidget.generated.h"

class AQRCampEnvoy;
class AQRCharacter;
class AQRFactionCamp;
class AQRNPCActor;
class AQRCaptive;
class AQRRefugee;
class UCanvasPanel;
class UProgressBar;
class UQRColonyRelayComponent;
class UQRInventoryComponent;
class UQRItemInstance;
class UQRParleyWidget;
class UScrollBox;
class UTextBlock;
class UVerticalBox;

// One stack on the trade page: a click sends its order (QRParley::ActionId).
UCLASS()
class QUIETRIFTENIGMA_API UQRParleyButton : public UButton
{
	GENERATED_BODY()

public:
	TWeakObjectPtr<UQRParleyWidget> Panel;
	int32 Action = 0;
	FGuid Item;

	UFUNCTION() void Press();
};

/**
 * F on the person at another camp's gate. The first page is the talk: who
 * they are, how they stand to the colony, what they are short of. The second
 * is the table: your pack, their goods, and what lies between you, for a
 * trade or as a gift (QRParleyTrade.cpp).
 *
 * F on somebody who left another camp and waits at the edge of this one
 * opens the same sheet with one question on it: may they stay? Somebody who
 * gave up, or was locked up, hears what we want of them (AQRCaptive).
 *
 * Everything shown is read from the replicated camp or person; anything that
 * changes something goes to the host through
 * UQRColonyRelayComponent::Server_Order and comes back as the sentence in the
 * speech box.
 */
UCLASS()
class QUIETRIFTENIGMA_API UQRParleyWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UQRParleyWidget(const FObjectInitializer& OI);

	// Opens the talk with Who on this player's own screen, or closes it when
	// it is already open there (F, F).
	static void Toggle(AQRCharacter* Me, AQRNPCActor* Who);

	// This player's open panel, or null.
	static UQRParleyWidget* OpenFor(const AQRCharacter* Me);

	UFUNCTION() void Close();

	// "On good terms", and one line on what that means. Also used elsewhere.
	static FString StandingWord(EQRFactionStance Stance);
	static FString StandingLine(EQRFactionStance Stance);
	// "They are short of food and medicine.", from AQRFactionCamp::Larder.
	static FString NeedsLine(int32 Larder);

	// A row of the trade page was clicked.
	void Order(int32 Action, const FGuid& Item);

protected:
	virtual void NativeDestruct() override;
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual FReply NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Key) override;
	virtual FReply NativeOnPreviewMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Mouse) override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry&, const FPointerEvent&) override { return FReply::Handled(); }
	virtual FReply NativeOnMouseWheel(const FGeometry&, const FPointerEvent&) override { return FReply::Handled(); }
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	// One of the three is who the talk is with.
	TWeakObjectPtr<AQRCampEnvoy> Envoy;
	TWeakObjectPtr<AQRRefugee> Newcomer;
	TWeakObjectPtr<AQRCaptive> Captive;

	UPROPERTY() TObjectPtr<UTextBlock> CaptionText = nullptr;
	UPROPERTY() TObjectPtr<UWidget> TrustGauge = nullptr;
	UPROPERTY() TObjectPtr<UVerticalBox> GateOptions = nullptr;
	UPROPERTY() TObjectPtr<UVerticalBox> NewcomerOptions = nullptr;
	UPROPERTY() TObjectPtr<UVerticalBox> CaptiveOptions = nullptr;   // one button for each QRCaptive::Ask
	UPROPERTY() TObjectPtr<UTextBlock> NameText = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> TrustLabel = nullptr;
	UPROPERTY() TObjectPtr<UProgressBar> TrustBar = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> StatusText = nullptr;
	UPROPERTY() TObjectPtr<UScrollBox> SpeechScroll = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> SpeechText = nullptr;

	float RefreshIn = 0.0f;
	// They have their answer: the last words stay up for this long.
	float LingerFor = 0.0f;

	// The trade page.
	UPROPERTY() TObjectPtr<UWidget> TalkSheet = nullptr;
	UPROPERTY() TObjectPtr<UWidget> TradeSheet = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> TradeLabel = nullptr;     // the option on the talk page
	// What this camp asks of us right now (QRContractRules.h), if anything.
	UPROPERTY() TObjectPtr<UButton>    ContractButton = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> ContractLabel = nullptr;
	FName ContractAsked;
	UPROPERTY() TObjectPtr<UTextBlock> TradeTitle = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> StoresText = nullptr;
	UPROPERTY() TObjectPtr<UVerticalBox> PackRows = nullptr;
	UPROPERTY() TObjectPtr<UVerticalBox> ShelfRows = nullptr;
	UPROPERTY() TObjectPtr<UVerticalBox> GiveRows = nullptr;
	UPROPERTY() TObjectPtr<UVerticalBox> GetRows = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> SumText = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> NoteText = nullptr;
	UPROPERTY() TObjectPtr<UButton> DealButton = nullptr;
	UPROPERTY() TObjectPtr<UButton> GiftButton = nullptr;
	bool bTrading = false;
	bool bByFives = false;        // Shift was down when the button went down
	uint32 ShownState = 0;        // what the rows were built from
	TWeakObjectPtr<UQRColonyRelayComponent> Relay;
	FDelegateHandle AnswerHandle;

	void BuildTrade(UCanvasPanel* Canvas);
	void ShowTrade(bool bShow);
	void RefreshTrade(bool bForce);
	uint32 TradeState() const;
	UVerticalBox* TradeColumn(class UHorizontalBox* Into, const FString& Caption);
	void TradeRow(UVerticalBox* Into, const FString& Left, const FString& Right, int32 OneAction, const FGuid& Item);
	void TradeWords(UVerticalBox* Into, const FString& Words);
	void HandleAnswer(const FString& Message, bool bDone);

	UFUNCTION() void HandleTrade();
	UFUNCTION() void HandleDeal();
	UFUNCTION() void HandleGift();
	UFUNCTION() void HandleClear();
	UFUNCTION() void HandleBack();

	const AQRFactionCamp* Camp() const;
	void Greet(AQRNPCActor* Who);
	// The person the talk is with, while they still talk.
	const AQRNPCActor* Partner() const;
	void Say(const FString& Line);
	void RefreshStatus();
	UButton* AddOption(UVerticalBox* Column, const FText& Label);

	UFUNCTION() void HandleContract();
	UFUNCTION() void HandleWho();
	UFUNCTION() void HandleBye();
	UFUNCTION() void HandleTakeIn();
	UFUNCTION() void HandleSendOn();
};
