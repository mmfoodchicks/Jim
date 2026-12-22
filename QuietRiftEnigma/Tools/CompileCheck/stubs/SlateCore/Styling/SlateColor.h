#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "Styling/WidgetStyle.h"
enum class EStyleColor : uint8;
enum class ESlateColorStylingMode : uint8 { UseColor_Specified, UseColor_ColorTable, UseColor_Foreground, UseColor_Foreground_Subdued, UseColor_UseStyle };
struct FSlateColor
{
	UE_STUB_STRUCT(FSlateColor)
	FSlateColor(); FSlateColor(const FLinearColor& InColor); FSlateColor(const FColor InColor); FSlateColor(EStyleColor InColorTableId); FSlateColor(const TSharedRef<FLinearColor>& InColor); FSlateColor(const FSlateColor&) = default; FSlateColor& operator=(const FSlateColor&) = default; ~FSlateColor() = default;
	const FLinearColor& GetColor(const FWidgetStyle& InWidgetStyle) const; FLinearColor GetSpecifiedColor() const; bool IsColorSpecified() const; void Unlink(); static FSlateColor UseForeground(); static FSlateColor UseStyle(); static FSlateColor UseSubduedForeground(); bool operator!=(const FSlateColor& Other) const; bool operator==(const FSlateColor& Other) const;
protected:
	const FLinearColor& GetColorFromTable() const; FSlateColor(ESlateColorStylingMode InColorUseRule); UPROPERTY() FLinearColor SpecifiedColor; UPROPERTY() ESlateColorStylingMode ColorUseRule; UPROPERTY() EStyleColor ColorTableId;
};
uint32 GetTypeHash(const FSlateColor& InSlateColor);
