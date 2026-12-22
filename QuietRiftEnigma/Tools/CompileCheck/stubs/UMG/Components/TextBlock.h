#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "Fonts/SlateFontInfo.h"
#include "Styling/SlateBrush.h"
#include "Styling/SlateColor.h"
#include "Styling/SlateTypes.h"
#include "Types/SlateEnums.h"
#include "Widgets/SWidget.h"
#include "Components/TextWidgetTypes.h"
class SInvalidationPanel; class STextBlock; class UMaterialInstanceDynamic; class UMaterialInterface;
class UTextBlock : public UTextLayoutWidget
{
	UE_STUB_CLASS(UTextBlock, UTextLayoutWidget)
	UTextBlock(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	UPROPERTY() bool bWrapWithInvalidationPanel; UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") FSlateColor ColorAndOpacity; UPROPERTY() FGetSlateColor ColorAndOpacityDelegate; UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") FSlateFontInfo Font; UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") float MinDesiredWidth;
	UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") FLinearColor ShadowColorAndOpacity; UPROPERTY() FGetLinearColor ShadowColorAndOpacityDelegate; UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") FVector2D ShadowOffset; UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") FSlateBrush StrikeBrush; UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") FText Text;
	UPROPERTY() FGetText TextDelegate; UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") ETextOverflowPolicy TextOverflowPolicy; UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") ETextTransformPolicy TextTransformPolicy;
	FSlateColor GetColorAndOpacity() const; UFUNCTION() UMaterialInstanceDynamic* GetDynamicFontMaterial(); UFUNCTION() UMaterialInstanceDynamic* GetDynamicOutlineMaterial(); const FSlateFontInfo& GetFont() const; float GetMinDesiredWidth() const; FLinearColor GetShadowColorAndOpacity() const; FVector2D GetShadowOffset() const; const FSlateBrush& GetStrikeBrush() const; UFUNCTION() FText GetText() const;
	ETextOverflowPolicy GetTextOverflowPolicy() const; ETextTransformPolicy GetTextTransformPolicy() const; void HandleTextCommitted(const FText& InText, ETextCommit::Type CommitteType); UFUNCTION() void SetAutoWrapText(bool InAutoTextWrap); UFUNCTION() void SetColorAndOpacity(FSlateColor InColorAndOpacity); UFUNCTION() void SetFont(FSlateFontInfo InFontInfo);
	UFUNCTION() void SetFontMaterial(UMaterialInterface* InMaterial); UFUNCTION() void SetFontOutlineMaterial(UMaterialInterface* InMaterial); UFUNCTION() void SetMinDesiredWidth(float InMinDesiredWidth); UFUNCTION() void SetOpacity(float InOpacity); UFUNCTION() void SetShadowColorAndOpacity(FLinearColor InShadowColorAndOpacity); UFUNCTION() void SetShadowOffset(FVector2D InShadowOffset);
	UFUNCTION() void SetStrikeBrush(FSlateBrush InStrikeBrush); UFUNCTION() virtual void SetText(FText InText); UFUNCTION() void SetTextOverflowPolicy(ETextOverflowPolicy InOverflowPolicy); UFUNCTION() void SetTextTransformPolicy(ETextTransformPolicy InTransformPolicy); virtual void SynchronizeProperties() override; virtual void ReleaseSlateResources(bool bReleaseChildren) override;
#if WITH_EDITOR
	virtual FString GetLabelMetadata() const override; virtual const FText GetPaletteCategory() override; virtual void OnCreationFromPalette() override; virtual bool CanEditChange(const FProperty* InProperty) const override;
#endif
protected:
	virtual TAttribute<FText> GetDisplayText(); EVisibility GetTextWarningImageVisibility() const; virtual void OnFontChanged(); virtual void OnTextChanged(); virtual void OnApplyLineHeightToBottomLineChanged(bool InApplyLineHeightToBottomLine) override; virtual void OnAutoWrapTextChanged(bool InAutoWrapText) override; virtual void OnJustificationChanged(ETextJustify::Type InJustification) override;
	virtual void OnLineHeightPercentageChanged(float InLineHeightPercentage) override; virtual void OnMarginChanged(const FMargin& InMargin) override; virtual void OnShapedTextOptionsChanged(FShapedTextOptions InShapedTextOptions) override; virtual void OnWrappingPolicyChanged(ETextWrappingPolicy InWrappingPolicy) override; virtual void OnWrapTextAtChanged(float InWrapTextAt) override;
	virtual TSharedPtr<SWidget> GetAccessibleWidget() const override; virtual void OnBindingChanged(const FName& Property) override; virtual TSharedRef<SWidget> RebuildWidget() override; TSharedPtr<STextBlock> MyTextBlock; TSharedPtr<SInvalidationPanel> MyInvalidationPanel; UPROPERTY() bool bSimpleTextMode;
#if WITH_EDITOR
	FSlateColor K2_Gate_ColorAndOpacity(); FLinearColor K2_Gate_ShadowColorAndOpacity(); FText K2_Gate_Text();
#endif
};
