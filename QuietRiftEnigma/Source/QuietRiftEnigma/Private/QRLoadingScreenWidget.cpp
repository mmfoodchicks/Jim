#include "QRLoadingScreenWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Styling/SlateBrush.h"

#define LOCTEXT_NAMESPACE "QRLoading"

// ─────────────────────────────────────────────────────────────────────
// Shared look + copy
// ─────────────────────────────────────────────────────────────────────
namespace QRLoadingLook
{
	static FLinearColor SRGB(uint8 R, uint8 G, uint8 B, float A = 1.0f)
	{
		FLinearColor C = FLinearColor::FromSRGBColor(FColor(R, G, B, 255));
		C.A = A;
		return C;
	}

	FLinearColor SkyColor(float T01)
	{
		// Deep slate blue overhead (#0B1626) to a dim blue haze at the
		// horizon (#2C4058). Eased so the haze gathers near the ground,
		// the way Rayleigh light thickens toward the horizon.
		const float T = FMath::Pow(FMath::Clamp(T01, 0.0f, 1.0f), 1.6f);
		const float R = FMath::Lerp(11.0f, 44.0f, T);
		const float G = FMath::Lerp(22.0f, 64.0f, T);
		const float B = FMath::Lerp(38.0f, 88.0f, T);
		return SRGB(
			static_cast<uint8>(FMath::RoundToInt(R)),
			static_cast<uint8>(FMath::RoundToInt(G)),
			static_cast<uint8>(FMath::RoundToInt(B)));
	}

	FLinearColor GroundColor()      { return SRGB(0x0A, 0x0C, 0x10); }   // basalt
	FLinearColor RidgeFarColor()    { return SRGB(0x18, 0x21, 0x2D); }   // basalt seen through horizon haze
	FLinearColor JupiterColor()     { return SRGB(0xD9, 0xC7, 0xA4); }   // cream-tan
	FLinearColor JupiterLimbColor() { return SRGB(0xBF, 0xAB, 0x86); }
	FLinearColor HaloColor(float A) { return SRGB(0xE8, 0xDC, 0xC2, A); }
	FLinearColor TitleColor()       { return SRGB(0xD8, 0xE2, 0xEC); }
	FLinearColor TextColor()        { return SRGB(0xC9, 0xD4, 0xDF); }
	FLinearColor DimTextColor()     { return SRGB(0x7F, 0x8C, 0x99); }
	FLinearColor TipColor()         { return SRGB(0x9F, 0xB0, 0xC0); }
	FLinearColor TrackColor()       { return SRGB(0x1C, 0x26, 0x33); }
	FLinearColor FillColor()        { return SRGB(0xE8, 0xDC, 0xC2); }

	const TArray<FJupiterBand>& JupiterBands()
	{
		// Polar regions, the two dark equatorial belts either side of the
		// bright equatorial zone, lighter tropical zones, and the Great Red
		// Spot riding the south edge of the south belt.
		static const TArray<FJupiterBand> Bands = {
			{ -0.80f, 6.0f, 0.86f, 0.0f,  0.0f,  SRGB(0xB8, 0x9F, 0x78, 0.80f) },
			{ -0.56f, 4.0f, 0.90f, 0.0f,  0.0f,  SRGB(0xE8, 0xDC, 0xC2, 0.55f) },
			{ -0.30f, 8.0f, 0.92f, 0.0f,  0.0f,  SRGB(0xA8, 0x8C, 0x66, 0.95f) },
			{ -0.04f, 7.0f, 0.94f, 0.0f,  0.0f,  SRGB(0xE8, 0xDC, 0xC2, 0.70f) },
			{  0.24f, 8.0f, 0.93f, 0.0f,  0.0f,  SRGB(0xA8, 0x8C, 0x66, 0.95f) },
			{  0.50f, 4.0f, 0.90f, 0.0f,  0.0f,  SRGB(0xE8, 0xDC, 0xC2, 0.50f) },
			{  0.78f, 6.0f, 0.86f, 0.0f,  0.0f,  SRGB(0xB8, 0x9F, 0x78, 0.80f) },
			{  0.38f, 5.0f, 0.0f,  10.0f, 0.30f, SRGB(0xB0, 0x7E, 0x62, 0.90f) },
		};
		return Bands;
	}

