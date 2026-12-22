#pragma once
#include "CoreMinimal.h"
#include "Math/Range.h"
#include "UObject/ObjectMacros.h"
#include "UObject/Object.h"
enum class EFontHinting : uint8 { Default, Auto, AutoLight, Monochrome, None };
enum class EFontLoadingPolicy : uint8 { LazyLoad, Stream, Inline };
enum class EFontLayoutMethod : uint8 { Metrics, BoundingBox };
class UFontBulkData;
struct FFontData { UE_STUB_STRUCT(FFontData) FFontData(); explicit FFontData(const UObject* const InFontFaceAsset, const int32 InSubFaceIndex = 0); explicit FFontData(FString InFontFilename, const EFontHinting InHinting, const EFontLoadingPolicy InLoadingPolicy, const int32 InSubFaceIndex = 0); bool HasFont() const; const FString& GetFontFilename() const; EFontHinting GetHinting() const; EFontLoadingPolicy GetLoadingPolicy() const; int32 GetSubFaceIndex() const; EFontLayoutMethod GetLayoutMethod() const; const UObject* GetFontFaceAsset() const; bool operator==(const FFontData& Other) const; };
struct FTypefaceEntry { UE_STUB_STRUCT(FTypefaceEntry) UPROPERTY() FName Name; UPROPERTY() FFontData Font; FTypefaceEntry(); FTypefaceEntry(const FName& InFontName); FTypefaceEntry(const FName& InFontName, FString InFontFilename, const EFontHinting InHinting, const EFontLoadingPolicy InLoadingPolicy); };
struct FTypeface { UE_STUB_STRUCT(FTypeface) UPROPERTY() TArray<FTypefaceEntry> Fonts; FTypeface(); FTypeface(const FName& InFontName, FString InFontFilename, const EFontHinting InHinting, const EFontLoadingPolicy InLoadingPolicy); FTypeface& AppendFont(const FName& InFontName, FString InFontFilename, const EFontHinting InHinting, const EFontLoadingPolicy InLoadingPolicy); };
struct FCompositeFallbackFont { UE_STUB_STRUCT(FCompositeFallbackFont) UPROPERTY() FTypeface Typeface; UPROPERTY() float ScalingFactor; FCompositeFallbackFont(); };
struct FCompositeSubFont : public FCompositeFallbackFont { UE_STUB_STRUCT(FCompositeSubFont) UPROPERTY() TArray<TRange<int32>> CharacterRanges; UPROPERTY() FString Cultures; FCompositeSubFont(); };
struct FCompositeFont
{
	UE_STUB_STRUCT(FCompositeFont)
	FCompositeFont(); FCompositeFont(const FName& InFontName, FString InFontFilename, const EFontHinting InHinting, const EFontLoadingPolicy InLoadingPolicy);
	UPROPERTY() bool bEnableAscentDescentOverride; UPROPERTY() FTypeface DefaultTypeface; UPROPERTY() FCompositeFallbackFont FallbackTypeface; int32 HistoryRevision; UPROPERTY() TArray<FCompositeSubFont> SubTypefaces;
	bool IsAscentDescentOverrideEnabled() const; void MakeDirty();
};
