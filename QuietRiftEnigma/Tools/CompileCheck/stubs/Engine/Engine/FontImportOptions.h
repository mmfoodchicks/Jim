#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "UObject/Object.h"
enum EFontImportCharacterSet : int { FontICS_Default, FontICS_Ansi, FontICS_Symbol, FontICS_MAX };
struct FFontImportOptionsData
{
	UE_STUB_STRUCT(FFontImportOptionsData) FFontImportOptionsData();
	UPROPERTY() uint32 bAlphaOnly:1; UPROPERTY() uint32 bCreatePrintableOnly:1; UPROPERTY() uint32 bEnableAntialiasing:1; UPROPERTY() uint32 bEnableBold:1; UPROPERTY() uint32 bEnableDropShadow:1; UPROPERTY() uint32 bEnableItalic:1; UPROPERTY() uint32 bEnableLegacyMode:1; UPROPERTY() uint32 bEnableUnderline:1; UPROPERTY() uint32 bIncludeASCIIRange:1; UPROPERTY() uint32 bUseDistanceFieldAlpha:1;
	UPROPERTY() TEnumAsByte<EFontImportCharacterSet> CharacterSet; UPROPERTY() FString Chars; UPROPERTY() FString CharsFilePath; UPROPERTY() FString CharsFileWildcard; UPROPERTY() int32 DistanceFieldScaleFactor; UPROPERTY() float DistanceFieldScanRadiusScale; UPROPERTY() int32 ExtendBoxBottom; UPROPERTY() int32 ExtendBoxLeft; UPROPERTY() int32 ExtendBoxRight; UPROPERTY() int32 ExtendBoxTop; UPROPERTY() FString FontName;
	UPROPERTY() FLinearColor ForegroundColor; UPROPERTY() float Height; UPROPERTY() int32 Kerning; UPROPERTY() int32 TexturePageMaxHeight; UPROPERTY() int32 TexturePageWidth; UPROPERTY() FString UnicodeRange; UPROPERTY() int32 XPadding; UPROPERTY() int32 YPadding;
};
class UFontImportOptions : public UObject { UE_STUB_CLASS(UFontImportOptions, UObject) UFontImportOptions(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get()); UPROPERTY() FFontImportOptionsData Data; };
