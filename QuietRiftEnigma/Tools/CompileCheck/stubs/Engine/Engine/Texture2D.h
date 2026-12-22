#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "Engine/Texture.h"
#include "ImageCoreBP.h"
#include "TextureResource.h"
class FTexture2DResourceMem; class UTextureAllMipDataProviderFactory; struct FUpdateTextureRegion2D;
class UTexture2D : public UTexture
{
	UE_STUB_CLASS(UTexture2D, UTexture)
	UTexture2D(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	UPROPERTY() TEnumAsByte<enum TextureAddress> AddressX; UPROPERTY() TEnumAsByte<enum TextureAddress> AddressY; UPROPERTY() uint8 bHasBeenPaintedInEditor:1; TMap<FString, FTexturePlatformData*> CookedPlatformData;
	UPROPERTY() TObjectPtr<UTexture2D> CPUCopyTexture; UPROPERTY() int32 FirstResourceMemMip; FTexture2DResourceMem* ResourceMem;
	static UTexture2D* CreateTransient(int32 InSizeX, int32 InSizeY, EPixelFormat InFormat = PF_B8G8R8A8, const FName InName = NAME_None, TConstArrayView64<uint8> InImageData = TConstArrayView64<uint8>());
	static UTexture2D* CreateTransientFromImage(const FImage* InImage, const FName InName); static float GetGlobalMipMapLODBias();
	UFUNCTION() FSharedImageConstRefBlueprint Blueprint_GetCPUCopy() const; UFUNCTION() int32 Blueprint_GetSizeX() const; UFUNCTION() int32 Blueprint_GetSizeY() const; int32 CalcTextureMemorySize(int32 MipCount) const;
	UTextureAllMipDataProviderFactory* GetAllMipProvider() const; FSharedImageConstRef GetCPUCopy() const; UTexture2D* GetCPUCopyTexture(); int32 GetExtData() const; FIntPoint GetImportedSize() const;
	virtual bool GetInitialMipData(int32 InFirstMipToLoad, TArrayView<void*> OutMipData, TArrayView<int64> OutMipSize); int32 GetMinTextureResidentMipCount() const; void GetMipData(int32 FirstMipToLoad, void** OutMipData);
	int32 GetMipTailBaseIndex() const; int32 GetNumMips() const; int32 GetNumMipsAllowed(bool bIgnoreMinResidency) const; int32 GetNumResidentMips() const; EPixelFormat GetPixelFormat(uint32 LayerIndex) const;
	FTexturePlatformData* GetPlatformData(); const FTexturePlatformData* GetPlatformData() const; const TIndirectArray<FTexture2DMipMap>& GetPlatformMips() const;
	bool GetResourceMemSettings(int32 FirstMipIdx, int32& OutSizeX, int32& OutSizeY, int32& OutNumMips, uint32& OutTexCreateFlags); int32 GetSizeX() const; int32 GetSizeY() const; bool GetSourceArtCRC(uint32& OutSourceCRC);
	bool HasAlphaChannel() const; bool HasSameSourceArt(UTexture2D* InTexture); virtual bool IsVirtualTexturedWithContinuousUpdate() const; virtual bool IsVirtualTexturedWithSinglePhysicalPool() const;
	virtual bool IsVirtualTexturedWithSinglePhysicalSpace() const; virtual void RefreshSamplerStates(); void SetPlatformData(FTexturePlatformData* PlatformData); void TemporarilyDisableStreaming();
	virtual bool AreDownscalePropertiesEditable() const; virtual uint32 CalcTextureMemorySizeEnum(ETextureMipCount Enum) const; virtual FTextureResource* CreateResource();
	virtual float GetAverageBrightness(bool bIgnoreTrueBlack, bool bUseGrayscale); virtual TMap<FString, FTexturePlatformData*>* GetCookedPlatformData(); virtual EMaterialValueType GetMaterialType() const;
	virtual FTexturePlatformData** GetRunningPlatformData(); virtual uint32 GetSurfaceArraySize() const; virtual float GetSurfaceDepth() const; virtual float GetSurfaceHeight() const; virtual float GetSurfaceWidth() const;
	virtual TextureAddress GetTextureAddressX() const; virtual TextureAddress GetTextureAddressY() const; virtual ETextureClass GetTextureClass() const; virtual bool IsCurrentlyVirtualTextured() const;
	virtual bool IsDefaultTexture() const; virtual int32 CalcCumulativeLODSize(int32 NumLODs) const; virtual bool StreamIn(int32 NewMipCount, bool bHighPrio); virtual bool StreamOut(int32 NewMipCount);
protected:
	UPROPERTY() uint8 bTemporarilyDisableStreaming:1; FIntPoint ImportedSize; FTexturePlatformData* PrivatePlatformData;
};
