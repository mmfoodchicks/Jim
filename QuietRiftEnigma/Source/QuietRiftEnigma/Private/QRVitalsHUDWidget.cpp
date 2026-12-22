#include "QRVitalsHUDWidget.h"
#include "QRFieldUI.h"
#include "QRFieldArt.h"
#include "QRItemPresentation.h"
#include "Components/Image.h"
#include "Engine/Texture2D.h"
#include "QRSurvivalComponent.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/ProgressBar.h"
#include "Components/TextBlock.h"
#include "Components/Border.h"
#include "Components/SizeBox.h"

namespace
{
	// Row ordering — used as the index into Bars / Labels arrays.
	enum EVitalIndex : int32
	{
		VI_Health   = 0,
		VI_Stamina  = 1,
		VI_Hunger   = 2,
		VI_Thirst   = 3,
		VI_Oxygen   = 4,
		VI_Count    = 5,
	};
	static_assert(VI_Count==int32(QRFieldArt::Mark::Count));
}

UQRVitalsHUDWidget::UQRVitalsHUDWidget(const FObjectInitializer& OI)
	: Super(OI)
{
}

TSharedRef<SWidget> UQRVitalsHUDWidget::RebuildWidget()
{
	if (!WidgetTree->RootWidget)
	{
		UCanvasPanel* Canvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
		WidgetTree->RootWidget = Canvas;

		auto* Panel = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Panel->SetBrushColor(QRFieldUI::Glass);
		Panel->SetPadding(FMargin(14,9));

		Root = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		Panel->SetContent(Root);
		QRFieldUI::Dock(WidgetTree,Canvas,Panel,QRFieldGeometry::Vitals,HAlign_Left,VAlign_Bottom);

		Bars.SetNum(VI_Count);
		Labels.SetNum(VI_Count);
		Rows.SetNum(VI_Count);

		Colors.SetNum(VI_Count);
		MakeRow(VI_Health,  TEXT("Health"),  FLinearColor(.99f,.38f,.31f));
		Root->AddChildToVerticalBox(QRFieldUI::Rule(WidgetTree,QRFieldUI::Well,2))->SetPadding(FMargin(0,3));
		// Fatigue is how rested you are; the breath a sprint costs is the thin
		// bar over the hotbar.
		MakeRow(VI_Stamina, TEXT("Rest"), QRFieldUI::Ice);
		MakeRow(VI_Hunger,  TEXT("Food"),    QRFieldUI::Dawn);
		MakeRow(VI_Thirst,  TEXT("Water"),   FLinearColor(.27f,.63f,1.f));
		MakeRow(VI_Oxygen,  TEXT("Oxygen"),  QRFieldUI::Paper);
		Rows[VI_Oxygen]->SetVisibility(ESlateVisibility::Collapsed);
		ExposureLabel=QRFieldUI::Line(WidgetTree,Root,TEXT(""),12,QRFieldUI::Paper);
		ExposureLabel->SetVisibility(ESlateVisibility::Collapsed);
		RefreshAll();
	}

	return Super::RebuildWidget();
}

void UQRVitalsHUDWidget::MakeRow(int32 Index, const TCHAR* LabelText, FLinearColor FillColor)
{
	auto* Row = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	auto Cell = [&](UWidget* Content, float Width, float Height)
	{
		auto* Box = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		Box->SetWidthOverride(Width);
		Box->SetHeightOverride(Height);
		Box->SetContent(Content);
		auto* SlotCell = Row->AddChildToHorizontalBox(Box);
		SlotCell->SetVerticalAlignment(VAlign_Center);
	};
	auto* Icon = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
	if (auto* Mark = QRItemPresentation::Vital(static_cast<QRFieldArt::Mark>(Index)))
	{
		Icon->SetBrushFromTexture(Mark,false);
		Icon->SetColorAndOpacity(FillColor);
	}
	else Icon->SetVisibility(ESlateVisibility::Hidden);
	Cell(Icon,21,21);
	auto* Label = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	QRFieldUI::Type(Label,Index==VI_Health ? 13 : 12,Index==VI_Health ? QRFieldUI::Paper : QRFieldUI::Soft);
	Label->SetText(FText::FromString(LabelText));
	Cell(QRFieldUI::FitLine(WidgetTree,Label,HAlign_Center),80,23);

	auto* Bar = WidgetTree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass());
	Bar->SetFillColorAndOpacity(FillColor);
	Bar->SetPercent(1.f);
	Cell(Bar,QRFieldGeometry::MeterWidth,Index==VI_Health ? 10.f : 6.f);

	auto* Numeric = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	QRFieldUI::Type(Numeric,13,QRFieldUI::Paper);
	Cell(QRFieldUI::FitLine(WidgetTree,Numeric,HAlign_Right),47,23);
	Root->AddChildToVerticalBox(Row)->SetPadding(FMargin(0,1));
	Bars[Index] = Bar;
	Colors[Index] = FillColor;
	Labels[Index] = Numeric;
	Rows[Index] = Row;
}

void UQRVitalsHUDWidget::Bind(UQRSurvivalComponent* InSurvival)
{
	if (Survival == InSurvival) return;

	if (Survival)
	{
		Survival->OnHealthChanged.RemoveDynamic(this, &UQRVitalsHUDWidget::HandleHealthChanged);
	}
	Survival = InSurvival;
	if (Survival)
	{
		Survival->OnHealthChanged.AddDynamic(this, &UQRVitalsHUDWidget::HandleHealthChanged);
	}
	RefreshAll();
}

