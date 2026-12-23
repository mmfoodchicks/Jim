#include "QRCreatorWidget.h"
#include "QRCharacter.h"
#include "QRFieldMenu.h"
#include "QRKeys.h"
#include "QRLookStage.h"
#include "QRNPCAppearance.h"
#include "QRPlayerLook.h"
#include "QRSurvivalComponent.h"
#include "QRUIInput.h"
#include "QRUISound.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/ButtonSlot.h"
#include "Components/CanvasPanel.h"
#include "Components/EditableTextBox.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/ScrollBox.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/TextureRenderTarget2D.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "HAL/PlatformTime.h"
#include "InputCoreTypes.h"
#include "Rendering/DrawElements.h"

namespace QRCreatorLocal
{
	constexpr float SheetW = 1120.f, SheetH = 700.f;
	constexpr float PictureW = 400.f, PictureH = 600.f;   // two to three, as the picture is taken
	constexpr int32 MenuLayer = 20;     // over the main menu and its settings
	constexpr int32 WorldLayer = 230;   // over the panels it can be opened from

	// One a screen.
	static TWeakObjectPtr<UQRCreatorWidget> Up;

	static const TCHAR* Pronoun(EQRPronouns P)
	{
		return P == EQRPronouns::He ? TEXT("He") : P == EQRPronouns::She ? TEXT("She") : TEXT("They");
	}

	static FString Text(const char* Utf8) { return FString(UTF8_TO_TCHAR(Utf8)); }

	static uint32 FreshSeed() { return uint32(FMath::Rand()) * 65539u + uint32(FPlatformTime::Cycles()); }

	static FLinearColor Swatch(const QRLook::Rgb& C, bool bDisplay)
	{
		const FLinearColor Raw(C.R, C.G, C.B);
		return bDisplay ? FLinearColor(FMath::Pow(Raw.R, 2.2f), FMath::Pow(Raw.G, 2.2f), FMath::Pow(Raw.B, 2.2f)) : Raw;
	}
}

void UQRLookStepButton::Press()
{
	if (UQRCreatorWidget* Mine = Home.Get()) Mine->StepLine(Line, By);
}

// ── The picture ──────────────────────────────────────

void UQRLookPicture::Watch(AQRLookStage* NewStage)
{
	Stage = NewStage;
	Film = FSlateBrush();
	Film.DrawAs = ESlateBrushDrawType::Image;
	Film.Tiling = ESlateBrushTileType::NoTile;
	UTextureRenderTarget2D* Taken = NewStage ? NewStage->Picture() : nullptr;
	Film.SetResourceObject(Taken);
	if (Taken) Film.ImageSize = FVector2D(Taken->SizeX, Taken->SizeY);
}

int32 UQRLookPicture::NativePaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Cull,
	FSlateWindowElementList& Elements, int32 Layer, const FWidgetStyle& Style, bool bEnabled) const
{
	Layer = Super::NativePaint(Args, Geometry, Cull, Elements, Layer, Style, bEnabled);
	const AQRLookStage* Seen = Stage.Get();
	if (!Seen || !Seen->HasBody() || !Film.GetResourceObject()) return Layer;
	// What a scene capture leaves in the alpha channel is not opacity.
	FSlateDrawElement::MakeBox(Elements, Layer + 1, Geometry.ToPaintGeometry(), &Film,
		ESlateDrawEffect::IgnoreTextureAlpha, FLinearColor::White * Style.GetColorAndOpacityTint());
	return Layer + 1;
}

FReply UQRLookPicture::NativeOnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event)
{
	if (Event.GetEffectingButton() != EKeys::LeftMouseButton) return FReply::Handled();
	bHeld = true;
	return FReply::Handled().CaptureMouse(TakeWidget());
}

FReply UQRLookPicture::NativeOnMouseButtonUp(const FGeometry& Geometry, const FPointerEvent& Event)
{
	if (Event.GetEffectingButton() != EKeys::LeftMouseButton || !bHeld) return FReply::Handled();
	bHeld = false;
	return FReply::Handled().ReleaseMouseCapture();
}

