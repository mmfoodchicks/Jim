#include "QRHotbarHUDWidget.h"
#include "QRCharacter.h"
#include "QRColonyBoardComponent.h"
#include "QRInventoryComponent.h"
#include "QRMountHusbandryComponent.h"
#include "QRFieldUI.h"
#include "Components/ProgressBar.h"
#include "QRItemPresentation.h"
#include "QRHotbarComponent.h"
#include "QRItemInstance.h"
#include "QRItemDefinition.h"
#include "QRKeys.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Border.h"
#include "Components/TextBlock.h"
#include "Components/SizeBox.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Engine/Texture2D.h"

UQRHotbarHUDWidget::UQRHotbarHUDWidget(const FObjectInitializer& OI)
	: Super(OI)
{
}

TSharedRef<SWidget> UQRHotbarHUDWidget::RebuildWidget()
{
	if (!WidgetTree->RootWidget)
	{
		UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Root"));
		WidgetTree->RootWidget = Root;

		UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("HotbarRow"));

		auto* Stack = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		NightLine = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		QRFieldUI::Type(NightLine,14,QRFieldUI::Paper,20);
		NightLine->SetJustification(ETextJustify::Center);
		NightLine->SetVisibility(ESlateVisibility::Collapsed);
		auto* NightSlot = Stack->AddChildToVerticalBox(NightLine);
		NightSlot->SetHorizontalAlignment(HAlign_Center);
		NightSlot->SetPadding(FMargin(0,0,0,10));
		auto* Reach = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		ReachName = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		QRFieldUI::Type(ReachName,13,QRFieldUI::Paper,15);
		ReachName->SetJustification(ETextJustify::Center);
		Reach->AddChildToVerticalBox(ReachName)->SetPadding(FMargin(0,0,0,4));
		auto* ReachTrack = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		ReachTrack->SetWidthOverride(QRFieldGeometry::BeltWidth*.36f);
		ReachTrack->SetHeightOverride(6.f);
		ReachBar = WidgetTree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass());
		ReachBar->SetFillColorAndOpacity(QRFieldUI::Dawn);
		ReachTrack->SetContent(ReachBar);
		Reach->AddChildToVerticalBox(ReachTrack)->SetHorizontalAlignment(HAlign_Center);
		Reach->SetVisibility(ESlateVisibility::Collapsed);
		ReachBox = Reach;
		auto* ReachSlot = Stack->AddChildToVerticalBox(Reach);
		ReachSlot->SetHorizontalAlignment(HAlign_Center);
		ReachSlot->SetPadding(FMargin(0,0,0,8));
		auto* Caption = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Caption->SetBrushColor(QRFieldUI::Ink);
		Caption->SetPadding(FMargin(12,4));
		ActiveName = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		QRFieldUI::Type(ActiveName,13,QRFieldUI::Dawn,15);
		ActiveName->SetJustification(ETextJustify::Center);
		ActiveName->SetAutoWrapText(true);
		auto* Limit = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		Limit->SetMaxDesiredWidth(570);
		Limit->SetContent(ActiveName);
		Caption->SetContent(Limit);
		Caption->SetVisibility(ESlateVisibility::Collapsed);
		ActiveCaption = Caption;
		auto* CaptionSlot = Stack->AddChildToVerticalBox(Caption);
		CaptionSlot->SetHorizontalAlignment(HAlign_Center);
		CaptionSlot->SetPadding(FMargin(0,0,0,6));
		auto* BreathTrack = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		BreathTrack->SetWidthOverride(QRFieldGeometry::BeltWidth*.36f);
		BreathTrack->SetHeightOverride(4.f);
		BreathBar = WidgetTree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass());
		BreathBar->SetVisibility(ESlateVisibility::Hidden);   // keeps its place, so the bar below never moves
		BreathTrack->SetContent(BreathBar);
		auto* BreathSlot = Stack->AddChildToVerticalBox(BreathTrack);
		BreathSlot->SetHorizontalAlignment(HAlign_Center);
		BreathSlot->SetPadding(FMargin(0,0,0,6));
		Stack->AddChildToVerticalBox(Row);

		SlotBorders.Reset();
		SlotLabels.Reset();
		SlotIcons.Reset();
		SlotKeys.Reset();
		SlotLines.Reset();
		WearBars.Reset();
		for (int32 I=0; I<9; ++I)
		{
			auto* Tile = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
			Tile->SetWidthOverride(QRFieldGeometry::Tile);
			Tile->SetHeightOverride(QRFieldGeometry::Tile);
			auto* Border = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
			Border->SetBrushColor(QRFieldUI::Glass);
			Border->SetPadding(FMargin(0));
			Border->SetClipping(EWidgetClipping::ClipToBounds);
			Tile->SetContent(Border);
			Row->AddChildToHorizontalBox(Tile)->SetPadding(FMargin(QRFieldGeometry::Gap*.5f,0));

			auto* Cell = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass());
			Border->SetContent(Cell);
			auto Place = [&](UWidget* Content, EHorizontalAlignment X, EVerticalAlignment Y, FMargin CellInset)
			{
				auto* Layer = Cell->AddChildToOverlay(Content);
				Layer->SetHorizontalAlignment(X);
				Layer->SetVerticalAlignment(Y);
				Layer->SetPadding(CellInset);
			};
			auto* Line = QRFieldUI::Rule(WidgetTree,QRFieldUI::Dawn,4);
			Place(Line,HAlign_Fill,VAlign_Top,FMargin(0));
			SlotLines.Add(Line);

			auto* Key = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
			Key->SetText(FText::AsNumber(I+1));
			Place(Key,HAlign_Left,VAlign_Top,FMargin(5,4,0,0));
			SlotKeys.Add(Key);

			auto* Frame = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
			Frame->SetWidthOverride(QRFieldGeometry::IconSize);
			Frame->SetHeightOverride(QRFieldGeometry::IconSize);
			auto* Icon = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
			Frame->SetContent(Icon);
			Place(Frame,HAlign_Center,VAlign_Top,FMargin(6,9,0,0));
			SlotIcons.Add(Icon);

			auto* Label = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
			auto* Footer = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
			Footer->SetHeightOverride(QRFieldGeometry::Footer);
			Footer->SetContent(QRFieldUI::FitLine(WidgetTree,Label,HAlign_Center));
			Place(Footer,HAlign_Fill,VAlign_Bottom,FMargin(3,0,3,6));
			SlotLabels.Add(Label);
			auto* Track = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
			Track->SetHeightOverride(4.f);
			auto* Wear = WidgetTree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass());
			Track->SetContent(Wear);
			Place(Track,HAlign_Fill,VAlign_Bottom,FMargin(4,0,4,1));
			WearBars.Add(Wear);
			SlotBorders.Add(Border);
		}
		RefreshAll();
		QRFieldUI::Dock(WidgetTree,Root,Stack,QRFieldGeometry::Belt,HAlign_Center,VAlign_Bottom);
	}

	return Super::RebuildWidget();
}

