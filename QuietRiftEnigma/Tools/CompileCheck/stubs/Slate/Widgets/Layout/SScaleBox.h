#pragma once
#include "CoreMinimal.h"
#include "Misc/Attribute.h"
#include "Input/Reply.h"
#include "Styling/SlateColor.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/SWidget.h"
class FArrangedChildren; class FPaintArgs; class FSlateWindowElementList;
namespace EStretchDirection { enum Type : int { Both, DownOnly, UpOnly }; }
namespace EStretch { enum Type : int { None, Fill, ScaleToFit, ScaleToFitX, ScaleToFitY, ScaleToFill, ScaleBySafeZone, UserSpecified, UserSpecifiedWithClipping }; }
class SScaleBox : public SCompoundWidget
{
	SLATE_DECLARE_WIDGET(SScaleBox, SCompoundWidget)
public:
	SLATE_BEGIN_ARGS(SScaleBox) {} SLATE_DEFAULT_SLOT(FArguments, Content) SLATE_ARGUMENT(EHorizontalAlignment, HAlign) SLATE_ARGUMENT(EVerticalAlignment, VAlign) SLATE_ATTRIBUTE(EStretchDirection::Type, StretchDirection) SLATE_ATTRIBUTE(EStretch::Type, Stretch) SLATE_ATTRIBUTE(float, UserSpecifiedScale) SLATE_ATTRIBUTE(bool, IgnoreInheritedScale) SLATE_ARGUMENT(TOptional<FVector2D>, OverrideScreenSize) SLATE_END_ARGS()
public:
	SScaleBox(); virtual ~SScaleBox();
	void Construct(const FArguments& InArgs); void SetContent(TSharedRef<SWidget> InContent); void SetHAlign(EHorizontalAlignment HAlign); void SetIgnoreInheritedScale(bool InIgnoreInheritedScale); void SetOverrideScreenInformation(TOptional<FVector2D> InScreenSize); void SetStretch(EStretch::Type InStretch); void SetStretchDirection(EStretchDirection::Type InStretchDirection);
	void SetUserSpecifiedScale(float InUserSpecifiedScale); void SetVAlign(EVerticalAlignment VAlign); virtual void OnArrangeChildren(const FGeometry& AllottedGeometry, FArrangedChildren& ArrangedChildren) const override;
	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;
protected:
	float ComputeContentScale(const FGeometry& PaintGeometry) const; bool DoesScaleRequireNormalizingPrepassOrLocalGeometry() const; void HandleSafeFrameChangedEvent(); bool IsDesiredSizeDependentOnAreaAndScale() const; void RefreshSafeZoneScale(); virtual FVector2D ComputeDesiredSize(float InScale) const override; virtual bool CustomPrepass(float LayoutScaleMultiplier) override;
	virtual float GetRelativeLayoutScale(int32 ChildIndex, float LayoutScaleMultiplier) const override;
private:
	TOptional<float> ComputedContentScale; TSlateAttribute<bool> IgnoreInheritedScaleAttribute; TOptional<FVector2D> LastAllocatedArea; FVector2D LastFinalOffset; TOptional<FGeometry> LastPaintGeometry; FVector2D LastSlotWidgetDesiredSize; TOptional<FVector2D> NormalizedContentDesiredSize; FDelegateHandle OnSafeFrameChangedHandle; TOptional<FVector2D> OverrideScreenSize; float SafeZoneScale;
	TSlateAttribute<EStretch::Type> StretchAttribute; TSlateAttribute<EStretchDirection::Type> StretchDirectionAttribute; TSlateAttribute<float> UserSpecifiedScaleAttribute;
	void DebugSafeAreaUpdated(const FMargin& NewSafeZone, bool bShouldRecacheMetrics);
};
