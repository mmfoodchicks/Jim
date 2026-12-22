#pragma once
#include "CoreMinimal.h"
#include "Misc/Attribute.h"
struct FSlateColor;
class FWidgetStyle
{
public:
	FWidgetStyle();
	FWidgetStyle& BlendColorAndOpacityTint(const FLinearColor& InTint); FWidgetStyle& BlendOpacity(float InOpacity); const FLinearColor& GetColorAndOpacityTint() const; const FLinearColor& GetForegroundColor() const; const FLinearColor& GetSubduedForegroundColor() const; FWidgetStyle& SetForegroundColor(const FLinearColor& InForeground); FWidgetStyle& SetForegroundColor(const TAttribute<FSlateColor>& InForeground);
	static const float SubdueAmount;
private:
	FLinearColor ColorAndOpacityTint; FLinearColor ForegroundColor; FLinearColor SubduedForeground;
};