void UQRHotbarHUDWidget::NativeTick(const FGeometry& InGeometry, float DeltaTime)
{
	Super::NativeTick(InGeometry,DeltaTime);
	UpdateDrawIndicator();
	UpdateBreath();
	UpdateReach();
	UpdateNight();
	WearElapsed += DeltaTime;
	if (!Hotbar || WearElapsed < .25f) return;
	WearElapsed = 0.f;
	for (int32 I=0; I<WearBars.Num(); ++I)
	{
		const bool bWasEmpty = WearBars[I]->GetPercent()<=0.f;
		UpdateWear(I);
		if (bWasEmpty != (WearBars[I]->GetPercent()<=0.f)) RefreshSlot(I);
	}
}

void UQRHotbarHUDWidget::UpdateDrawIndicator()
{
	// Follows the hotbar's actual swap (the item lowering, then the new
	// one rising), not a timer of its own: full when the item is up.
	const float Progress = Hotbar ? Hotbar->GetSwapProgress() : -1.f;
	const int32 Shown = (Hotbar && Progress >= 0.f) ? Hotbar->GetDisplaySlot() : -1;
	if (Shown < 0 && DrawSlot < 0) return;
	for (int32 I=0; I<SlotLines.Num(); ++I)
	{
		USizeBox* Rule = SlotLines[I].Get();
		if (!Rule) continue;
		const float Fill = I==Shown ? FMath::Clamp(Progress,.04f,1.f) : 1.f;
		Rule->SetRenderTransformPivot(FVector2D(0.f,.5f));
		Rule->SetRenderScale(FVector2D(Fill,1.f));
	}
	DrawSlot = Shown;
}

