#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "UObject/Object.h"
#include "Fonts/CompositeFont.h"
enum class EFontFallback : uint8 { FF_NoFallback, FF_LastResortFallback, FF_Max };
struct FFontOutlineSettings
{
	UE_STUB_STRUCT(FFontOutlineSettings)
	FFontOutlineSettings(); FFontOutlineSettings(int32 InOutlineSize, FLinearColor InColor = FLinearColor::Black);
	UPROPERTY() bool bApplyOutlineToDropShadows; UPROPERTY() bool bMiteredCorners; UPROPERTY() bool bSeparateFillAlpha; UPROPERTY() FLinearColor OutlineColor; UPROPERTY() TObjectPtr<UObject> OutlineMaterial; UPROPERTY() int32 OutlineSize;
	bool IsIdenticalTo(const FFontOutlineSettings& Other) const; bool IsIdenticalToForCaching(const FFontOutlineSettings& Other) const; bool IsVisible() const; void PostSerialize(const FArchive& Ar); bool Serialize(FArchive& Ar); static FFontOutlineSettings NoOutline; friend uint32 GetTypeHash(const FFontOutlineSettings& OutlineSettings);
};
struct FSlateFontInfo
{
	UE_STUB_STRUCT(FSlateFontInfo)
	FSlateFontInfo(); FSlateFontInfo(TSharedPtr<const FCompositeFont> InCompositeFont, const float InSize, const FName& InTypefaceFontName = NAME_None, const FFontOutlineSettings& InOutlineSettings = FFontOutlineSettings()); FSlateFontInfo(const UObject* InFontObject, const float InSize, const FName& InTypefaceFontName = NAME_None, const FFontOutlineSettings& InOutlineSettings = FFontOutlineSettings());
	FSlateFontInfo(const FString& InFontName, float InSize, EFontHinting InHinting = EFontHinting::Default, const FFontOutlineSettings& InOutlineSettings = FFontOutlineSettings()); FSlateFontInfo(const FName& InFontName, float InSize, EFontHinting InHinting = EFontHinting::Default); FSlateFontInfo(const ANSICHAR* InFontName, float InSize, EFontHinting InHinting = EFontHinting::Default); FSlateFontInfo(const WIDECHAR* InFontName, float InSize, EFontHinting InHinting = EFontHinting::Default);
	UPROPERTY() bool bForceMonospaced; UPROPERTY() bool bMaterialIsStencil; TSharedPtr<const FCompositeFont> CompositeFont; EFontFallback FontFallback; UPROPERTY() TObjectPtr<UObject> FontMaterial; UPROPERTY() TObjectPtr<const UObject> FontObject; UPROPERTY() int32 LetterSpacing; UPROPERTY() float MonospacedWidth; UPROPERTY() FFontOutlineSettings OutlineSettings; UPROPERTY() float Size; UPROPERTY() float SkewAmount;
	UPROPERTY() FName TypefaceFontName;
	float GetClampSize() const; float GetClampSkew() const; const FCompositeFont* GetCompositeFont() const; bool HasValidFont() const; bool IsIdenticalTo(const FSlateFontInfo& Other) const; bool IsLegacyIdenticalTo(const FSlateFontInfo& Other) const; void PostSerialize(const FArchive& Ar); bool operator==(const FSlateFontInfo& Other) const;
	void AddReferencedObjects(FReferenceCollector& Collector); friend uint32 GetTypeHash(const FSlateFontInfo& FontInfo);
};