FReply UQRLookPicture::NativeOnMouseMove(const FGeometry& Geometry, const FPointerEvent& Event)
{
	if (!bHeld) return FReply::Unhandled();
	if (AQRLookStage* Seen = Stage.Get())
	{
		const double Wide = FMath::Max(1.0, Geometry.GetAbsoluteSize().X);
		Seen->Turn(float(-240.0 * Event.GetCursorDelta().X / Wide));
	}
	return FReply::Handled();
}

FReply UQRLookPicture::NativeOnMouseWheel(const FGeometry& Geometry, const FPointerEvent& Event)
{
	if (AQRLookStage* Seen = Stage.Get()) Seen->GoCloser(Seen->Closeness() + .25f * Event.GetWheelDelta());
	return FReply::Handled();
}

void UQRLookPicture::NativeOnMouseCaptureLost(const FCaptureLostEvent& Event)
{
	Super::NativeOnMouseCaptureLost(Event);
	bHeld = false;
}

// ── Opening it ──────────────────────────────────────

UQRCreatorWidget::UQRCreatorWidget(const FObjectInitializer& OI)
	: Super(OI)
{
	SetIsFocusable(true);
}

void UQRCreatorWidget::OpenInMenu(APlayerController* PC, UUserWidget* Menu, const FString& StartLabel, FSimpleDelegate Start)
{
	if (QRCreatorLocal::Up.IsValid() && QRCreatorLocal::Up->IsInViewport()) return;
	UQRCreatorWidget* Panel = PC ? CreateWidget<UQRCreatorWidget>(PC, UQRCreatorWidget::StaticClass()) : nullptr;
	if (!Panel)
	{
		Start.ExecuteIfBound();
		return;
	}
	QRCreatorLocal::Up = Panel;
	Panel->OnStart = Start;
	Panel->Below = Menu;
	Panel->bFirst = true;
	Panel->FinishLabel = StartLabel;
	Panel->LeaveLabel = TEXT("Back");
	if (const UQRLookMemory* Memory = UQRLookMemory::Get(PC))
	{
		Panel->Choice = QRAppearance::ChoiceOf(Memory->Look());
		Panel->Called = Memory->Identity().Pronouns;
		Panel->GivenName = Memory->Identity().DisplayName;
	}
	Panel->AddToViewport(QRCreatorLocal::MenuLayer);
	Panel->SetUserFocus(PC);
}

void UQRCreatorWidget::OpenInWorld(AQRCharacter* Me, bool bFirstTime)
{
	APlayerController* PC = Me ? Cast<APlayerController>(Me->GetController()) : nullptr;
	if (!PC || !PC->IsLocalController() || !Me->LookComp || Me->GetTopOpenModal()) return;
	if (QRCreatorLocal::Up.IsValid() && QRCreatorLocal::Up->IsInViewport()) return;
	UQRCreatorWidget* Panel = CreateWidget<UQRCreatorWidget>(PC, UQRCreatorWidget::StaticClass());
	if (!Panel) return;
	QRCreatorLocal::Up = Panel;
	Panel->bInWorld = true;
	Panel->bFirst = bFirstTime;
	Panel->Person = Me;
	Panel->FinishLabel = bFirstTime ? TEXT("This is me") : TEXT("Done");
	Panel->LeaveLabel = bFirstTime ? TEXT("Later") : TEXT("As it was");

	const UQRLookMemory* Memory = UQRLookMemory::Get(Me);
	const bool bRemembered = bFirstTime && Memory && Memory->HasLook();
	Panel->Choice = QRAppearance::ChoiceOf(bRemembered ? Memory->Look() : Me->LookComp->Look());
	Panel->Called = bRemembered ? Memory->Identity().Pronouns : Me->PlayerIdentity.Pronouns;
	Panel->GivenName = Me->PlayerIdentity.DisplayName;
	if (Panel->GivenName.IsEmpty() && bFirstTime)
	{
		const APlayerState* State = Me->GetPlayerState();
		Panel->GivenName = UQRLookComponent::CleanName(State ? State->GetPlayerName() : FString());
	}
	// A name is given once: tame animals and the others know you by it.
	Panel->bAskName = bFirstTime || Panel->GivenName.IsEmpty();
	Panel->AddToViewport(QRCreatorLocal::WorldLayer);
	QRUIInput::EnterUI(PC, Panel);
}