	void BandRect(const FJupiterBand& Band, float& OutX, float& OutY, float& OutW, float& OutH)
	{
		const float R  = JupiterDiameter * 0.5f;
		const float Dy = Band.DyFrac * R;
		OutH = Band.Height;
		OutY = R + Dy - Band.Height * 0.5f;
		if (Band.FixedWidth > 0.0f)
		{
			OutW = Band.FixedWidth;
			OutX = R + Band.XOffsetFrac * R - OutW * 0.5f;
			return;
		}
		const float HalfChord = FMath::Sqrt(FMath::Max(0.0f, R * R - Dy * Dy));
		OutW = 2.0f * HalfChord * Band.WidthFrac;
		OutX = R - OutW * 0.5f;
	}

	FText TitleText()
	{
		return LOCTEXT("Title", "QUIET RIFT: ENIGMA");
	}

	FText ReasonLine(EQRLoadReason Reason)
	{
		switch (Reason)
		{
		case EQRLoadReason::NewSurvival: return LOCTEXT("ReasonSurvival", "NEW SURVIVAL GAME");
		case EQRLoadReason::NewCreative: return LOCTEXT("ReasonCreative", "NEW CREATIVE GAME");
		case EQRLoadReason::Continue:    return LOCTEXT("ReasonContinue", "CONTINUING");
		default:                         return FText::GetEmpty();
		}
	}

	FText TravelLabel(EQRLoadReason Reason)
	{
		return Reason == EQRLoadReason::ReturnToMenu
			? LOCTEXT("TravelMenu", "Returning to the menu...")
			: LOCTEXT("TravelGame", "Charting the moon...");
	}

	FText DefaultStageLabel(FName StageId)
	{
		if (StageId == FName(QRLoadStage::Travel) || StageId == FName(QRLoadStage::Prepare))
			return LOCTEXT("StagePrepare", "Charting the moon...");
		if (StageId == FName(QRLoadStage::WorldGen))  return LOCTEXT("StageWorldGen", "Seeding biomes...");
		if (StageId == FName(QRLoadStage::Landmarks)) return LOCTEXT("StageLandmarks", "Placing landmarks...");
		if (StageId == FName(QRLoadStage::Wildlife))  return LOCTEXT("StageWildlife", "Waking the wildlife...");
		if (StageId == FName(QRLoadStage::Colony))    return LOCTEXT("StageColony", "Raising the colony...");
		if (StageId == FName(QRLoadStage::Flora))     return LOCTEXT("StageFlora", "Growing flora and ore...");
		if (StageId == FName(QRLoadStage::Paths))     return LOCTEXT("StagePaths", "Building paths...");
		if (StageId == FName(QRLoadStage::Light))     return LOCTEXT("StageLight", "Settling the light...");
		return LOCTEXT("StageGeneric", "Loading...");
	}

