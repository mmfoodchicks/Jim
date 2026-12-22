#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "Engine/Texture.h"
#include "StubAssetTypes.h"
enum ESamplerAddressMode : int { AM_Wrap, AM_Clamp, AM_Mirror, AM_Border };
struct FTexture2DDynamicCreateInfo
{
	FTexture2DDynamicCreateInfo(EPixelFormat InFormat = PF_B8G8R8A8, bool InIsResolveTarget = false, bool InSRGB = true, TextureFilter InFilter = TF_Default, ESamplerAddressMode InSamplerAddressMode = AM_Wrap);
	EPixelFormat Format; bool bIsResolveTarget; bool bSRGB; TextureFilter Filter; ESamplerAddressMode SamplerAddressMode;
};
class UTexture2DDynamic : public UTexture
{
	UE_STUB_CLASS(UTexture2DDynamic, UTexture)
	UTexture2DDynamic(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	uint8 bIsResolveTarget:1; UPROPERTY() TEnumAsByte<enum EPixelFormat> Format; int32 NumMips; ESamplerAddressMode SamplerAddressMode; int32 SizeX; int32 SizeY;
	static UTexture2DDynamic* Create(int32 InSizeX, int32 InSizeY, EPixelFormat InFormat); static UTexture2DDynamic* Create(int32 InSizeX, int32 InSizeY, const FTexture2DDynamicCreateInfo& InCreateInfo = FTexture2DDynamicCreateInfo());
	static UTexture2DDynamic* Create(int32 InSizeX, int32 InSizeY, EPixelFormat InFormat, bool InIsResolveTarget);
	void Init(int32 InSizeX, int32 InSizeY, EPixelFormat InFormat = PF_B8G8R8A8, bool InIsResolveTarget = false); virtual FTextureResource* CreateResource(); virtual EMaterialValueType GetMaterialType() const;
	virtual uint32 GetSurfaceArraySize() const; virtual float GetSurfaceDepth() const; virtual float GetSurfaceHeight() const; virtual float GetSurfaceWidth() const; virtual ETextureClass GetTextureClass() const;
};
