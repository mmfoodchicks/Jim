#include "SQRMoviePlayerLoadingScreen.h"
#include "QROrbitLayout.h"
#include "Brushes/SlateDynamicImageBrush.h"
#include "ImageCore.h"
#include "IImageWrapperModule.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Modules/ModuleManager.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Images/SThrobber.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SConstraintCanvas.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "QROrbitalView"

namespace QROrbit
{
	using FBrush = TSharedPtr<FSlateDynamicImageBrush>;
	static const FLinearColor Paper = FLinearColor::FromSRGBColor(FColor(238,244,247));
	static const FLinearColor Dawn = FLinearColor::FromSRGBColor(FColor(255,214,155));
	static const FLinearColor Ice = FLinearColor::FromSRGBColor(FColor(151,222,226));
	static const FLinearColor Silver = FLinearColor::FromSRGBColor(FColor(200,218,229));

	static FBrush Upload(const TCHAR* Key, int32 Width, int32 Height, const TArray<uint8>& Bytes)
	{
		return FSlateDynamicImageBrush::CreateWithImageData(FName(Key), FVector2f(Width,Height),
			Bytes, FLinearColor::White, ESlateBrushTileType::NoTile, ESlateBrushImageType::FullColor);
	}

	// Only called in Construct on the game thread. The menu, viewport
	// and MoviePlayer overlap during travel, so share one renderer resource.
	// A weak cache lets it go when the last view is removed.
	static FBrush LoadArt()
	{
		static TWeakPtr<FSlateDynamicImageBrush> Cached;
		if (auto Existing = Cached.Pin()) return Existing;

		const FString File = FPaths::Combine(FPaths::ProjectDir(),TEXT("Resources/UI/JovianDawn.jpg"));
		TArray<uint8> Bytes;
		FImage Source;
		auto* Decoder = FModuleManager::LoadModulePtr<IImageWrapperModule>(TEXT("ImageWrapper"));
		if (Decoder && FFileHelper::LoadFileToArray(Bytes,*File) &&
			Decoder->DecompressImage(Bytes.GetData(),Bytes.Num(),Source) &&
			Source.SizeX > 0 && Source.SizeY > 0 && Source.SizeX <= 8192 && Source.SizeY <= 8192 &&
			Source.NumSlices == 1 && Source.Format == ERawImageFormat::BGRA8 &&
			Source.RawData.Num() == int64(Source.SizeX)*Source.SizeY*4)
		{
			Bytes.Reset();
			Bytes.Append(Source.RawData.GetData(),int32(Source.RawData.Num()));
			auto Image = Upload(TEXT("QR_JovianDawn"),Source.SizeX,Source.SizeY,Bytes);
			if (Image)
			{
				Cached = Image;
				UE_LOG(LogTemp,Log,TEXT("[QROrbit] Jovian dawn %dx%d ready"),Source.SizeX,Source.SizeY);
				return Image;
			}
		}
		UE_LOG(LogTemp,Warning,TEXT("[QROrbit] No usable orbital art at %s. Using dark background."),*File);
		return nullptr;
	}

	// A narrow alpha texture keeps the caption fade aligned to the
	// viewport even on an extreme crop. The menu needs shade on the left.
	static FBrush LoadShade(bool bMenu)
	{
		static TWeakPtr<FSlateDynamicImageBrush> Cache[2];
		auto& Cached = Cache[bMenu ? 1 : 0];
		if (auto Existing = Cached.Pin()) return Existing;
		TArray<uint8> Mask;
		for (int32 I=0; I<256; ++I)
		{
			Mask.Add(17);
			Mask.Add(10);
			Mask.Add(5);
			Mask.Add(uint8(255*Shade(I/255.,bMenu)+.5));
		}
		auto Result = Upload(bMenu ? TEXT("QR_OrbitMenu") : TEXT("QR_OrbitFooter"),
			bMenu ? 256 : 1,bMenu ? 1 : 256,Mask);
		Cached = Result;
		return Result;
	}

	static TSharedRef<STextBlock> Label(const FText& Value, int32 Size, int32 Spacing,
		FLinearColor Color, bool bBold=false)
	{
		auto Font = FCoreStyle::GetDefaultFontStyle(bBold ? "Bold" : "Regular", Size);
		Font.LetterSpacing = Spacing;
		return SNew(STextBlock).Text(Value).Font(Font).ColorAndOpacity(FSlateColor(Color))
			.ShadowOffset(FVector2D(0,1)).ShadowColorAndOpacity(FLinearColor(0,0,0,.74f));
	}

