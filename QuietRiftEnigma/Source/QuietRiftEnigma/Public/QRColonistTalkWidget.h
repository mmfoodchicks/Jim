#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "QRColonistTalkWidget.generated.h"

class AQRNPCColonist;
class UTextBlock;
class UButton;
class UVerticalBox;
class UScrollBox;
class UProgressBar;

/**
 * F on a villager. A short menu built in C++ (no WBP needed):
 *
 *   Who are you?          -- name, story, what they need (a little trust, once a day)
 *   Give food             -- one food item from your pack
 *   Give them <need>      -- the thing they're short of (the big trust jump)
 *   Join my camp          -- works once they trust you; they follow you home
 *   Follow me / Wait here / Back to your routine
 *   Change job            -- colony members only
 *   Goodbye
 *
 * Buttons route through AQRCharacter::RequestColonistTalk (server RPC in
 * co-op); the colonist's reply comes back via ShowReply. Status lines
 * re-read the colonist's replicated state four times a second.
 */
UCLASS()
class QUIETRIFTENIGMA_API UQRColonistTalkWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UQRColonistTalkWidget(const FObjectInitializer& OI);

	UFUNCTION(BlueprintCallable, Category = "QR|UI")
	void Bind(AQRNPCColonist* InColonist);

	UFUNCTION(BlueprintCallable, Category = "QR|UI")
	void ShowReply(const FText& Reply);

	AQRNPCColonist* GetColonist() const { return Colonist.Get(); }

	// Closes the menu and hands input back to the game.
	UFUNCTION(BlueprintCallable, Category = "QR|UI")
	void Close();

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual FReply NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Key) override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	UPROPERTY()
	TWeakObjectPtr<AQRNPCColonist> Colonist;

	UPROPERTY() TObjectPtr<UTextBlock> Identity = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> TrustLabel = nullptr;
	UPROPERTY() TObjectPtr<UProgressBar> TrustBar = nullptr;
	UPROPERTY() TObjectPtr<UScrollBox> ReplyScroll = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> NameText   = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> StatusText = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> ReplyText  = nullptr;

	// Something they ask of you (UQRMissionQuests): the sheet with the answers.
	UPROPERTY() TObjectPtr<UButton> QuestButton    = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> QuestLabel  = nullptr;
	FName QuestAsked;
	UPROPERTY() TObjectPtr<UButton> ChatButton     = nullptr;
	UPROPERTY() TObjectPtr<UButton> FoodButton     = nullptr;
	UPROPERTY() TObjectPtr<UButton> NeedButton     = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> NeedLabel   = nullptr;
	UPROPERTY() TObjectPtr<UButton> JoinButton     = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> JoinLabel   = nullptr;
	UPROPERTY() TObjectPtr<UButton> FollowButton   = nullptr;
	UPROPERTY() TObjectPtr<UButton> WaitButton     = nullptr;
	UPROPERTY() TObjectPtr<UButton> ResumeButton   = nullptr;
	UPROPERTY() TObjectPtr<UButton> StayButton     = nullptr;
	UPROPERTY() TObjectPtr<UButton> KeepButton     = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> KeepLabel   = nullptr;
	UPROPERTY() TObjectPtr<UButton> RoleButton     = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> RoleLabel   = nullptr;
	// An engineer, and an eyepiece in the pack that still needs its lens.
	UPROPERTY() TObjectPtr<UButton> LensButton     = nullptr;
	UPROPERTY() TObjectPtr<UButton> ByeButton      = nullptr;

	int32 LastJoinState = INDEX_NONE;
	float RefreshAccum = 0.0f;

	UButton* AddOption(UVerticalBox* Column, const FText& Label, TObjectPtr<UTextBlock>* OutLabel = nullptr);
	void RefreshStatus();
	void Send(uint8 Cmd);

	UFUNCTION() void HandleQuest();
	UFUNCTION() void HandleChat();
	UFUNCTION() void HandleFood();
	UFUNCTION() void HandleNeed();
	UFUNCTION() void HandleJoin();
	UFUNCTION() void HandleFollow();
	UFUNCTION() void HandleWait();
	UFUNCTION() void HandleResume();
	UFUNCTION() void HandleStay();
	UFUNCTION() void HandleKeep();
	UFUNCTION() void HandleLens();
	UFUNCTION() void HandleRole();
	UFUNCTION() void HandleBye();
};