void UQRHotbarHUDWidget::UpdateBreath()
{
	const auto* Player = Cast<AQRCharacter>(GetOwningPlayerPawn());
	if (!BreathBar || !Player) return;
	const auto& Breath = Player->GetBreath();
	const auto* Mount = UQRMountHusbandryComponent::RiddenBy(Player);
	const float Share = Mount ? Mount->GetBreathShare() : Breath.Left/QRSurvivalRules::BreathMax;
	const bool bSpent = Mount ? Share<=0.f : Breath.bWinded;
	BreathBar->SetVisibility(Share>=.995f ? ESlateVisibility::Hidden : ESlateVisibility::HitTestInvisible);
	BreathBar->SetPercent(FMath::Clamp(Share,0.f,1.f));
	BreathBar->SetFillColorAndOpacity(bSpent ? QRFieldUI::Alert : QRFieldUI::Ice);
}

void UQRHotbarHUDWidget::UpdateReach()
{
	if (!ReachBox || !ReachName || !ReachBar) return;
	const auto* Player = Cast<AQRCharacter>(GetOwningPlayerPawn());
	const UQRInventoryComponent* Pack = Player ? Player->Inventory.Get() : nullptr;
	const float Share = Pack ? Pack->GetReachShare() : -1.f;
	const bool bShown = Share >= 0.f;
	if (bShown != (ReachBox->GetVisibility() != ESlateVisibility::Collapsed))
		ReachBox->SetVisibility(bShown ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	if (!bShown) return;
	const UQRItemInstance* Item = Pack->GetReachItem();
	ReachName->SetText(FText::FromString(FString::Printf(TEXT("Getting it out of the pack: %s"),
		Item && Item->Definition ? *Item->GetShownName() : TEXT("..."))));
	ReachBar->SetPercent(Share);
}

void UQRHotbarHUDWidget::UpdateNight()
{
	const auto* Board = NightLine ? UQRColonyBoardComponent::Get(this) : nullptr;
	const auto* Player = Cast<AQRCharacter>(GetOwningPlayerPawn());
	FString Line;
	if (Board && Player && !Board->Night.IsEmpty())
	{
		Line = Board->Night + TEXT("\n") + (Player->LiesDown() ? TEXT("Move or press Y to get up")
			: Player->AgreesToNight() ? TEXT("You have agreed. Y takes it back") : TEXT("Y: let the time pass"));
	}
	if (!NightLine || Line == NightShown) return;
	NightShown = Line;
	NightLine->SetText(FText::FromString(QRKeys::Say(Line)));
	NightLine->SetVisibility(Line.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
}

void UQRHotbarHUDWidget::UpdateWear(int32 Index)
{
	if (!WearBars.IsValidIndex(Index)) return;
	const auto* Item = Hotbar ? Hotbar->GetSlot(Index) : nullptr;
	const int32 Pct = Item && Item->Definition ?
		QRFieldGeometry::Condition(Item->Durability,Item->Definition->MaxDurability) : -1;
	auto* Bar = WearBars[Index].Get();
	Bar->SetVisibility(Pct<0 ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	if (Pct<0) return;
	Bar->SetPercent(Pct*.01f);
	Bar->SetFillColorAndOpacity(Pct<=15 ? QRFieldUI::Alert : Pct<=35 ? QRFieldUI::Dawn : QRFieldUI::Ice);
}

void UQRHotbarHUDWidget::NativeDestruct()
{
	if (Hotbar)
	{
		Hotbar->OnSlotChanged.RemoveDynamic(this, &UQRHotbarHUDWidget::HandleSlotChanged);
		Hotbar->OnActiveSlotChanged.RemoveDynamic(this, &UQRHotbarHUDWidget::HandleActiveSlotChanged);
	}
	Hotbar = nullptr;
	Super::NativeDestruct();
}

void UQRHotbarHUDWidget::Bind(UQRHotbarComponent* InHotbar)
{
	if (Hotbar == InHotbar) return;
	if (Hotbar)
	{
		Hotbar->OnSlotChanged.RemoveDynamic(this, &UQRHotbarHUDWidget::HandleSlotChanged);
		Hotbar->OnActiveSlotChanged.RemoveDynamic(this, &UQRHotbarHUDWidget::HandleActiveSlotChanged);
	}
	Hotbar = InHotbar;
	if (Hotbar)
	{
		Hotbar->OnSlotChanged.AddDynamic(this, &UQRHotbarHUDWidget::HandleSlotChanged);
		Hotbar->OnActiveSlotChanged.AddDynamic(this, &UQRHotbarHUDWidget::HandleActiveSlotChanged);
	}
	RefreshAll();
}

void UQRHotbarHUDWidget::HandleSlotChanged(int32 SlotIndex, UQRItemInstance* /*NewItem*/)
{
	if (SlotIndex < 0) RefreshAll();
	else RefreshSlot(SlotIndex);
}

void UQRHotbarHUDWidget::HandleActiveSlotChanged(int32 /*NewActiveSlot*/)
{
	RefreshAll();
}

void UQRHotbarHUDWidget::RefreshAll()
{
	if (ActiveCaption) ActiveCaption->SetVisibility(ESlateVisibility::Collapsed);
	for (int32 i = 0; i < SlotBorders.Num(); ++i) RefreshSlot(i);
}

void UQRHotbarHUDWidget::RefreshSlot(int32 SlotIndex)
{
	if (!SlotBorders.IsValidIndex(SlotIndex) || !SlotLabels.IsValidIndex(SlotIndex)
		|| !SlotIcons.IsValidIndex(SlotIndex)) return;

	const UQRItemInstance* Item = Hotbar ? Hotbar->GetSlot(SlotIndex) : nullptr;
	const UQRItemDefinition* Def = Item ? Item->Definition : nullptr;

	// Mid-swap the bar lights the slot being drawn, not the one going away.
	const bool bActive = Hotbar && Hotbar->GetDisplaySlot() == SlotIndex;
	UpdateWear(SlotIndex);
	auto* IconTex = QRItemPresentation::Icon(Def);
	auto* Icon = SlotIcons[SlotIndex].Get();
	Icon->SetVisibility(IconTex ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	if (IconTex) Icon->SetBrushFromTexture(IconTex,false);

	FString Caption, Compact;
	FLinearColor Tint = QRFieldUI::Paper;
	if (Def)
	{
		const FString Name = Item->GetShownName();
		const FString Liquid = Item->GetLiquidLabel();
		Caption = Name;
		// Safety and quantity get a dedicated line away from the number.
		if (!Liquid.IsEmpty())
		{
			Caption += TEXT("    •    ")+Liquid;
			Compact = Item->LiquidML<=0 ? TEXT("Empty") : Item->bLiquidSafe ? TEXT("Safe") : TEXT("Unsafe");
			Tint = Item->LiquidML<=0 ? QRFieldUI::Soft : Item->bLiquidSafe ? QRFieldUI::Ice : QRFieldUI::Alert;
		}
		else if (Item->Quantity>1)
		{
			Compact = FString::Printf(TEXT("×%d"),Item->Quantity);
			Caption += TEXT("    ")+Compact;
		}
		else if (Def->MaxDurability>0 && Item->IsBroken())
		{
			Compact = TEXT("Broken");
			Caption += TEXT("    •    Broken");
			Tint = QRFieldUI::Alert;
		}
		else if (!IconTex || Def->InventoryIcon.IsNull())
			Compact = Name.Len()>9 ? Name.Left(8)+TEXT("…") : Name;
	}
	if (bActive && ActiveName && ActiveCaption)
	{
		ActiveName->SetText(FText::FromString(Caption));
		ActiveCaption->SetVisibility(Caption.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	}
	QRFieldUI::Type(SlotKeys[SlotIndex],12,bActive ? QRFieldUI::Dawn : QRFieldUI::Soft);
	QRFieldUI::Type(SlotLabels[SlotIndex],12,Tint);
	SlotLabels[SlotIndex]->SetText(FText::FromString(Compact));
	SlotLines[SlotIndex]->SetVisibility(bActive ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
	SlotBorders[SlotIndex]->SetBrushColor(bActive ? FLinearColor(.034f,.165f,.184f,.98f) :
		Def ? QRFieldUI::Glass : FLinearColor(.004f,.012f,.024f,.57f));
}