	static void Place(SConstraintCanvas& Canvas, Region Area, const TSharedRef<SWidget>& Content,
		float MinHeight, EHorizontalAlignment Align=HAlign_Left, EVerticalAlignment VAlign=VAlign_Top)
	{
		Canvas.AddSlot().Anchors(FAnchors(Area.Left,Area.Top,Area.Right,Area.Bottom))
		.Alignment(FVector2D::ZeroVector).Offset(FMargin(0))
		[
			SNew(SScaleBox).Stretch(EStretch::ScaleToFit).HAlign(Align).VAlign(VAlign)
			[
				SNew(SBox).MinDesiredHeight(MinHeight).VAlign(VAlign)[Content]
			]
		];
	}
}

void SQRMoviePlayerLoadingScreen::Construct(const FArguments& InArgs)
{
	check(IsInGameThread());
	bSceneryOnly = InArgs._SceneryOnly;
	White = FCoreStyle::Get().GetBrush("WhiteBrush");
	Art = QROrbit::LoadArt();
	Shade = QROrbit::LoadShade(bSceneryOnly);
	SetClipping(EWidgetClipping::ClipToBounds);
	if (bSceneryOnly)
	{
		SetVisibility(EVisibility::HitTestInvisible);
		return;
	}

	const auto Canvas = SNew(SConstraintCanvas);
	ChildSlot[Canvas];
	QROrbit::Place(*Canvas,QROrbit::Title,
		SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()[QROrbit::Label(LOCTEXT("Title","QUIET RIFT"),38,130,QROrbit::Paper,true)]
		+ SVerticalBox::Slot().AutoHeight().Padding(2,4,0,0)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[QROrbit::Label(LOCTEXT("Subtitle","ENIGMA"),16,510,QROrbit::Dawn)]
			+ SHorizontalBox::Slot().FillWidth(1).Padding(17,0,3,0).VAlign(VAlign_Center)
			[
				SNew(SBox).HeightOverride(1)
				[SNew(SBorder).Padding(0).BorderImage(White).BorderBackgroundColor(FSlateColor(QROrbit::Dawn))]
			]
		],124);
	Reason = QROrbit::Label(InArgs._ReasonText,12,200,QROrbit::Silver);
	QROrbit::Place(*Canvas,QROrbit::Reason,Reason.ToSharedRef(),26,HAlign_Right);

	Stage = QROrbit::Label(InArgs._StageText,22,20,QROrbit::Paper);
	Detail = QROrbit::Label(FText::GetEmpty(),13,15,QROrbit::Silver);
	Detail->SetVisibility(EVisibility::Collapsed);
	const auto StageRow = SNew(SHorizontalBox);
	StageRow->AddSlot().AutoWidth().VAlign(VAlign_Center)[Stage.ToSharedRef()];
	if (InArgs._MapTravel)
	{
		// Map load can block the game thread. Only the movie thread's
		// throbber moves. The numerical value stays at the last real sample.
		StageRow->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(16,0,0,0)[SNew(SThrobber)];
	}
	QROrbit::Place(*Canvas,QROrbit::Stage,
		SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()[StageRow]
		+ SVerticalBox::Slot().AutoHeight().Padding(0,4,0,0)[Detail.ToSharedRef()],
		88,HAlign_Left,VAlign_Bottom);
	Percent = QROrbit::Label(FText::GetEmpty(),23,40,QROrbit::Dawn,true);
	QROrbit::Place(*Canvas,QROrbit::Percent,Percent.ToSharedRef(),48,HAlign_Right,VAlign_Bottom);

	Tip = QROrbit::Label(InArgs._TipText,16,4,QROrbit::Paper);
	Tip->SetWrapTextAt(810.f);
	QROrbit::Place(*Canvas,QROrbit::Note,
		SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()[QROrbit::Label(LOCTEXT("FieldNote","FIELD NOTE"),11,210,QROrbit::Ice,true)]
		+ SVerticalBox::Slot().AutoHeight().Padding(0,7,0,0)[Tip.ToSharedRef()],112);

	// Consume menu clicks until the UMG host begins the reveal. This
	// transparent hit target is absent on the actual menu backdrop.
	Canvas->AddSlot().Anchors(FAnchors(0,0,1,1)).Offset(FMargin(0)).ZOrder(2)
	[
		SNew(SBorder).Padding(0).BorderImage(White).BorderBackgroundColor(FSlateColor(FLinearColor::Transparent))
		.Cursor(EMouseCursor::None)
		.OnMouseButtonDown_Lambda([](const FGeometry&, const FPointerEvent&){ return FReply::Handled(); })
	];
	SetProgress(InArgs._Progress);
}

