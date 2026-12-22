#pragma once
#include "CoreMinimal.h"
#include "Fonts/SlateFontInfo.h"
#include "Styling/ISlateStyle.h"
#include "Styling/SlateColor.h"
struct FSlateBrush; struct FSlateDynamicImageBrush; class UTexture2D;
class FCoreStyle
{
public:
	static TSharedRef<class ISlateStyle> Create(const FName& InStyleSetName = "CoreStyle"); static const ISlateStyle& Get(); static const ISlateStyle& GetCoreStyle(); static TSharedRef<const FCompositeFont> GetDefaultFont(); static FSlateFontInfo GetDefaultFontStyle(const FName InTypefaceFontName, const float InSize, const FFontOutlineSettings& InOutlineSettings = FFontOutlineSettings());
	static const TSharedPtr<FSlateDynamicImageBrush> GetDynamicImageBrush(FName BrushTemplate, FName TextureName, const ANSICHAR* Specifier = nullptr); static const TSharedPtr<FSlateDynamicImageBrush> GetDynamicImageBrush(FName BrushTemplate, UTexture2D* TextureResource, FName TextureName);
	static const TSharedPtr<FSlateDynamicImageBrush> GetDynamicImageBrush(FName BrushTemplate, const ANSICHAR* Specifier, UTexture2D* TextureResource, FName TextureName); static TSharedRef<const FCompositeFont> GetIconFont(); static FSlateFontInfo GetRegularIconFontStyle(const float InSize, const FFontOutlineSettings& InOutlineSettings = FFontOutlineSettings()); static bool IsInitialized();
	static bool IsStarshipStyle(); static void ResetToDefault(); static void SetFocusBrush(FSlateBrush* NewBrush); static void SetInactiveSelectionColor(const FLinearColor& NewColor); static void SetPressedSelectionColor(const FLinearColor& NewColor); static void SetSelectionColor(const FLinearColor& NewColor); static void SetSelectorColor(const FLinearColor& NewColor);
	static void SetStyle(const TSharedRef<class ISlateStyle>& NewStyle); static const int32 RegularTextSize = 9; static const int32 SmallTextSize = 8;
private:
	static TSharedPtr<class ISlateStyle> Instance;
};