// ── The sheet ───────────────────────────────────────

void UQRCreatorWidget::AddLine(UVerticalBox* List, int32 Line, const FString& LineCaption)
{
	UBorder* Box = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	Box->SetPadding(FMargin(10.f, 3.f));
	List->AddChildToVerticalBox(Box)->SetPadding(FMargin(0.f, 1.f, 8.f, 1.f));
	LineBoxes[Line] = Box;
	UHorizontalBox* Across = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	Box->SetContent(Across);

	const auto Words = [this](int32 Size, FLinearColor Tint)
	{
		UTextBlock* T = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		QRFieldUI::Type(T, Size, Tint);
		return T;
	};
	UTextBlock* Asked = Words(13, QRFieldUI::Soft);
	Asked->SetText(FText::FromString(LineCaption));
	USizeBox* AskedBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	AskedBox->SetWidthOverride(168.f);
	AskedBox->SetContent(Asked);
	Across->AddChildToHorizontalBox(AskedBox)->SetVerticalAlignment(VAlign_Center);

	if (Line == NameLine)
	{
		NameBox = WidgetTree->ConstructWidget<UEditableTextBox>(UEditableTextBox::StaticClass());
		NameBox->SetHintText(FText::FromString(TEXT("What people call you")));
		NameBox->SetText(FText::FromString(GivenName));
		USizeBox* Tall = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		Tall->SetHeightOverride(34.f);
		Tall->SetContent(NameBox);
		Across->AddChildToHorizontalBox(Tall)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		return;
	}

	const auto Arrow = [this, Across, &Words, Line](const TCHAR* Sign, int32 By)
	{
		UQRLookStepButton* B = WidgetTree->ConstructWidget<UQRLookStepButton>(UQRLookStepButton::StaticClass());
		B->Home = this;
		B->Line = Line;
		B->By = By;
		QRFieldUI::Style(B, QRFieldUI::Well, 14.f, 4.f);
		UTextBlock* T = Words(14, QRFieldUI::Ice);
		T->SetText(FText::FromString(Sign));
		B->AddChild(T);
		B->OnClicked.AddDynamic(B, &UQRLookStepButton::Press);
		Across->AddChildToHorizontalBox(B)->SetVerticalAlignment(VAlign_Center);
	};
	Arrow(TEXT("<"), -1);

	USizeBox* Chip = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	Chip->SetWidthOverride(18.f);
	Chip->SetHeightOverride(18.f);
	UBorder* Tone = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	Chip->SetContent(Tone);
	LineSwatches[Line] = Tone;
	UHorizontalBoxSlot* ChipPlace = Across->AddChildToHorizontalBox(Chip);
	ChipPlace->SetPadding(FMargin(14.f, 0.f, 0.f, 0.f));
	ChipPlace->SetVerticalAlignment(VAlign_Center);

	LineAnswers[Line] = Words(15, QRFieldUI::Paper);
	UHorizontalBoxSlot* AnswerPlace = Across->AddChildToHorizontalBox(LineAnswers[Line]);
	AnswerPlace->SetPadding(FMargin(10.f, 0.f));
	AnswerPlace->SetVerticalAlignment(VAlign_Center);
	AnswerPlace->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	Arrow(TEXT(">"), 1);
}

