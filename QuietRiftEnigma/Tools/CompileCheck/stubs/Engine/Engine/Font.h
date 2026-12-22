#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "UObject/Object.h"
#include "Fonts/SlateFontInfo.h"
#include "Fonts/CompositeFont.h"
#include "Engine/FontImportOptions.h"
class UTexture2D;
enum class EFontCacheType : uint8 { Offline, Runtime }; enum class ERuntimeFontSource : uint8 { Asset, CoreStyleDefault };
struct FFontCharacter { UE_STUB_STRUCT(FFontCharacter) UPROPERTY() int32 StartU; UPROPERTY() int32 StartV; UPROPERTY() int32 USize; UPROPERTY() int32 VSize; UPROPERTY() uint8 TextureIndex; UPROPERTY() int32 VerticalOffset; FFontCharacter(); bool Serialize(FArchive& Ar); };
class IFontProviderInterface { public: virtual ~IFontProviderInterface(); virtual const FCompositeFont* GetCompositeFont() const = 0; };
class UFont : public UObject, public IFontProviderInterface
{
	UE_STUB_CLASS(UFont, UObject) UFont(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	UPROPERTY() float Ascent; UPROPERTY() TArray<FFontCharacter> Characters; TMap<uint16, uint16> CharRemap; UPROPERTY() FCompositeFont CompositeFont; UPROPERTY() float Descent; UPROPERTY() float EmScale; UPROPERTY() EFontCacheType FontCacheType; UPROPERTY() FFontImportOptionsData ImportOptions; int32 IsRemapped; UPROPERTY() int32 Kerning; UPROPERTY() float Leading; UPROPERTY() FName LegacyFontName;
	UPROPERTY() int32 LegacyFontSize; UPROPERTY() TArray<int32> MaxCharHeight; UPROPERTY() int32 NumCharacters; UPROPERTY() ERuntimeFontSource RuntimeFontSource; UPROPERTY() float ScalingFactor; TArray<TObjectPtr<UTexture2D>> Textures;
public:
	static FName GetInternalCompositeFontPropertyName(); void CacheCharacterCountAndMaxCharHeight(); int16 GetCharHorizontalOffset(TCHAR InCh) const; int8 GetCharKerning(TCHAR First, TCHAR Second) const; void GetCharSize(TCHAR InCh, float& Width, float& Height) const; virtual const FCompositeFont* GetCompositeFont() const override; float GetFontScalingFactor() const;
	const FCompositeFont& GetInternalCompositeFont() const; FSlateFontInfo GetLegacySlateFontInfo() const; float GetMaxCharHeight() const; FCompositeFont& GetMutableInternalCompositeFont(); void GetStringHeightAndWidth(const FString& InString, int32& Height, int32& Width) const; void GetStringHeightAndWidth(const TCHAR* Text, int32& Height, int32& Width) const; int32 GetStringHeightSize(const TCHAR* Text) const;
	int32 GetStringSize(const TCHAR* Text) const; TCHAR RemapChar(TCHAR CharCode) const; void SetFontScalingFactor(float InScalingFactor); virtual void BeginDestroy() override; virtual void PostLoad() override; virtual void Serialize(FArchive& Ar) override;
};