	static const TArray<FText>& Tips()
	{
		// Every line is checked against the canon docs; nothing here may
		// contradict CLAUDE.md's world canon (blue sky, breathable air).
		static const TArray<FText> List = {
			LOCTEXT("Tip01", "Jupiter hangs about four degrees wide in this sky, eight times the Moon you grew up under."),
			LOCTEXT("Tip02", "The air is breathable nitrogen and oxygen. Your O2 meter only shows in caves, underwater and hazard zones."),
			LOCTEXT("Tip03", "Sunlight out here is about a twenty-seventh of Earth's. The sky is still blue, just dimmer."),
			LOCTEXT("Tip04", "On clear nights Jupiter lights the ground about five hundred times brighter than a full Moon on Earth."),
			LOCTEXT("Tip05", "Leaves here are prismatic cellulose with crystal light-pipe veins: stained glass that works like a leaf."),
			LOCTEXT("Tip06", "Life on this moon builds its hard parts from silica. Silicon is the second most common element in rock."),
			LOCTEXT("Tip07", "Rustcap Fungus looks the same safe or toxic. Study it before you eat it."),
			LOCTEXT("Tip08", "A miner with no depot still mines. The ore just ends up in a pile on the ground. Build the depot."),
			LOCTEXT("Tip09", "Colonists eat from the depots every day. Let the food run low and the colony leader will send you for more."),
			LOCTEXT("Tip10", "When raiders come, colonists with high morale grab a weapon. Frightened or injured ones hide or run."),
			LOCTEXT("Tip11", "Remnant structures are not ruins. They have power, they run cycles, and they respond to being approached."),
			LOCTEXT("Tip12", "Every leader swap costs stability. The best leaders are found, not made."),
			LOCTEXT("Tip13", "Boil wild water or drop a purification pellet in your canteen before you drink it."),
			LOCTEXT("Tip14", "Night raises the threat. Wildlife is more aggressive after dark, and the colony needs you close."),
			LOCTEXT("Tip15", "Each satellite outpost you take cuts the raids the Concordat can send against you."),
			LOCTEXT("Tip16", "Seventeen probes came before the Meridian's Threshold. None came back."),
		};
		return List;
	}

	int32 NumTips()
	{
		return Tips().Num();
	}

	FText GetTip(int32 Index)
	{
		const TArray<FText>& List = Tips();
		if (List.Num() == 0) return FText::GetEmpty();
		const int32 Wrapped = ((Index % List.Num()) + List.Num()) % List.Num();
		return List[Wrapped];
	}
}

// ─────────────────────────────────────────────────────────────────────
// Widget
// ─────────────────────────────────────────────────────────────────────
UQRLoadingScreenWidget::UQRLoadingScreenWidget(const FObjectInitializer& OI)
	: Super(OI)
{
	// Not focusable (the UUserWidget default): it never takes keyboard
	// focus, so menus / game input stay where they are under it.
}

TSharedRef<SWidget> UQRLoadingScreenWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildTree();
	}
	return Super::RebuildWidget();
}

UBorder* UQRLoadingScreenWidget::MakeSolid(const FLinearColor& Color)
{
	UBorder* B = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	B->SetBrushColor(Color);
	B->SetPadding(FMargin(0.0f));
	B->SetVisibility(ESlateVisibility::HitTestInvisible);
	return B;
}

UBorder* UQRLoadingScreenWidget::MakeRound(const FLinearColor& Color)
{
	UBorder* B = MakeSolid(Color);
	// Rounded box with half-height corners: a square becomes a circle, a
	// wide box a pill.
	FSlateBrush Brush;
	Brush.DrawAs = ESlateBrushDrawType::RoundedBox;
	Brush.OutlineSettings.RoundingType = ESlateBrushRoundingType::HalfHeightRadius;
	Brush.TintColor = FSlateColor(FLinearColor::White);
	B->SetBrush(Brush);
	B->SetBrushColor(Color);
	return B;
}

UTextBlock* UQRLoadingScreenWidget::MakeText(const FText& Text, int32 Size, const FLinearColor& Color, int32 LetterSpacing)
{
	UTextBlock* T = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	T->SetText(Text);
	T->SetColorAndOpacity(FSlateColor(Color));
	FSlateFontInfo Font = T->GetFont();
	Font.Size = Size;
	Font.LetterSpacing = LetterSpacing;
	T->SetFont(Font);
	T->SetVisibility(ESlateVisibility::HitTestInvisible);
	return T;
}