TSharedRef<SWidget> UQRCreatorWidget::RebuildWidget()
{
	if (!WidgetTree->RootWidget)
	{
		using namespace QRFieldUI;
		LineBoxes.SetNum(LineCount);
		LineAnswers.SetNum(LineCount);
		LineSwatches.SetNum(LineCount);

		UCanvasPanel* Canvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
		WidgetTree->RootWidget = Canvas;
		Canvas->SetVisibility(ESlateVisibility::Visible);   // nothing behind it is clicked
		Shade(WidgetTree, Canvas);
		UBorder* Panel = Sheet(WidgetTree, Canvas, QRCreatorLocal::SheetW, QRCreatorLocal::SheetH, HAlign_Center, 24.f);
		UHorizontalBox* Halves = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		Panel->SetContent(Halves);

		// Left: the person.
		UVerticalBox* Left = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		Halves->AddChildToHorizontalBox(Left)->SetPadding(FMargin(0.f, 0.f, 26.f, 0.f));
		USizeBox* Frame = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		Frame->SetWidthOverride(QRCreatorLocal::PictureW);
		Frame->SetHeightOverride(QRCreatorLocal::PictureH);
		Left->AddChildToVerticalBox(Frame);
		UBorder* Ground = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Ground->SetBrushColor(FLinearColor(0.f, 0.f, 0.f, 1.f));
		Ground->SetPadding(FMargin(0.f));
		Frame->SetContent(Ground);
		UOverlay* Stack = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass());
		Ground->SetContent(Stack);
		Ground->SetHorizontalAlignment(HAlign_Fill);
		Ground->SetVerticalAlignment(VAlign_Fill);
		Picture = WidgetTree->ConstructWidget<UQRLookPicture>(UQRLookPicture::StaticClass());
		Picture->SetVisibility(ESlateVisibility::Visible);   // a user widget lets the mouse through otherwise
		UOverlaySlot* PicturePlace = Stack->AddChildToOverlay(Picture);
		PicturePlace->SetHorizontalAlignment(HAlign_Fill);
		PicturePlace->SetVerticalAlignment(VAlign_Fill);
		NoPicture = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		Type(NoPicture, 13, Soft);
		NoPicture->SetAutoWrapText(true);
		NoPicture->SetText(FText::FromString(TEXT("No picture here: this copy of the game has no character models. You can start all the same.")));
		UOverlaySlot* NonePlace = Stack->AddChildToOverlay(NoPicture);
		NonePlace->SetPadding(FMargin(30.f));
		NonePlace->SetVerticalAlignment(VAlign_Center);
		Line(WidgetTree, Left, TEXT("Drag to turn, wheel to come closer"), 11, Soft)->SetJustification(ETextJustify::Center);

		// Right: the questions.
		UVerticalBox* Right = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		Halves->AddChildToHorizontalBox(Right)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		Line(WidgetTree, Right, bInWorld && !bFirst ? TEXT("THE MIRROR") : TEXT("BEFORE YOU WAKE"), 11, Ice, 145, 3.f);
		Line(WidgetTree, Right, bInWorld && !bFirst ? TEXT("How do you look?") : TEXT("Who are you?"), 25, Paper, 0, 10.f);

		UScrollBox* Scroll = WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass());
		Right->AddChildToVerticalBox(Scroll)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		UVerticalBox* List = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		Scroll->AddChild(List);
		if (bAskName) AddLine(List, NameLine, TEXT("Name"));
		AddLine(List, CalledLine, TEXT("People say"));
		for (int32 Row = 0; Row < QRLook::Rows; ++Row)
		{
			if (QRLook::Row(Row) == QRLook::Row::Shirt)
			{
				ClothesHead = Line(WidgetTree, List, TEXT("CLOTHES"), 11, Ice, 145);
				CastChecked<UVerticalBoxSlot>(ClothesHead->Slot)->SetPadding(FMargin(10.f, 10.f, 0.f, 4.f));
			}
			AddLine(List, FirstRow + Row, QRCreatorLocal::Text(QRLook::Caption(QRLook::Row(Row))));
		}

		Note = QRFieldMenu::Wrap(WidgetTree, Right, TEXT(""), 12, Dawn, 8.f);
		UHorizontalBox* Deeds = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		Right->AddChildToVerticalBox(Deeds);
		const auto Deed = [this, Deeds](const FString& DeedLabel, int32 Which, FLinearColor Tint, float Share)
		{
			UQRLookStepButton* B = WidgetTree->ConstructWidget<UQRLookStepButton>(UQRLookStepButton::StaticClass());
			B->Home = this;
			B->Line = Which;
			QRFieldUI::Style(B, Tint, 16.f, 12.f);
			UTextBlock* T = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
			QRFieldUI::Type(T, 15, QRFieldUI::Paper);
			T->SetText(FText::FromString(DeedLabel));
			T->SetJustification(ETextJustify::Center);
			CastChecked<UButtonSlot>(B->AddChild(T))->SetHorizontalAlignment(HAlign_Fill);
			B->OnClicked.AddDynamic(B, &UQRLookStepButton::Press);
			UHorizontalBoxSlot* Place = Deeds->AddChildToHorizontalBox(B);
			FSlateChildSize Size(ESlateSizeRule::Fill);
			Size.Value = Share;
			Place->SetSize(Size);
			Place->SetPadding(FMargin(0.f, 0.f, 8.f, 0.f));
		};
		Deed(TEXT("Surprise me  (R)"), Surprise, Well, 1.f);
		Deed(LeaveLabel + TEXT("  (Esc)"), Leave, Well, .8f);
		Deed(FinishLabel + TEXT("  (Enter)"), Finish, Action, 1.3f);
	}
	return Super::RebuildWidget();
}

