#pragma once
#include "CoreMinimal.h"
#include "Engine/Texture.h"
#include "StubAssetTypes.h"
class FTexture2DResource; class FTexture2DArrayResource; class FTexture3DResource; class FVirtualTexture2DResource; class FStreamableTextureResource; class UTexture2D; class FCanvas; class FTextureRenderTarget2DResource; class FTextureRenderTargetResource; struct FResolveRect;
struct FTexture2DMipMap
{
	FTexture2DMipMap(); FTexture2DMipMap(FTexture2DMipMap&&); FTexture2DMipMap(const FTexture2DMipMap&); FTexture2DMipMap(uint32 InSizeX, uint32 InSizeY, uint32 InSizeZ = 1); ~FTexture2DMipMap(); FTexture2DMipMap& operator=(FTexture2DMipMap&&); FTexture2DMipMap& operator=(const FTexture2DMipMap&);
	bool bPagedToDerivedData; FByteBulkData BulkData; uint16 SizeX; uint16 SizeY; uint16 SizeZ;
	bool IsPagedToDerivedData() const; void Serialize(FArchive& Ar, UObject* Owner, int32 MipIndex, bool bSerializeMipData); void SetPagedToDerivedData(bool InValue);
	int64 StoreInDerivedDataCache(FStringView Key, FStringView Name, bool bReplaceExisting);
};
class FRenderResource { public: FRenderResource(); virtual ~FRenderResource(); void InitResource(FRHICommandListBase& RHICmdList); void ReleaseResource(); bool IsInitialized() const; virtual FString GetFriendlyName() const; };
class FTexture : public FRenderResource { public: FTexture(); virtual ~FTexture(); TRefCountPtr<FRHITexture> TextureRHI; bool bGreyScaleFormat; bool bIgnoreGammaConversions; bool bSRGB; virtual uint32 GetSizeX() const; virtual uint32 GetSizeY() const; virtual uint32 GetSizeZ() const; FRHITexture* GetTextureRHI(); };
class FTextureResource : public FTexture
{
public:
	FTextureResource(); virtual ~FTextureResource();
	int32 GetCurrentMipCount() const; virtual FStreamableTextureResource* GetStreamableTextureResource(); virtual const FStreamableTextureResource* GetStreamableTextureResource() const;
	virtual FTexture2DArrayResource* GetTexture2DArrayResource(); virtual const FTexture2DArrayResource* GetTexture2DArrayResource() const; FRHITexture* GetTexture2DArrayRHI() const;
	virtual const FTexture2DResource* GetTexture2DResource() const; virtual FTexture2DResource* GetTexture2DResource(); FRHITexture* GetTexture2DRHI() const; virtual const FTexture3DResource* GetTexture3DResource() const;
	virtual FTexture3DResource* GetTexture3DResource(); FRHITexture* GetTexture3DRHI() const; FRHITextureReference* GetTextureReference() const; virtual const FVirtualTexture2DResource* GetVirtualTexture2DResource() const;
	virtual FVirtualTexture2DResource* GetVirtualTexture2DResource(); virtual bool IsProxy() const; bool IsTextureRHIPartiallyResident() const; void SetTextureReference(FRHITextureReference* TextureReference);
};
struct FReadSurfaceDataFlags_Stub { FReadSurfaceDataFlags_Stub(); };
class FRenderTarget { public: virtual ~FRenderTarget(); virtual FIntPoint GetSizeXY() const = 0; virtual float GetDisplayGamma() const; EPixelFormat GetFormat() const; bool ReadPixels(TArray<FColor>& OutImageData, FReadSurfaceDataFlags_Stub InFlags = FReadSurfaceDataFlags_Stub(), FIntRect InRect = FIntRect(0, 0, 0, 0)); bool ReadLinearColorPixels(TArray<FLinearColor>& OutImageData, FReadSurfaceDataFlags_Stub InFlags = FReadSurfaceDataFlags_Stub(), FIntRect InRect = FIntRect(0, 0, 0, 0)); };
class FTextureRenderTargetResource : public FTextureResource, public FRenderTarget { public: FTextureRenderTargetResource(); virtual ~FTextureRenderTargetResource(); virtual FTextureRenderTarget2DResource* GetTextureRenderTarget2DResource(); virtual void ClampSize(int32 SizeX, int32 SizeY); virtual float GetDisplayGamma() const; };