void UQRVitalsHUDWidget::NativeDestruct()
{
	if (Survival)
	{
		Survival->OnHealthChanged.RemoveDynamic(this, &UQRVitalsHUDWidget::HandleHealthChanged);
		Survival = nullptr;
	}
	Super::NativeDestruct();
}

void UQRVitalsHUDWidget::NativeTick(const FGeometry& InGeometry, float DeltaTime)
{
	Super::NativeTick(InGeometry, DeltaTime);

	// Refresh twice per second — hunger / thirst / fatigue / oxygen
	// drain slowly so we don't need every-frame updates.
	RefreshAccum += DeltaTime;
	if (RefreshAccum >= 0.5f)
	{
		RefreshAccum = 0.0f;
		RefreshAll();
	}
}

void UQRVitalsHUDWidget::HandleHealthChanged(float /*NewHealth*/)
{
	RefreshAll();
}

void UQRVitalsHUDWidget::RefreshAll()
{
	if (!Survival || Bars.Num() < VI_Count || Labels.Num() < VI_Count) return;

	auto SetRow = [&](int32 Idx, float Cur, float Max)
	{
		const bool bLow = QRFieldGeometry::Low(Cur,Max);
		Bars[Idx]->SetPercent(QRFieldGeometry::Fraction(Cur,Max));
		Bars[Idx]->SetFillColorAndOpacity(bLow ? QRFieldUI::Alert : Colors[Idx]);
		Labels[Idx]->SetColorAndOpacity(FSlateColor(bLow ? QRFieldUI::Alert : QRFieldUI::Paper));
		Labels[Idx]->SetText(FText::FromString(FString::Printf(TEXT("%s%d"),
			bLow ? TEXT("! ") : TEXT(""),FMath::RoundToInt(Cur))));
	};

	SetRow(VI_Health,  Survival->Health,   Survival->MaxHealth);
	SetRow(VI_Stamina, Survival->Fatigue,  Survival->MaxFatigue);
	SetRow(VI_Hunger,  Survival->Hunger,   Survival->MaxHunger);
	SetRow(VI_Thirst,  Survival->Thirst,   Survival->MaxThirst);
	SetRow(VI_Oxygen,  Survival->Oxygen,   Survival->MaxOxygen);

	if (ExposureLabel)
	{
		const float Core=Survival->CoreTemperature;
		FString Status;
		FLinearColor Tone = QRFieldUI::Alert;
		if (QRFieldGeometry::Low(Survival->Oxygen,Survival->MaxOxygen))
			Status = TEXT("!  Low oxygen");
		else if (QRFieldGeometry::Low(Survival->Health,Survival->MaxHealth))
			Status = TEXT("!  Critical health");
		else if (QRFieldGeometry::Low(Survival->Thirst,Survival->MaxThirst))
			Status = TEXT("!  Find water");
		else if (QRFieldGeometry::Low(Survival->Hunger,Survival->MaxHunger))
			Status = TEXT("!  Find food");
		else if (Survival->ActiveInjuries.Num()>0)
		{
			// Name the worst one and what ends it; "Injuries 2" told nobody what to do.
			if (Survival->HasInjury(EQRInjuryType::Bleeding))        Status = TEXT("Bleeding: bandage it");
			else if (Survival->HasInjury(EQRInjuryType::Toxin))      Status = TEXT("Poisoned: antitoxin or nullmint");
			else if (Survival->HasInjury(EQRInjuryType::Infection))  Status = TEXT("Infected: antibiotics");
			else if (Survival->HasInjury(EQRInjuryType::Fracture))   Status = TEXT("Fracture: splint it");
			else if (Survival->HasInjury(EQRInjuryType::Concussion)) Status = TEXT("Concussed: rest");
			else Status = FString::Printf(TEXT("Injuries  %d"),Survival->ActiveInjuries.Num());
			if (Survival->ActiveInjuries.Num()>1) Status += FString::Printf(TEXT("  (+%d)"),Survival->ActiveInjuries.Num()-1);
		}
		if (Core<36.f || Core>38.f)
		{
			if (Status.IsEmpty() && Core>=35.f && !Survival->IsOverheating())
				Tone = Core<36.f ? QRFieldUI::Ice : QRFieldUI::Dawn;
			if (!Status.IsEmpty()) Status += TEXT("   /   ");
			Status += FString::Printf(TEXT("%s %.1f °C"),Core<36.f ? TEXT("Cold") : TEXT("Heat"),Core);
		}
		ExposureLabel->SetVisibility(Status.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
		ExposureLabel->SetColorAndOpacity(FSlateColor(Tone));
		ExposureLabel->SetText(FText::FromString(Status));
	}

	// O2 hide-when-full: per the canon (breathable Earth-like Jovian
	// moon atmosphere), oxygen is only worth showing when the player is
	// actually under threat -- caves, underwater, hazard zones. Show the
	// row when O2 is below 95% of max, hide it when full. Survival
	// component still ticks oxygen normally underneath; this only
	// affects display.
	if (Rows.IsValidIndex(VI_Oxygen) && Rows[VI_Oxygen])
	{
		const float OxPct = (Survival->MaxOxygen > 0.0f)
			? Survival->Oxygen / Survival->MaxOxygen
			: 1.0f;
		const ESlateVisibility Vis = (OxPct < 0.95f)
			? ESlateVisibility::Visible
			: ESlateVisibility::Collapsed;
		Rows[VI_Oxygen]->SetVisibility(Vis);
	}
}
