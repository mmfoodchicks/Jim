#include "QRVitalsHUDWidget.h"
#include "QRFieldUI.h"
#include "QRFieldArt.h"
#include "QRItemPresentation.h"
#include "QRDragSled.h"
#include "QRFoodWords.h"
#include "QRNoise.h"
#include "QRNoiseRules.h"
#include "QRStanceArt.h"
#include "Components/Image.h"
#include "Engine/Texture2D.h"
#include "GameFramework/Pawn.h"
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

namespace QRVitalsRow
{
	static void Cell(UWidgetTree* Tree, UHorizontalBox* Row, UWidget* Content, float Width, float Height)
	{
		auto* Box = Tree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		Box->SetWidthOverride(Width);
		Box->SetHeightOverride(Height);
		Box->SetContent(Content);
		Row->AddChildToHorizontalBox(Box)->SetVerticalAlignment(VAlign_Center);
	}

	static UTexture2D* Texture(const QRFieldArt::Canvas& Sign)
	{
		UTexture2D* Made = UTexture2D::CreateTransient(Sign.W,Sign.H,PF_B8G8R8A8);
		if (!Made) return nullptr;
		auto& Data = Made->GetPlatformData()->Mips[0].BulkData;
		void* Dest = Data.Lock(LOCK_READ_WRITE);
		FMemory::Memcpy(Dest,Sign.Pixels.data(),Sign.Pixels.size()*sizeof(QRFieldArt::Color));
		Data.Unlock();
		Made->SRGB = true;
		Made->Filter = TF_Bilinear;
		Made->UpdateResource();
		return Made;
	}

	static QRStanceArt::Pose PoseOf(const APawn* Pawn)
	{
		using P = QRStanceArt::Pose;
		if (AQRDragSled::DraggedBy(Pawn)) return P::Hauling;
		const QRNoiseRules::EStance How = QRNoise::StanceOf(Pawn);
		return How == QRNoiseRules::EStance::Riding ? P::Riding
			: How == QRNoiseRules::EStance::Prone ? P::Prone
			: How == QRNoiseRules::EStance::Crouched ? P::Crouched : P::Standing;
	}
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
		MakeNoiseRow();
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
		QRVitalsRow::Cell(WidgetTree,Row,Content,Width,Height);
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

// Figure, word, thin bar, metres: the same four cells as the rows above, all
// in the soft tone, so it can be read and does not ask to be.
void UQRVitalsHUDWidget::MakeNoiseRow()
{
	if (!bStanceIndicatorEnabled && !bNoiseMeterEnabled) return;
	Root->AddChildToVerticalBox(QRFieldUI::Rule(WidgetTree,QRFieldUI::Well,2))->SetPadding(FMargin(0,3));
	auto* Row = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	StanceSign = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
	StanceSign->SetColorAndOpacity(QRFieldUI::Soft);
	StanceSign->SetVisibility(ESlateVisibility::Hidden);
	QRVitalsRow::Cell(WidgetTree,Row,StanceSign,21,21);
	if (bNoiseMeterEnabled)
	{
		auto* Label = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		QRFieldUI::Type(Label,12,QRFieldUI::Soft);
		Label->SetText(FText::FromString(TEXT("Noise")));
		QRVitalsRow::Cell(WidgetTree,Row,QRFieldUI::FitLine(WidgetTree,Label,HAlign_Center),80,23);
		NoiseBar = WidgetTree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass());
		NoiseBar->SetFillColorAndOpacity(QRFieldUI::Soft);
		NoiseBar->SetPercent(0.f);
		QRVitalsRow::Cell(WidgetTree,Row,NoiseBar,QRFieldGeometry::MeterWidth,4);
		NoiseReach = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		QRFieldUI::Type(NoiseReach,12,QRFieldUI::Soft);
		QRVitalsRow::Cell(WidgetTree,Row,QRFieldUI::FitLine(WidgetTree,NoiseReach,HAlign_Right),47,23);
	}
	Root->AddChildToVerticalBox(Row)->SetPadding(FMargin(0,1));
	RefreshNoise(0.0f);
}