void UQRCreatorWidget::NativeConstruct()
{
	Super::NativeConstruct();
	if (!Stage) Stage = AQRLookStage::Open(this);
	Refresh(/*bDress*/ true);
	if (Picture) Picture->Watch(Stage);
}

void UQRCreatorWidget::NativeDestruct()
{
	if (IsValid(Stage)) Stage->Destroy();
	Stage = nullptr;
	Super::NativeDestruct();
}

void UQRCreatorWidget::NativeTick(const FGeometry& Geometry, float DeltaSeconds)
{
	Super::NativeTick(Geometry, DeltaSeconds);
	if (!bInWorld) return;
	const AQRCharacter* Me = Person.Get();
	if (!Me || (Me->Survival && Me->Survival->bIsDead)) Done(/*bKeep*/ false);
}

// ── The answers ──────────────────────────────────────

const QRLook::Kit& UQRCreatorWidget::KitNow()
{
	const int32 Body = FMath::Clamp(Choice.Body, 0, 1);
	if (!bKitKnown[Body])
	{
		Kits[Body] = QRAppearance::KitFor(Body ? EQRBodyType::Feminine : EQRBodyType::Masculine, GetWorld());
		bKitKnown[Body] = true;
	}
	return Kits[Body];
}

bool UQRCreatorWidget::LineShown(int32 Line)
{
	if (Line == NameLine) return bAskName;
	if (Line == CalledLine) return true;
	return Line >= FirstRow && Line < LineCount && QRLook::Shown(QRLook::Row(Line - FirstRow), KitNow());
}

bool UQRCreatorWidget::TypingName() const
{
	return NameBox && (NameBox->HasKeyboardFocus() || NameBox->HasFocusedDescendants());
}

