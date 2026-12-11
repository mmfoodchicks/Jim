#include "SQRMoviePlayerLoadingScreen.h"
#include "QRLoadingScreenWidget.h"   // QRLoadingLook: shared palette, Jupiter bands, copy
#include "Styling/CoreStyle.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Images/SThrobber.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SConstraintCanvas.h"
#include "Widgets/Text/STextBlock.h"

void SQRMoviePlayerLoadingScreen::Construct(const FArguments& InArgs)
{
	using namespace QRLoadingLook;

	// Default brush = solid quad (tinted by each border's background colour).
	SolidBrush = FSlateBrush();
	RoundBrush = FSlateBrush();
	RoundBrush.DrawAs = ESlateBrushDrawType::RoundedBox;
	RoundBrush.OutlineSettings.RoundingType = ESlateBrushRoundingType::HalfHeightRadius;

	// ── Sky strips + basalt ground ──────────────────────────────────
	TSharedRef<SVerticalBox> Sky = SNew(SVerticalBox);
	for (int32 i = 0; i < SkyStripCount; ++i)
	{
		const float T = (static_cast<float>(i) + 0.5f) / static_cast<float>(SkyStripCount);
		Sky->AddSlot()
		.FillHeight(HorizonFraction / static_cast<float>(SkyStripCount))
		[
			SNew(SBorder)
			.BorderImage(&SolidBrush)
			.BorderBackgroundColor(FSlateColor(SkyColor(T)))
			.Padding(0.0f)
		];
	}
	Sky->AddSlot()
	.FillHeight(1.0f - HorizonFraction)
	[
		SNew(SBorder)
		.BorderImage(&SolidBrush)
		.BorderBackgroundColor(FSlateColor(GroundColor()))
		.Padding(0.0f)
	];

	// ── Jupiter: rim, face, bands ───────────────────────────────────
	TSharedRef<SConstraintCanvas> Bands = SNew(SConstraintCanvas);
	for (const FJupiterBand& Band : JupiterBands())
	{
		float X = 0.0f, Y = 0.0f, W = 0.0f, H = 0.0f;
		BandRect(Band, X, Y, W, H);
		if (W <= 1.0f || H <= 0.0f) continue;
		Bands->AddSlot()
		.Anchors(FAnchors(0.0f, 0.0f))
		.Alignment(FVector2D(0.0f, 0.0f))
		.Offset(FMargin(X, Y, W, H))
		[
			SNew(SBorder)
			.BorderImage(&RoundBrush)
			.BorderBackgroundColor(FSlateColor(Band.Color))
			.Padding(0.0f)
		];
	}

	FSlateFontInfo TitleFont = FCoreStyle::GetDefaultFontStyle("Regular", 30);
	TitleFont.LetterSpacing = 450;
	FSlateFontInfo ReasonFont = FCoreStyle::GetDefaultFontStyle("Regular", 11);
	ReasonFont.LetterSpacing = 300;
	FSlateFontInfo StageFont = FCoreStyle::GetDefaultFontStyle("Regular", 18);
	StageFont.LetterSpacing = 80;
	FSlateFontInfo TipFont = FCoreStyle::GetDefaultFontStyle("Regular", 14);
	TipFont.LetterSpacing = 20;

	ChildSlot
	[
		SNew(SOverlay)

		+ SOverlay::Slot()
		[
			Sky
		]

		+ SOverlay::Slot()
		[
			SNew(SConstraintCanvas)

			+ SConstraintCanvas::Slot()
			.Anchors(FAnchors(JupiterAnchorX, JupiterAnchorY))
			.Alignment(FVector2D(0.5f, 0.5f))
			.Offset(FMargin(0.0f))
			.AutoSize(true)
			[
				SNew(SBox)
				.WidthOverride(JupiterDiameter)
				.HeightOverride(JupiterDiameter)
				[
					SNew(SOverlay)
					+ SOverlay::Slot()
					[
						SNew(SBorder)
						.BorderImage(&RoundBrush)
						.BorderBackgroundColor(FSlateColor(JupiterLimbColor()))
						.Padding(0.0f)
					]
					+ SOverlay::Slot()
					.Padding(JupiterLimbWidth)
					[
						SNew(SBorder)
						.BorderImage(&RoundBrush)
						.BorderBackgroundColor(FSlateColor(JupiterColor()))
						.Padding(0.0f)
					]
					+ SOverlay::Slot()
					[
						Bands
					]
				]
			]

			// Title block, top left.
			+ SConstraintCanvas::Slot()
			.Anchors(FAnchors(0.06f, 0.08f))
			.Alignment(FVector2D(0.0f, 0.0f))
			.Offset(FMargin(0.0f))
			.AutoSize(true)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot()
				.AutoHeight()
				[
					SNew(STextBlock)
					.Text(TitleText())
					.Font(TitleFont)
					.ColorAndOpacity(FSlateColor(TitleColor()))
				]
				+ SVerticalBox::Slot()
				.AutoHeight()
				.Padding(0.0f, 12.0f, 0.0f, 0.0f)
				[
					SNew(STextBlock)
					.Text(InArgs._ReasonText)
					.Font(ReasonFont)
					.ColorAndOpacity(FSlateColor(DimTextColor()))
				]
			]

			// Stage line + throbber + tip, bottom, over the basalt.
			+ SConstraintCanvas::Slot()
			.Anchors(FAnchors(0.06f, 1.0f, 0.94f, 1.0f))
			.Alignment(FVector2D(0.0f, 1.0f))
			.Offset(FMargin(0.0f, -64.0f, 0.0f, 0.0f))
			.AutoSize(true)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot()
				.AutoHeight()
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot()
					.AutoWidth()
					.VAlign(VAlign_Center)
					[
						SNew(STextBlock)
						.Text(InArgs._StageText)
						.Font(StageFont)
						.ColorAndOpacity(FSlateColor(TextColor()))
					]
					+ SHorizontalBox::Slot()
					.AutoWidth()
					.VAlign(VAlign_Center)
					.Padding(16.0f, 0.0f, 0.0f, 0.0f)
					[
						SNew(SThrobber)
					]
				]
				+ SVerticalBox::Slot()
				.AutoHeight()
				.Padding(0.0f, 40.0f, 0.0f, 0.0f)
				[
					SNew(SBox)
					.MaxDesiredWidth(920.0f)
					[
						SNew(STextBlock)
						.Text(InArgs._TipText)
						.Font(TipFont)
						.AutoWrapText(true)
						.ColorAndOpacity(FSlateColor(TipColor()))
					]
				]
			]
		]
	];
}