void UQRVitalsHUDWidget::RefreshNoise(float DeltaTime)
{
	const APawn* Pawn = GetOwningPlayerPawn();
	if (!Pawn || !StanceSign) return;
	const int32 Pose = int32(QRVitalsRow::PoseOf(Pawn));
	if (bStanceIndicatorEnabled && Pose != PoseShown)
	{
		StanceSigns.SetNum(int32(QRStanceArt::Pose::Count));
		if (!StanceSigns[Pose]) StanceSigns[Pose] = QRVitalsRow::Texture(QRStanceArt::Figure(QRStanceArt::Pose(Pose)));
		if (StanceSigns[Pose])
		{
			PoseShown = Pose;
			StanceSign->SetBrushFromTexture(StanceSigns[Pose],false);
			StanceSign->SetVisibility(ESlateVisibility::HitTestInvisible);
		}
	}
	if (!NoiseBar || !NoiseReach) return;

	const float Cm = QRNoise::MeterCm(Pawn);
	const int32 Metres = FMath::RoundToInt(Cm / 100.0f);
	if (Metres != MetresShown)
	{
		MetresShown = Metres;
		NoiseReach->SetText(FText::FromString(FString::Printf(TEXT("%d m"),Metres)));
	}
	const float Want = QRNoiseRules::Level(Cm);
	if (FMath::IsNearlyEqual(NoiseShown,Want,0.002f)) return;
	// Up at once, down gently: a step or a shot is heard before it fades.
	NoiseShown = FMath::FInterpTo(NoiseShown,Want,DeltaTime,Want > NoiseShown ? 16.0f : 5.0f);
	NoiseBar->SetPercent(NoiseShown);
	NoiseBar->SetFillColorAndOpacity(FMath::Lerp(QRFieldUI::Soft,QRFieldUI::Dawn,
		FMath::Clamp((NoiseShown - 0.55f) / 0.35f,0.0f,1.0f)));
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
	RefreshNoise(DeltaTime);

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

	// Dream poison (QRFoodRules.h): the bars sway and cannot be trusted. The
	// warnings below still go by the real numbers.
	const QRFood::EPoison Poison = static_cast<QRFood::EPoison>(Survival->GetFoodPoison());
	const double Clock = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	auto SetRow = [&](int32 Idx, float Cur, float Max)
	{
		if (Poison == QRFood::EPoison::Dream)
			Cur = FMath::Clamp(Cur + Max * 0.3f * static_cast<float>(FMath::Sin(Clock * 0.9 + Idx * 2.1)), 0.05f * Max, Max);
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
			const auto Of = [this](EQRInjuryType Type)
			{
				return Survival->ActiveInjuries.FindByPredicate([Type](const FQRInjury& Injury) { return Injury.Type == Type; });
			};
			// Sickness from food and water (QRSicknessRules.h): the sign, the
			// cure, and how long it still takes without one.
			const auto Sick = [&Status](const FQRInjury& Injury, QRSick::EKind Kind)
			{
				const int32 Hours = FMath::Max(1, FMath::CeilToInt(Injury.RemainingHours));
				Status = FString::Printf(TEXT("%s   %d %s"), UTF8_TO_TCHAR(QRFood::SickLine(Kind)),
					Hours > 36 ? FMath::DivideAndRoundUp(Hours, 24) : Hours, Hours > 36 ? TEXT("days") : TEXT("h"));
			};
			if (Of(EQRInjuryType::Bleeding))                               Status = TEXT("Bleeding: bandage it");
			else if (const FQRInjury* Toxin = Of(EQRInjuryType::Toxin))    Status = FString(UTF8_TO_TCHAR(QRFood::Complaint(Poison)))
				+ UTF8_TO_TCHAR(QRFood::PoisonCure(static_cast<int32>(Toxin->Severity)));
			else if (const FQRInjury* Bad = Of(EQRInjuryType::FoodSickness)) Sick(*Bad, QRSick::EKind::BadFood);
			else if (const FQRInjury* Hot = Of(EQRInjuryType::Fever))      Sick(*Hot, QRSick::EKind::Fever);
			else if (Of(EQRInjuryType::Infection))                         Status = TEXT("Infected: antibiotics");
			else if (Of(EQRInjuryType::Fracture))                          Status = TEXT("Fracture: splint it");
			else if (const FQRInjury* Worms = Of(EQRInjuryType::Parasites)) Sick(*Worms, QRSick::EKind::Worms);
			else if (const FQRInjury* Water = Of(EQRInjuryType::Illness))  Sick(*Water, QRSick::EKind::Queasy);
			else if (Of(EQRInjuryType::Concussion))                        Status = TEXT("Concussed: rest");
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