void UQRLoadingScreenWidget::AddCircle(UCanvasPanel* Canvas, float Diameter, const FLinearColor& Color)
{
	USizeBox* Box = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	Box->SetWidthOverride(Diameter);
	Box->SetHeightOverride(Diameter);
	Box->SetVisibility(ESlateVisibility::HitTestInvisible);
	Box->AddChild(MakeRound(Color));
	if (UCanvasPanelSlot* S = Canvas->AddChildToCanvas(Box))
	{
		S->SetAnchors(FAnchors(QRLoadingLook::JupiterAnchorX, QRLoadingLook::JupiterAnchorY));
		S->SetAlignment(FVector2D(0.5f, 0.5f));
		S->SetAutoSize(true);
		S->SetOffsets(FMargin(0.0f));
	}
}

void UQRLoadingScreenWidget::AddJupiter(UCanvasPanel* Canvas)
{
	using namespace QRLoadingLook;

	// Faint scattered-light halo first, so the disc sits on top of it.
	AddCircle(Canvas, JupiterDiameter * 1.75f, HaloColor(0.030f));
	AddCircle(Canvas, JupiterDiameter * 1.32f, HaloColor(0.045f));

	USizeBox* Box = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	Box->SetWidthOverride(JupiterDiameter);
	Box->SetHeightOverride(JupiterDiameter);
	Box->SetVisibility(ESlateVisibility::HitTestInvisible);

	UOverlay* Stack = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass());
	Box->AddChild(Stack);

	// Darker rim, then the cream-tan face inset by the limb width.
	if (UOverlaySlot* S = Stack->AddChildToOverlay(MakeRound(JupiterLimbColor())))
	{
		S->SetHorizontalAlignment(HAlign_Fill);
		S->SetVerticalAlignment(VAlign_Fill);
	}
	if (UOverlaySlot* S = Stack->AddChildToOverlay(MakeRound(JupiterColor())))
	{
		S->SetHorizontalAlignment(HAlign_Fill);
		S->SetVerticalAlignment(VAlign_Fill);
		S->SetPadding(FMargin(JupiterLimbWidth));
	}

	// Bands: pills sized to the disc's chord so they stay inside it.
	UCanvasPanel* BandCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
	if (UOverlaySlot* S = Stack->AddChildToOverlay(BandCanvas))
	{
		S->SetHorizontalAlignment(HAlign_Fill);
		S->SetVerticalAlignment(VAlign_Fill);
	}
	for (const FJupiterBand& Band : JupiterBands())
	{
		float X = 0.0f, Y = 0.0f, W = 0.0f, H = 0.0f;
		BandRect(Band, X, Y, W, H);
		if (W <= 1.0f || H <= 0.0f) continue;
		if (UCanvasPanelSlot* BS = BandCanvas->AddChildToCanvas(MakeRound(Band.Color)))
		{
			BS->SetAnchors(FAnchors(0.0f, 0.0f));
			BS->SetAlignment(FVector2D(0.0f, 0.0f));
			BS->SetAutoSize(false);
			BS->SetPosition(FVector2D(X, Y));
			BS->SetSize(FVector2D(W, H));
		}
	}

	if (UCanvasPanelSlot* S = Canvas->AddChildToCanvas(Box))
	{
		S->SetAnchors(FAnchors(JupiterAnchorX, JupiterAnchorY));
		S->SetAlignment(FVector2D(0.5f, 0.5f));
		S->SetAutoSize(true);
		S->SetOffsets(FMargin(0.0f));
	}
}

void UQRLoadingScreenWidget::AddRidge(UCanvasPanel* Canvas, float AnchorMinX, float AnchorMaxX, float CenterY,
	float HalfHeight, float OverhangLeft, float OverhangRight, const FLinearColor& Color)
{
	// A long low pill centred on CenterY; the part below the horizon melts
	// into the ground strip, the part above reads as a distant ridge line.
	UBorder* Ridge = MakeRound(Color);
	if (UCanvasPanelSlot* S = Canvas->AddChildToCanvas(Ridge))
	{
		S->SetAnchors(FAnchors(AnchorMinX, CenterY, AnchorMaxX, CenterY));
		S->SetAlignment(FVector2D(0.0f, 0.5f));
		S->SetAutoSize(false);
		// Horizontal stretch: Left/Right are margins (negative = overhang
		// past the anchor). Vertical: Top is the offset, Bottom the height.
		S->SetOffsets(FMargin(-OverhangLeft, 0.0f, -OverhangRight, HalfHeight * 2.0f));
	}
}