void UQRCreatorWidget::Refresh(bool bDress)
{
	const QRLook::Kit& Kit = KitNow();
	if (!LineShown(At)) At = CalledLine;
	bool bClothes = false;
	for (int32 Line = 0; Line < LineCount; ++Line)
	{
		UBorder* Box = LineBoxes.IsValidIndex(Line) ? LineBoxes[Line].Get() : nullptr;
		if (!Box) continue;
		const bool bShow = LineShown(Line);
		Box->SetVisibility(bShow ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
		if (!bShow) continue;
		Box->SetBrushColor(Line == At && Line != NameLine ? QRFieldUI::Action : QRFieldUI::Well);
		if (Line == NameLine) continue;
		FString Answer;
		QRLook::Rgb Tone{};
		bool bDisplay = false, bTone = false;
		if (Line == CalledLine) Answer = QRCreatorLocal::Pronoun(Called);
		else
		{
			const QRLook::Row Row = QRLook::Row(Line - FirstRow);
			bClothes |= Row >= QRLook::Row::Shirt;
			Answer = QRCreatorLocal::Text(QRLook::Answer(Choice, Row, Kit).c_str());
			bTone = QRLook::ColourOf(Choice, Row, Tone, bDisplay);
		}
		LineAnswers[Line]->SetText(FText::FromString(Answer));
		LineSwatches[Line]->SetVisibility(bTone ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
		if (bTone) LineSwatches[Line]->SetBrushColor(QRCreatorLocal::Swatch(Tone, bDisplay));
	}
	if (ClothesHead) ClothesHead->SetVisibility(bClothes ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);

	if (Stage && bDress) Stage->Show(QRAppearance::LookOf(Choice));
	const bool bPicture = Stage && Stage->HasBody();
	if (NoPicture) NoPicture->SetVisibility(bPicture ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	if (Stage)
	{
		const bool bFace = At >= FirstRow && QRLook::OfTheFace(QRLook::Row(At - FirstRow));
		Stage->GoCloser(bFace ? 1.f : 0.f);
	}

	FString Words;
	if (Kit.Bodies > 0 && !Kit.Dressed)
	{
		Words = Choice.Body == 1
			? TEXT("The clothes for this build are not made yet. A plain figure stands in, for the others in the game as well.")
			: TEXT("The clothes are missing from this copy of the game. A plain figure stands in.");
	}
#if !UE_BUILD_SHIPPING
	else if (Kit.Dressed && Choice.Body == 0 && !Kit.ShirtDye)
	{
		Words = TEXT("The colours are missing: run qr_setup_characters.run() once in the editor.");
	}
#endif
	else if (bInWorld && bFirst) Words = TEXT("The world does not wait: you stand beside your host while you choose.");
	if (Note)
	{
		Note->SetText(FText::FromString(Words));
		Note->SetVisibility(Words.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	}
}

void UQRCreatorWidget::StepLine(int32 Line, int32 By)
{
	if (Line == Surprise) { Roll(); return; }
	if (Line == Leave)    { Done(false); return; }
	if (Line == Finish)   { Done(true); return; }
	if (!LineShown(Line) || Line == NameLine) return;
	QRUISound::PlayClick(this);
	At = Line;
	const bool bBody = Line >= FirstRow;
	if (bBody) QRLook::Step(Choice, QRLook::Row(Line - FirstRow), By, KitNow());
	else Called = EQRPronouns((int32(Called) + By + 3) % 3);
	Refresh(bBody);
	SetKeyboardFocus();
}

void UQRCreatorWidget::MoveTo(int32 Line)
{
	At = Line;
	if (Line == NameLine && NameBox) NameBox->SetKeyboardFocus();
	else SetKeyboardFocus();
	Refresh(/*bDress*/ false);
	if (LineBoxes[Line])
	{
		if (UScrollBox* Scroll = Cast<UScrollBox>(LineBoxes[Line]->GetParent() ? LineBoxes[Line]->GetParent()->GetParent() : nullptr))
			Scroll->ScrollWidgetIntoView(LineBoxes[Line], /*AnimateScroll*/ true);
	}
}

void UQRCreatorWidget::Move(int32 By)
{
	int32 Line = TypingName() ? int32(NameLine) : At;
	for (int32 Tries = 0; Tries < LineCount; ++Tries)
	{
		Line = (Line + By + LineCount) % LineCount;
		if (LineShown(Line)) break;
	}
	MoveTo(Line);
}

void UQRCreatorWidget::Roll()
{
	QRUISound::PlayClick(this);
	const uint32 Seed = QRCreatorLocal::FreshSeed();
	// The build first: what else there is depends on it.
	QRLook::Roll(Choice, KitNow(), Seed);
	QRLook::Roll(Choice, KitNow(), Seed + 1u);
	// A typed name is never touched.
	if (NameBox && (bRolledName || NameBox->GetText().ToString().TrimStartAndEnd().IsEmpty()))
	{
		NameBox->SetText(FText::FromString(QRCreatorLocal::Text(QRLook::NameFor(Seed))));
		bRolledName = true;
	}
	Refresh(/*bDress*/ true);
	SetKeyboardFocus();
}

FQRPlayerIdentity UQRCreatorWidget::Identity() const
{
	FQRPlayerIdentity Out;
	Out.DisplayName = NameBox ? UQRLookComponent::CleanName(NameBox->GetText().ToString()) : GivenName;
	Out.Pronouns = Called;
	return Out;
}

void UQRCreatorWidget::Done(bool bKeep)
{
	if (!IsInViewport()) return;
	APlayerController* PC = GetOwningPlayer();
	const FQRCharacterAppearance Look = QRAppearance::LookOf(Choice);
	if (bKeep) QRUISound::PlayConfirm(this);
	else QRUISound::PlayClick(this);

	if (bInWorld)
	{
		AQRCharacter* Me = Person.Get();
		if (bKeep && Me && Me->LookComp) Me->LookComp->Choose(Look, Identity());
		RemoveFromParent();
		QRUIInput::ReturnToGame(PC);
		return;
	}
	const FSimpleDelegate Start = OnStart;
	if (bKeep)
	{
		if (UQRLookMemory* Memory = UQRLookMemory::Get(this)) Memory->Keep(Look, Identity());
	}
	UUserWidget* Menu = Below.Get();
	RemoveFromParent();
	if (Menu && PC) Menu->SetUserFocus(PC);
	if (bKeep) Start.ExecuteIfBound();
}

// ── The hands on it ────────────────────────────────────

FReply UQRCreatorWidget::NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Key)
{
	const FKey K = Key.GetKey();
	if (K == EKeys::Escape)
	{
		if (!Key.IsRepeat()) Done(/*bKeep*/ false);
		return FReply::Handled();
	}
	if (K == EKeys::Up || K == EKeys::Down || K == EKeys::Tab)
	{
		Move(K == EKeys::Up || (K == EKeys::Tab && Key.IsShiftDown()) ? -1 : 1);
		return FReply::Handled();
	}
	if (TypingName())
	{
		// Enter is done with the name, not with the person.
		if (K != EKeys::Enter) return Super::NativeOnPreviewKeyDown(Geometry, Key);
		if (!Key.IsRepeat()) Move(1);
		return FReply::Handled();
	}
	if (K == EKeys::Left || K == QRKeys::Of(EQRKey::Left))       StepLine(At, -1);
	else if (K == EKeys::Right || K == QRKeys::Of(EQRKey::Right)) StepLine(At, 1);
	else if (K == QRKeys::Of(EQRKey::Forward))                      Move(-1);
	else if (K == QRKeys::Of(EQRKey::Back))                      Move(1);
	else if (K == EKeys::Q || K == EKeys::E)     { if (Stage) Stage->Turn(K == EKeys::Q ? -15.f : 15.f); }
	else if (K == EKeys::R)                      { if (!Key.IsRepeat()) Roll(); }
	else if (K == EKeys::Enter)                  { if (!Key.IsRepeat()) Done(/*bKeep*/ true); }
	else return Super::NativeOnPreviewKeyDown(Geometry, Key);
	return FReply::Handled();
}

FReply UQRCreatorWidget::NativeOnKeyDown(const FGeometry& Geometry, const FKeyEvent& Key)
{
	// Nothing pressed here reaches the game behind it.
	return FReply::Handled();
}

FReply UQRCreatorWidget::NativeOnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event)
{
	return FReply::Handled();
}

FReply UQRCreatorWidget::NativeOnMouseWheel(const FGeometry& Geometry, const FPointerEvent& Event)
{
	return FReply::Handled();
}
