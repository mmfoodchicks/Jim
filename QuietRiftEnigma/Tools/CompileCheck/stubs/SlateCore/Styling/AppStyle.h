#pragma once
#include "CoreMinimal.h"
#include "Styling/SlateStyle.h"
class FAppStyle
{
public:
	static const ISlateStyle& Get(); static const FName GetAppStyleSetName(); static const FSlateBrush* GetBrush(FName PropertyName, const ANSICHAR* Specifier = nullptr); static const FLinearColor& GetColor(FName PropertyName, const ANSICHAR* Specifier = nullptr); static const FSlateBrush* GetDefaultBrush();
	static const TSharedPtr<FSlateDynamicImageBrush> GetDynamicImageBrush(FName BrushTemplate, FName TextureName, const ANSICHAR* Specifier); static const TSharedPtr<FSlateDynamicImageBrush> GetDynamicImageBrush(FName BrushTemplate, UTexture2D* TextureResource, FName TextureName);
	static const TSharedPtr<FSlateDynamicImageBrush> GetDynamicImageBrush(FName BrushTemplate, const ANSICHAR* Specifier, UTexture2D* TextureResource, FName TextureName); static float GetFloat(FName PropertyName, const ANSICHAR* Specifier = nullptr); static FSlateFontInfo GetFontStyle(FName PropertyName, const ANSICHAR* Specifier = nullptr);
	static const FMargin& GetMargin(FName PropertyName, const ANSICHAR* Specifier = nullptr); static const FSlateBrush* GetNoBrush(); static const FSlateBrush* GetOptionalBrush(FName PropertyName, const ANSICHAR* Specifier = nullptr, const FSlateBrush* const DefaultBrush = FStyleDefaults::GetNoBrush()); static const FSlateColor GetSlateColor(FName PropertyName, const ANSICHAR* Specifier = nullptr);
	static const FSlateSound& GetSound(FName PropertyName, const ANSICHAR* Specifier = nullptr); static UE::Slate::FDeprecateVector2DResult GetVector(FName PropertyName, const ANSICHAR* Specifier = nullptr); template<class T> static const T& GetWidgetStyle(FName PropertyName, const ANSICHAR* Specifier = nullptr); static FName Join(FName A, const ANSICHAR* B); static void SetAppStyleSet(const ISlateStyle& InStyle);
	static void SetAppStyleSetName(const FName& InName);
};
