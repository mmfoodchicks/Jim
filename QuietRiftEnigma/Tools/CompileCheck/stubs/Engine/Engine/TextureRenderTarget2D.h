#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "Engine/TextureRenderTarget.h"
class UTexture2D;
enum ETextureRenderTargetFormat : int { RTF_R8, RTF_RG8, RTF_RGBA8, RTF_RGBA8_SRGB, RTF_R16f, RTF_RG16f, RTF_RGBA16f, RTF_R32f, RTF_RG32f, RTF_RGBA32f, RTF_RGB10A2 };
enum class ETextureRenderTargetSampleCount : uint8 { RTSC_1, RTSC_2, RTSC_4, RTSC_8, RTSC_MAX };
class UTextureRenderTarget2D : public UTextureRenderTarget
{
	UE_STUB_CLASS(UTextureRenderTarget2D, UTextureRenderTarget)
	UTextureRenderTarget2D(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	UPROPERTY() TEnumAsByte<enum TextureAddress> AddressX; UPROPERTY() TEnumAsByte<enum TextureAddress> AddressY; UPROPERTY() uint8 bAutoGenerateMips:1; UPROPERTY() uint8 bForceLinearGamma:1; UPROPERTY() uint8 bGPUSharedFlag:1;
	uint8 bNoFastClear:1; UPROPERTY() uint8 bSupportsUAV:1; UPROPERTY() FLinearColor ClearColor; UPROPERTY() TEnumAsByte<enum TextureAddress> MipsAddressU; UPROPERTY() TEnumAsByte<enum TextureAddress> MipsAddressV;
	UPROPERTY() TEnumAsByte<enum TextureFilter> MipsSamplerFilter; UPROPERTY() TEnumAsByte<enum EPixelFormat> OverrideFormat; UPROPERTY() TEnumAsByte<ETextureRenderTargetFormat> RenderTargetFormat; UPROPERTY() int32 SizeX;
	UPROPERTY() int32 SizeY; UPROPERTY() UE_DEPRECATED(5.0, "bHDR_DEPRECATED") uint8 bHDR_DEPRECATED:1;
	UTexture2D* ConstructTexture2D(UObject* InOuter, const FString& InNewTextureName, EObjectFlags InObjectFlags, uint32 InFlags, TArray<uint8>* InAlphaOverride); int32 GetNumMips() const;
	virtual ETextureRenderTargetSampleCount GetSampleCount() const; ETextureSourceFormat GetTextureFormatForConversionToTexture2D() const; void InitAutoFormat(uint32 InSizeX, uint32 InSizeY);
	void InitCustomFormat(uint32 InSizeX, uint32 InSizeY, EPixelFormat InOverrideFormat, bool bInForceLinearGamma); void ResizeTarget(uint32 InSizeX, uint32 InSizeY); void UpdateResourceImmediate(bool bClearRenderTarget = true);
	void UpdateTexture2D(UTexture2D* InTexture2D, ETextureSourceFormat InTextureFormat, uint32 Flags, TArray<uint8>* AlphaOverride);
	virtual bool CanConvertToTexture(ETextureSourceFormat& OutTextureSourceFormat, EPixelFormat& OutPixelFormat, FText* OutErrorMessage) const; virtual float GetDisplayGamma() const; virtual EPixelFormat GetFormat() const;
	virtual ETextureClass GetRenderTargetTextureClass() const; virtual TSubclassOf<UTexture> GetTextureUClass() const; virtual bool IsSRGB() const; virtual uint32 CalcTextureMemorySizeEnum(ETextureMipCount Enum) const;
	virtual FTextureResource* CreateResource(); virtual EMaterialValueType GetMaterialType() const; virtual uint32 GetSurfaceArraySize() const; virtual float GetSurfaceDepth() const; virtual float GetSurfaceHeight() const;
	virtual float GetSurfaceWidth() const;
protected:
	int32 NumMips;
};
EPixelFormat GetPixelFormatFromRenderTargetFormat(ETextureRenderTargetFormat RTF);