void UQRLoadingScreenWidget::BuildTree()
{
	using namespace QRLoadingLook;

	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
	WidgetTree->RootWidget = Root;

	// ── Sky + ground ────────────────────────────────────────────────
	UVerticalBox* Sky = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	Sky->SetVisibility(ESlateVisibility::HitTestInvisible);
	if (UCanvasPanelSlot* S = Root->AddChildToCanvas(Sky))
	{
		S->SetAnchors(FAnchors(0.0f, 0.0f, 1.0f, 1.0f));
		S->SetOffsets(FMargin(0.0f));
	}
	for (int32 i = 0; i < SkyStripCount; ++i)
	{
		const float T = (static_cast<float>(i) + 0.5f) / static_cast<float>(SkyStripCount);
		if (UVerticalBoxSlot* VS = Sky->AddChildToVerticalBox(MakeSolid(SkyColor(T))))
		{
			FSlateChildSize Size(ESlateSizeRule::Fill);
			Size.Value = HorizonFraction / static_cast<float>(SkyStripCount);
			VS->SetSize(Size);
		}
	}
	if (UVerticalBoxSlot* VS = Sky->AddChildToVerticalBox(MakeSolid(GroundColor())))
	{
		FSlateChildSize Size(ESlateSizeRule::Fill);
		Size.Value = 1.0f - HorizonFraction;
		VS->SetSize(Size);
	}

	// ── Jupiter, then the ridges in front of the horizon ────────────
	AddJupiter(Root);

	AddRidge(Root, 0.00f, 0.42f, HorizonFraction, 22.0f, 140.0f, 0.0f, RidgeFarColor());
	AddRidge(Root, 0.30f, 0.78f, HorizonFraction, 14.0f, 0.0f, 0.0f, RidgeFarColor());
	AddRidge(Root, 0.62f, 1.00f, HorizonFraction, 28.0f, 0.0f, 160.0f, RidgeFarColor());
	AddRidge(Root, 0.00f, 0.34f, HorizonFraction + 0.03f, 46.0f, 220.0f, 0.0f, GroundColor());
	AddRidge(Root, 0.55f, 1.00f, HorizonFraction + 0.04f, 52.0f, 0.0f, 240.0f, GroundColor());

	if (bSceneryOnly) return;

	// ── Title block (top left, over the darkest sky) ────────────────
	UVerticalBox* TitleBlock = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	TitleBlock->SetVisibility(ESlateVisibility::HitTestInvisible);
	if (UCanvasPanelSlot* S = Root->AddChildToCanvas(TitleBlock))
	{
		S->SetAnchors(FAnchors(0.06f, 0.08f));
		S->SetAlignment(FVector2D(0.0f, 0.0f));
		S->SetAutoSize(true);
		S->SetOffsets(FMargin(0.0f));
	}
	TitleBlock->AddChildToVerticalBox(MakeText(TitleText(), 30, TitleColor(), 450));
	{
		USizeBox* RuleBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		RuleBox->SetWidthOverride(64.0f);
		RuleBox->SetHeightOverride(2.0f);
		FLinearColor RuleColor = FillColor();
		RuleColor.A = 0.65f;
		RuleBox->AddChild(MakeSolid(RuleColor));
		if (UVerticalBoxSlot* VS = TitleBlock->AddChildToVerticalBox(RuleBox))
		{
			VS->SetHorizontalAlignment(HAlign_Left);
			VS->SetPadding(FMargin(0.0f, 14.0f, 0.0f, 0.0f));
		}
	}
	ReasonText = MakeText(FText::GetEmpty(), 11, DimTextColor(), 300);
	if (UVerticalBoxSlot* VS = TitleBlock->AddChildToVerticalBox(ReasonText))
	{
		VS->SetPadding(FMargin(0.0f, 12.0f, 0.0f, 0.0f));
	}

	// ── Progress block (bottom, over the basalt) ────────────────────
	UVerticalBox* Info = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	Info->SetVisibility(ESlateVisibility::HitTestInvisible);
	if (UCanvasPanelSlot* S = Root->AddChildToCanvas(Info))
	{
		// Stretched across 6%..94% of the width; bottom edge 64 units up.
		S->SetAnchors(FAnchors(0.06f, 1.0f, 0.94f, 1.0f));
		S->SetAlignment(FVector2D(0.0f, 1.0f));
		S->SetAutoSize(true);
		S->SetOffsets(FMargin(0.0f, -64.0f, 0.0f, 0.0f));
	}

	StageText = MakeText(FText::GetEmpty(), 18, TextColor(), 80);
	Info->AddChildToVerticalBox(StageText);

	{
		UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());

		USizeBox* BarBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		BarBox->SetHeightOverride(4.0f);
		UBorder* Track = MakeSolid(TrackColor());
		BarBox->AddChild(Track);
		UCanvasPanel* BarCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
		Track->SetContent(BarCanvas);
		BarFillSlot = BarCanvas->AddChildToCanvas(MakeSolid(FillColor()));
		if (BarFillSlot)
		{
			BarFillSlot->SetAnchors(FAnchors(0.0f, 0.0f, 0.0f, 1.0f));
			BarFillSlot->SetOffsets(FMargin(0.0f));
		}
		if (UHorizontalBoxSlot* HS = Row->AddChildToHorizontalBox(BarBox))
		{
			HS->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
			HS->SetVerticalAlignment(VAlign_Center);
		}

		USizeBox* PctBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		PctBox->SetWidthOverride(64.0f);
		PercentText = MakeText(FText::FromString(TEXT("0%")), 14, FillColor(), 40);
		PercentText->SetJustification(ETextJustify::Right);
		PctBox->AddChild(PercentText);
		if (UHorizontalBoxSlot* HS = Row->AddChildToHorizontalBox(PctBox))
		{
			HS->SetSize(FSlateChildSize(ESlateSizeRule::Automatic));
			HS->SetVerticalAlignment(VAlign_Center);
			HS->SetPadding(FMargin(12.0f, 0.0f, 0.0f, 0.0f));
		}

		if (UVerticalBoxSlot* VS = Info->AddChildToVerticalBox(Row))
		{
			VS->SetPadding(FMargin(0.0f, 12.0f, 0.0f, 0.0f));
		}
	}

	DetailText = MakeText(FText::GetEmpty(), 12, DimTextColor(), 40);
	DetailText->SetVisibility(ESlateVisibility::Collapsed);
	if (UVerticalBoxSlot* VS = Info->AddChildToVerticalBox(DetailText))
	{
		VS->SetPadding(FMargin(0.0f, 6.0f, 0.0f, 0.0f));
	}

	{
		FLinearColor HeaderColor = DimTextColor();
		HeaderColor.A = 0.75f;
		UTextBlock* TipHeader = MakeText(LOCTEXT("TipHeader", "FIELD NOTE"), 10, HeaderColor, 300);
		if (UVerticalBoxSlot* VS = Info->AddChildToVerticalBox(TipHeader))
		{
			VS->SetPadding(FMargin(0.0f, 34.0f, 0.0f, 0.0f));
		}
	}

	{
		USizeBox* TipBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		TipBox->SetMaxDesiredWidth(920.0f);
		TipText = MakeText(FText::GetEmpty(), 14, TipColor(), 20);
		TipText->SetAutoWrapText(true);
		TipBox->AddChild(TipText);
		if (UVerticalBoxSlot* VS = Info->AddChildToVerticalBox(TipBox))
		{
			VS->SetHorizontalAlignment(HAlign_Left);
			VS->SetPadding(FMargin(0.0f, 6.0f, 0.0f, 0.0f));
		}
	}

	// ── Input blocker on top: eats clicks meant for whatever is under
	// the screen and hides the cursor while it's hovered. ──────────────
	InputBlocker = MakeSolid(FLinearColor(0.0f, 0.0f, 0.0f, 0.0f));
	InputBlocker->SetVisibility(ESlateVisibility::Visible);
	InputBlocker->SetCursor(EMouseCursor::None);
	if (UCanvasPanelSlot* S = Root->AddChildToCanvas(InputBlocker))
	{
		S->SetAnchors(FAnchors(0.0f, 0.0f, 1.0f, 1.0f));
		S->SetOffsets(FMargin(0.0f));
	}
}

