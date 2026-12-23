#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Components/Button.h"
#include "QRLookRules.h"
#include "QRTypes.h"
#include "Styling/SlateBrush.h"
#include "QRCreatorWidget.generated.h"

class AQRCharacter;
class AQRLookStage;
class UBorder;
class UEditableTextBox;
class UQRCreatorWidget;
class UTextBlock;
class UVerticalBox;

// An arrow beside an answer, or one of the buttons under the list.
UCLASS()
class QUIETRIFTENIGMA_API UQRLookStepButton : public UButton
{
	GENERATED_BODY()

public:
	TWeakObjectPtr<UQRCreatorWidget> Home;
	int32 Line = 0;
	int32 By = 1;

	UFUNCTION() void Press();
};

// The picture of the person: drag to turn, wheel to come closer.
UCLASS()
class QUIETRIFTENIGMA_API UQRLookPicture : public UUserWidget
{
	GENERATED_BODY()

public:
	void Watch(AQRLookStage* NewStage);

protected:
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Cull,
		FSlateWindowElementList& Elements, int32 Layer, const FWidgetStyle& Style, bool bEnabled) const override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply NativeOnMouseButtonUp(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply NativeOnMouseMove(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply NativeOnMouseWheel(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual void NativeOnMouseCaptureLost(const FCaptureLostEvent& Event) override;

private:
	TWeakObjectPtr<AQRLookStage> Stage;
	UPROPERTY(Transient) FSlateBrush Film;
	bool bHeld = false;
};

/**
 * The character creator: name, pronouns, body, skin and clothes beside a
 * picture of the person that turns. It opens before a new game (main menu), for
 * a guest a world has never seen, and at a wash stand. What it offers is what
 * the packs in the project can show (QRAppearance::KitFor); with none of them
 * it is still a name and a Start button.
 *
 * Mouse: arrows beside each answer. Keyboard: up and down pick a line, left and
 * right change it, R is a surprise, Q and E turn the person, Enter is done, Esc
 * goes back.
 */
UCLASS()
class QUIETRIFTENIGMA_API UQRCreatorWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UQRCreatorWidget(const FObjectInitializer& OI);

	// Over the main menu. Start runs when the player is done; at once if the
	// screen cannot be made, so it never stands between a player and a game.
	static void OpenInMenu(APlayerController* PC, UUserWidget* Menu, const FString& StartLabel, FSimpleDelegate Start);

	// In the world, on the machine of the person it is about.
	static void OpenInWorld(AQRCharacter* Me, bool bFirstTime);

	// An arrow was pressed, by mouse or key.
	void StepLine(int32 Line, int32 By);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& Geometry, float DeltaSeconds) override;
	virtual FReply NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Key) override;
	virtual FReply NativeOnKeyDown(const FGeometry& Geometry, const FKeyEvent& Key) override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply NativeOnMouseWheel(const FGeometry& Geometry, const FPointerEvent& Event) override;

private:
	// The lines of the list: the name, the pronouns, then the rows of QRLook.
	enum ELine : int32 { NameLine, CalledLine, FirstRow, LineCount = FirstRow + QRLook::Rows };
	// Buttons under the list, as lines past the end of it.
	enum EDeed : int32 { Surprise = LineCount, Leave, Finish };

	QRLook::Choice Choice;
	EQRPronouns Called = EQRPronouns::They;
	QRLook::Kit Kits[2];
	bool bKitKnown[2] = { false, false };
	int32 At = CalledLine;
	bool bInWorld = false;
	bool bFirst = false;
	bool bAskName = true;
	bool bRolledName = false;
	FString GivenName;
	FString FinishLabel;
	FString LeaveLabel;
	FSimpleDelegate OnStart;
	TWeakObjectPtr<UUserWidget> Below;
	TWeakObjectPtr<AQRCharacter> Person;

	UPROPERTY(Transient) TObjectPtr<AQRLookStage> Stage;
	UPROPERTY() TObjectPtr<UQRLookPicture> Picture;
	UPROPERTY() TObjectPtr<UTextBlock> NoPicture;
	UPROPERTY() TObjectPtr<UTextBlock> Note;
	UPROPERTY() TObjectPtr<UTextBlock> ClothesHead;
	UPROPERTY() TObjectPtr<UEditableTextBox> NameBox;
	UPROPERTY() TArray<TObjectPtr<UBorder>> LineBoxes;
	UPROPERTY() TArray<TObjectPtr<UTextBlock>> LineAnswers;
	UPROPERTY() TArray<TObjectPtr<UBorder>> LineSwatches;

	const QRLook::Kit& KitNow();
	bool LineShown(int32 Line);
	bool TypingName() const;
	void AddLine(UVerticalBox* List, int32 Line, const FString& LineCaption);
	void Refresh(bool bDress);
	void MoveTo(int32 Line);
	void Move(int32 By);
	void Roll();
	void Done(bool bKeep);
	FQRPlayerIdentity Identity() const;
};
