#pragma once
#include "CoreMinimal.h"
#include "ImageCore.h"
#include "Engine/TextureDefines.h"
class UVolumeTexture; class UTexture2DArray;
class UTexture; class UTexture2D; class UTextureCube; class UTextureRenderTarget; class UTextureRenderTarget2D; class UTextureRenderTargetCube; class UTextureRenderTargetVolume; class FRenderTarget; class UObject; enum class EImageFormat : int8;
struct FCreateTexture2DParameters { bool bUseAlpha; TextureCompressionSettings CompressionSettings; bool bDeferCompression; bool bSRGB; bool bVirtualTexture; TextureMipGenSettings MipGenSettings; TextureGroup TextureGroup_Stub; FCreateTexture2DParameters(); };
class FImageUtils
{
public:
	static bool CompressImage(TArray64<uint8>& OutData, const TCHAR* ToFormatExtension, const FImageView& InImage, int32 Quality = 0);
	static void CompressImageArray(int32 ImageWidth, int32 ImageHeight, const TArray<FColor>& SrcData, TArray<uint8>& DstData); static UTextureCube* CreateCheckerboardCubeTexture(FColor ColorOne, FColor ColorTwo, int32 CheckerSize);
	static UTexture2D* CreateCheckerboardTexture(FColor ColorOne, FColor ColorTwo, int32 CheckerSize); static UTexture2DArray* CreateCheckerboardTexture2DArray(FColor ColorOne, FColor ColorTwo, int32 CheckerSize, int32 ArraySize);
	static UVolumeTexture* CreateCheckerboardVolumeTexture(FColor ColorOne, FColor ColorTwo, int32 CheckerSize);
	static UTexture* CreateTexture(ETextureClass TextureClass, const FImageView& Image, UObject* Outer, const FString& Name, EObjectFlags Flags = RF_NoFlags, bool DoPostEditChange = true);
	static UTexture2D* CreateTexture2D(int32 SrcWidth, int32 SrcHeight, const TArray<FColor>& SrcData, UObject* Outer, const FString& Name, const EObjectFlags& Flags, const FCreateTexture2DParameters& InParams);
	static UTexture2D* CreateTexture2DFromImage(const FImageView& Image); static void CropAndScaleImage(int32 SrcWidth, int32 SrcHeight, int32 DesiredWidth, int32 DesiredHeight, const TArray<FColor>& SrcData, TArray<FColor>& DstData);
	static bool DecompressImage(const void* InCompressedData, int64 InCompressedSize, FImage& OutImage); static bool ExportRenderTarget2DAsEXR(UTextureRenderTarget2D* TexRT, FArchive& Ar);
	static bool ExportRenderTarget2DAsHDR(UTextureRenderTarget2D* TexRT, FArchive& Ar); static bool ExportRenderTarget2DAsPNG(UTextureRenderTarget2D* TexRT, FArchive& Ar);
	static bool ExportRenderTargetCubeAsHDR(UTextureRenderTargetCube* TexRT, FArchive& Ar); static bool ExportRenderTargetToDDS(TArray64<uint8>& OutData, UTextureRenderTarget* TexRT);
	static bool ExportTexture2DAsHDR(UTexture2D* TexRT, FArchive& Ar); static bool ExportTextureCubeAsHDR(UTextureCube* TexRT, FArchive& Ar);
	static bool ExportTextureSourceToDDS(TArray64<uint8>& OutData, UTexture* Texture, int BlockIndex, int LayerIndex); static bool GetRawData(UTextureRenderTarget2D* TexRT, TArray64<uint8>& RawData);
	static bool GetRenderTargetImage(UTextureRenderTarget* TexRT, FImage& OutImage, const FIntRect& Rect); static bool GetRenderTargetImage(UTextureRenderTarget* TexRT, FImage& OutImage);
	static bool GetTexture2DSourceImage(UTexture2D* Texture, FImage& OutImage);
	static void ImageResize(int32 SrcWidth, int32 SrcHeight, const TArrayView<const FColor>& SrcData, int32 DstWidth, int32 DstHeight, const TArrayView<FColor>& DstData, bool bResizeSRGBinLinearSpace, bool bForceOpaqueOutput);
	static void ImageResize(int32 SrcWidth, int32 SrcHeight, const TArray<FColor>& SrcData, int32 DstWidth, int32 DstHeight, TArray<FColor>& DstData, bool bResizeSRGBinLinearSpace, bool bForceOpaqueOutput);
	static void ImageResize(int32 SrcWidth, int32 SrcHeight, const TArrayView64<const FLinearColor>& SrcData, int32 DstWidth, int32 DstHeight, const TArrayView64<FLinearColor>& DstData);
	static void ImageResize(int32 SrcWidth, int32 SrcHeight, const TArray64<FLinearColor>& SrcData, int32 DstWidth, int32 DstHeight, TArray64<FLinearColor>& DstData);
	static UTexture2D* ImportBufferAsTexture2D(const TArray<uint8>& Buffer); static UTexture2D* ImportBufferAsTexture2D(TArrayView64<const uint8> Buffer); static UTexture2D* ImportFileAsTexture2D(const FString& Filename);
	static bool LoadImage(const TCHAR* Filename, FImage& OutImage); static void PNGCompressImageArray(int32 ImageWidth, int32 ImageHeight, const TArrayView64<const FColor>& SrcData, TArray64<uint8>& DstData);
	static bool SaveImageAutoFormat(const TCHAR* Filename, const FImageView& InImage, int32 Quality = 0); static bool SaveImageByExtension(const TCHAR* Filename, const FImageView& InImage, int32 Quality = 0);
	static void ThumbnailCompressImageArray(int32 ImageWidth, int32 ImageHeight, const TArray<FColor>& SrcData, TArray<uint8>& DstData);
};
