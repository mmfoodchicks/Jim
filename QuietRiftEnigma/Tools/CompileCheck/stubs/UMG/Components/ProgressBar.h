#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "Styling/SlateTypes.h"
#include "Widgets/SWidget.h"
#include "Widgets/Notifications/SProgressBar.h"
#include "Components/Widget.h"
class SProgressBar;
class UProgressBar : public UWidget
{
	UE_STUB_CLASS(UProgressBar, UWidget)
	UProgressBar(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") TEnumAsByte<EProgressBarFillStyle::Type> BarFillStyle; UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") TEnumAsByte<EProgressBarFillType::Type> BarFillType; UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") bool bIsMarquee; UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") FVector2D BorderPadding;
	UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") FLinearColor FillColorAndOpacity; UPROPERTY() FGetLinearColor FillColorAndOpacityDelegate; UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") float Percent; UPROPERTY() FGetFloat PercentDelegate; UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") FProgressBarStyle WidgetStyle;
	EProgressBarFillStyle::Type GetBarFillStyle() const; EProgressBarFillType::Type GetBarFillType() const; FVector2D GetBorderPadding() const; FLinearColor GetFillColorAndOpacity() const; float GetPercent() const; const FProgressBarStyle& GetWidgetStyle() const; void SetBarFillStyle(EProgressBarFillStyle::Type InBarFillStyle); void SetBarFillType(EProgressBarFillType::Type InBarFillType);
	void SetBorderPadding(FVector2D InBorderPadding); UFUNCTION() void SetFillColorAndOpacity(FLinearColor InColor); UFUNCTION() void SetIsMarquee(bool InbIsMarquee); UFUNCTION() void SetPercent(float InPercent); void SetWidgetStyle(const FProgressBarStyle& InStyle); bool UseMarquee() const; virtual void SynchronizeProperties() override; virtual void ReleaseSlateResources(bool bReleaseChildren) override;
#if WITH_EDITOR
	virtual const FText GetPaletteCategory() override; virtual void OnCreationFromPalette() override;
#endif
protected:
	virtual TSharedRef<SWidget> RebuildWidget() override; TSharedPtr<SProgressBar> MyProgressBar;
#if WITH_EDITOR
	FSlateColor K2_Gate_FillColorAndOpacity();
#endif
};
