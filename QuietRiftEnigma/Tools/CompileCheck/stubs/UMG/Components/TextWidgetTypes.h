#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "Fonts/FontCache.h"
#include "Framework/Text/TextLayout.h"
#include "Layout/Margin.h"
#include "Components/Widget.h"
struct FShapedTextOptions
{
	UE_STUB_STRUCT(FShapedTextOptions)
	FShapedTextOptions();
	UPROPERTY() uint8 bOverride_TextFlowDirection:1; UPROPERTY() uint8 bOverride_TextShapingMethod:1; UPROPERTY() ETextFlowDirection TextFlowDirection; UPROPERTY() ETextShapingMethod TextShapingMethod;
	bool operator!=(const FShapedTextOptions& Other) const; bool operator==(const FShapedTextOptions& Other) const; template<typename TWidgetType> void SynchronizeShapedTextProperties(TWidgetType& InWidget) const;
};
class UTextLayoutWidget : public UWidget
{
	UE_STUB_CLASS(UTextLayoutWidget, UWidget)
	UTextLayoutWidget(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	bool GetAutoWrapText() const; float GetWrapTextAt() const; void SetApplyLineHeightToBottomLine(bool InApplyLineHeightToBottomLine); void SetAutoWrapText(bool InAutoWrapText); UFUNCTION() virtual void SetJustification(ETextJustify::Type InJustification); void SetLineHeightPercentage(float InLineHeightPercentage); void SetMargin(const FMargin& InMargin); void SetShapedTextOptions(FShapedTextOptions InShapedTextOptions);
	void SetWrappingPolicy(ETextWrappingPolicy InWrappingPolicy); void SetWrapTextAt(float InWrapTextAt);
protected:
	virtual void OnApplyLineHeightToBottomLineChanged(bool InApplyLineHeightToBottomLine); virtual void OnAutoWrapTextChanged(bool InAutoWrapText); virtual void OnJustificationChanged(ETextJustify::Type InJustification); virtual void OnLineHeightPercentageChanged(float InLineHeightPercentage); virtual void OnMarginChanged(const FMargin& InMargin);
	virtual void OnShapedTextOptionsChanged(FShapedTextOptions InShapedTextOptions); virtual void OnWrappingPolicyChanged(ETextWrappingPolicy InWrappingPolicy); virtual void OnWrapTextAtChanged(float InWrapTextAt); UPROPERTY() FShapedTextOptions ShapedTextOptions; UPROPERTY() TEnumAsByte<ETextJustify::Type> Justification; UPROPERTY() ETextWrappingPolicy WrappingPolicy; UPROPERTY() uint8 AutoWrapText:1;
	UPROPERTY() bool ApplyLineHeightToBottomLine; UPROPERTY() float WrapTextAt; UPROPERTY() FMargin Margin; UPROPERTY() float LineHeightPercentage; template<typename TWidgetType> void SynchronizeTextLayoutProperties(TWidgetType& InWidget);
};