void UQRLoadingScreenWidget::SetProgress(float Fraction01)
{
	const float P = FMath::Clamp(Fraction01, 0.0f, 1.0f);
	if (BarFillSlot && FMath::Abs(P - LastBarFraction) > 0.0005f)
	{
		BarFillSlot->SetAnchors(FAnchors(0.0f, 0.0f, P, 1.0f));
		LastBarFraction = P;
	}
	const int32 Pct = FMath::Clamp(FMath::FloorToInt(P * 100.0f + 0.001f), 0, 100);
	if (PercentText && Pct != LastPercent)
	{
		PercentText->SetText(FText::FromString(FString::Printf(TEXT("%d%%"), Pct)));
		LastPercent = Pct;
	}
}

void UQRLoadingScreenWidget::SetStageText(const FText& InText)
{
	if (StageText) StageText->SetText(InText);
}

void UQRLoadingScreenWidget::SetDetailText(const FText& InText)
{
	if (!DetailText) return;
	DetailText->SetText(InText);
	DetailText->SetVisibility(InText.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
}

void UQRLoadingScreenWidget::SetReasonText(const FText& InText)
{
	if (!ReasonText) return;
	ReasonText->SetText(InText);
	ReasonText->SetVisibility(InText.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
}

void UQRLoadingScreenWidget::ShowTip(const FText& Tip, bool bInstant)
{
	if (!TipText) return;
	if (bInstant)
	{
		TipText->SetText(Tip);
		TipAlpha = 1.0f;
		bTipFadingOut = false;
		bTipFadingIn = false;
		TipText->SetRenderOpacity(1.0f);
		return;
	}
	PendingTip = Tip;
	bTipFadingOut = true;
	bTipFadingIn = false;
}

void UQRLoadingScreenWidget::SetFading(bool bFading)
{
	// SelfHitTestInvisible keeps the blocker child hit-testable while
	// loading; HitTestInvisible turns the whole tree off during the fade.
	SetVisibility(bFading ? ESlateVisibility::HitTestInvisible : ESlateVisibility::SelfHitTestInvisible);
}

void UQRLoadingScreenWidget::SetScreenOpacity(float Alpha)
{
	SetRenderOpacity(FMath::Clamp(Alpha, 0.0f, 1.0f));
}

void UQRLoadingScreenWidget::AdvanceVisuals(float DeltaSeconds)
{
	if (!TipText || (!bTipFadingOut && !bTipFadingIn)) return;

	constexpr float HalfFadeSeconds = 0.45f;
	const float Step = FMath::Max(0.0f, DeltaSeconds) / HalfFadeSeconds;
	if (bTipFadingOut)
	{
		TipAlpha -= Step;
		if (TipAlpha <= 0.0f)
		{
			TipAlpha = 0.0f;
			TipText->SetText(PendingTip);
			bTipFadingOut = false;
			bTipFadingIn = true;
		}
	}
	else
	{
		TipAlpha += Step;
		if (TipAlpha >= 1.0f)
		{
			TipAlpha = 1.0f;
			bTipFadingIn = false;
		}
	}
	TipText->SetRenderOpacity(TipAlpha);
}

#undef LOCTEXT_NAMESPACE
