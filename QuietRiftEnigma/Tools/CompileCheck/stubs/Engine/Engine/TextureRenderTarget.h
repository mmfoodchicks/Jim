#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "Engine/Texture.h"
#include "ImageCore.h"
class FTextureRenderTargetResource;
enum EConstructTextureFlags : uint32 { CTF_Default = 0, CTF_SRGB = 0x01, CTF_Compress = 0x02, CTF_RemapAlphaAsMasked = 0x04, CTF_ForceOneMip = 0x08, CTF_ForceOpaque = 0x10, CTF_AllowMips = 0x20, CTF_SkipPostEdit = 0x40 };
class UTextureRenderTarget : public UTexture
{
	UE_STUB_CLASS(UTextureRenderTarget, UTexture)
	UTextureRenderTarget(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	uint32 bCanCreateUAV:1; uint32 bNeedsTwoCopies:1; uint32 bTargetArraySlicesIndependently:1; UPROPERTY() float TargetGamma;
	static float GetDefaultDisplayGamma(); static ERawImageFormat::Type GetReadPixelsFormat(EPixelFormat PF, bool bIsVolume);
	virtual bool CanConvertToTexture(ETextureSourceFormat& OutTextureSourceFormat, EPixelFormat& OutPixelFormat, FText* OutErrorMessage) const; bool CanConvertToTexture(FText* OutErrorMessage) const;
	UTexture* ConstructTexture(UObject* InOuter, const FString& InNewTextureName, EObjectFlags InObjectFlags, EConstructTextureFlags InFlags, const TArray<uint8>* InAlphaOverride, FText* OutErrorMessage);
	FTextureRenderTargetResource* GameThread_GetRenderTargetResource(); virtual float GetDisplayGamma() const; virtual EPixelFormat GetFormat() const; FTextureRenderTargetResource* GetRenderTargetResource();
	virtual ETextureClass GetRenderTargetTextureClass() const; virtual TSubclassOf<UTexture> GetTextureUClass() const; virtual bool IsSRGB() const; virtual FTextureResource* CreateResource();
	virtual EMaterialValueType GetMaterialType() const; virtual ETextureClass GetTextureClass() const;
protected:
	ETextureSourceFormat ValidateTextureFormatForConversionToTextureInternal(EPixelFormat InFormat, const TArrayView<const EPixelFormat>& InCompatibleFormats, FText* OutErrorMessage) const;
};