int32 SQRMoviePlayerLoadingScreen::OnPaint(const FPaintArgs& Args, const FGeometry& Geometry,
	const FSlateRect& Cull, FSlateWindowElementList& Elements, int32 Layer,
	const FWidgetStyle& Style, bool bEnabled) const
{
	const auto Size = Geometry.GetLocalSize();
	if (Size.X<=0 || Size.Y<=0) return Layer;
	const FLinearColor Tint = Style.GetColorAndOpacityTint();
	auto Draw = [&](const FSlateBrush* Brush, double X, double Y, double W, double H, FLinearColor Color)
	{
		if (W<=0 || H<=0 || !Brush) return;
		FSlateDrawElement::MakeBox(Elements,Layer++,
			Geometry.ToPaintGeometry(FVector2f(W,H),FSlateLayoutTransform(FVector2f(X,Y))),
			Brush,ESlateDrawEffect::None,Color*Tint);
	};

	if (Art && Shade)
	{
		const auto ImageSize = Art->GetImageSize();
		const auto P = QROrbit::Cover(Size.X,Size.Y,ImageSize.X,ImageSize.Y,Fraction);
		Draw(Art.Get(),P.X,P.Y,P.Width,P.Height,FLinearColor::White);
		Draw(Shade.Get(),0,0,Size.X,Size.Y,FLinearColor::White);
	}
	else
	{
		Draw(White,0,0,Size.X,Size.Y,FLinearColor(.005f,.013f,.026f));
	}
	if (!bSceneryOnly)
	{
		const double X = QROrbit::Stage.Left*Size.X;
		const double Y = QROrbit::TrackY*Size.Y;
		const double W = (QROrbit::Percent.Right-QROrbit::Stage.Left)*Size.X;
		const double H = FMath::Max(2.,.0037*Size.Y);
		Draw(White,X,Y,W,H,FLinearColor(.065f,.105f,.145f));
		Draw(White,X,Y,W*Fraction,H,QROrbit::Dawn);
		if (Fraction>0)
		{
			const double Cap = FMath::Min(H,W*Fraction);
			Draw(White,X+W*Fraction-Cap,Y-H*.5,Cap,2*H,QROrbit::Paper);
		}
	}
	return SCompoundWidget::OnPaint(Args,Geometry,Cull,Elements,Layer,Style,bEnabled);
}

void SQRMoviePlayerLoadingScreen::SetProgress(float Value)
{
	if (!Percent) return;
	const float Next = FMath::Clamp(Value,0.f,1.f);
	if (Fraction != Next)
	{
		Fraction = Next;
		Invalidate(EInvalidateWidgetReason::Paint);
	}
	const int32 Whole = QROrbit::PercentFor(Fraction);
	if (LastPercent == Whole) return;
	Percent->SetText(FText::FromString(FString::Printf(TEXT("%d%%"),Whole)));
	LastPercent = Whole;
}

void SQRMoviePlayerLoadingScreen::SetStage(const FText& Value)
{
	if (Stage) Stage->SetText(Value);
}

void SQRMoviePlayerLoadingScreen::SetDetail(const FText& Value)
{
	if (!Detail) return;
	Detail->SetText(Value);
	Detail->SetVisibility(Value.IsEmpty() ? EVisibility::Collapsed : EVisibility::HitTestInvisible);
}

void SQRMoviePlayerLoadingScreen::SetReason(const FText& Value)
{
	if (Reason) Reason->SetText(Value);
}

void SQRMoviePlayerLoadingScreen::SetTip(const FText& Value)
{
	if (Tip) Tip->SetText(Value);
}

void SQRMoviePlayerLoadingScreen::SetTipAlpha(float Value)
{
	if (Tip) Tip->SetRenderOpacity(Value);
}

#undef LOCTEXT_NAMESPACE
