#pragma once
#include "CoreMinimal.h"
#include "Misc/Attribute.h"
#include "Styling/CoreStyle.h"
#include "Styling/SlateColor.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/SLeafWidget.h"
class FPaintArgs; class FSlateWindowElementList; struct FSlateBrush;
// The curve members are left out.
class SThrobber : public SCompoundWidget
{
	public:
		enum EAnimation { Vertical = 0x1 << 0, Horizontal = 0x1 << 1, Opacity = 0x1 << 2, VerticalAndOpacity = Vertical | Opacity, All = Vertical | Horizontal | Opacity, None = 0x0 };
		SLATE_BEGIN_ARGS(SThrobber) {} SLATE_ARGUMENT(const FSlateBrush*, PieceImage) SLATE_ARGUMENT(int32, NumPieces) SLATE_ARGUMENT(EAnimation, Animate) SLATE_END_ARGS()
public:
	void Construct(const FArguments& InArgs); void InvalidatePieceImage(); void SetAnimate(EAnimation InAnimate); void SetNumPieces(int InNumPieces); void SetPieceImage(const FSlateBrush* InPieceImage); virtual bool ComputeVolatility() const override;
private:
	EAnimation Animate; TSharedPtr<SHorizontalBox> HBox; int32 NumPieces; const FSlateBrush* PieceImage;
};
class SCircularThrobber : public SLeafWidget
{
	SLATE_DECLARE_WIDGET(SCircularThrobber, SLeafWidget)
public:
	SLATE_BEGIN_ARGS(SCircularThrobber) {} SLATE_ARGUMENT(const FSlateBrush*, PieceImage) SLATE_ARGUMENT(int32, NumPieces) SLATE_ARGUMENT(float, Period) SLATE_ARGUMENT(float, Radius) SLATE_ATTRIBUTE(FSlateColor, ColorAndOpacity) SLATE_END_ARGS()
public:
	SCircularThrobber(); virtual ~SCircularThrobber();
	void Construct(const FArguments& InArgs); void InvalidatePieceImage(); virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const; void SetNumPieces(int32 InNumPieces); void SetPeriod(float InPeriod);
	void SetPieceImage(const FSlateBrush* InPieceImage); void SetRadius(float InRadius); virtual FVector2D ComputeDesiredSize(float) const override; virtual bool ComputeVolatility() const override;
private:
	bool bColorAndOpacitySet; TSlateAttribute<FSlateColor> ColorAndOpacity; int32 NumPieces; float Period; const FSlateBrush* PieceImage; float Radius;
};
