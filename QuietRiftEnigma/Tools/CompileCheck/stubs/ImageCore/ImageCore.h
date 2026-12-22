#pragma once
#include "CoreTypes.h"
#include "Containers/Array.h"
#include "Containers/ArrayView.h"
#include "Math/Color.h"
#include "Templates/SharedPointer.h"
#include "StubAssetTypes.h"
class FFloat16; class FFloat16Color; class FCbObject; struct FImage; namespace UE::Color { enum class EChromaticAdaptationMethod : uint8; }
namespace ERawImageFormat { enum Type : uint8 { G8, BGRA8, BGRE8, RGBA16, RGBA16F, RGBA32F, G16, R16F, R32F, MAX, Invalid = 0xFF }; }
namespace ERawImageFormat { int64 GetBytesPerPixel(Type Format); bool IsHDR(Type Format); const TCHAR* GetName(Type Format); EGammaSpace GetDefaultGammaSpace(Type Format); bool GetFormatNeedsGammaSpace(Type Format); }
struct FImageInfo
{
	FImageInfo(); FImageInfo(int32 InSizeX, int32 InSizeY, int32 InNumSlices, ERawImageFormat::Type InFormat, EGammaSpace InGammaSpace); bool operator==(const FImageInfo& rhs) const;
	ERawImageFormat::Type Format; EGammaSpace GammaSpace; int32 NumSlices; int32 SizeX; int32 SizeY;
	int64 GetBytesPerPixel() const; EGammaSpace GetGammaSpace() const; int64 GetHeight() const; int64 GetImageSizeBytes() const; int64 GetNumPixels() const; int64 GetPixelOffsetBytes(int32 X, int32 Y, int32 Slice) const;
	int64 GetSliceNumPixels() const; int64 GetSliceSizeBytes() const; int64 GetStrideBytes() const; int64 GetWidth() const; bool ImageInfoFromCompactBinary(const FCbObject& InObject);
	void ImageInfoToCompactBinary(FCbObject& OutObject) const; bool IsGammaCorrected() const; bool IsImageInfoValid() const;
};
struct FImageView : public FImageInfo
{
	FImageView(); FImageView(const FImageInfo& InInfo, void* InRawData); FImageView(const FColor* InColors, int32 InSizeX, int32 InSizeY, EGammaSpace InGammaSpace = EGammaSpace::sRGB); FImageView(const FLinearColor* InColors, int32 InSizeX, int32 InSizeY); FImageView(const FFloat16Color* InColors, int32 InSizeX, int32 InSizeY);
	FImageView(void* InData, int32 InSizeX, int32 InSizeY, ERawImageFormat::Type InFormat); FImageView(void* InData, int32 InSizeX, int32 InSizeY, int32 InNumSlices, ERawImageFormat::Type InFormat, EGammaSpace InGammaSpace);
	void* RawData;
	TArrayView64<FColor> AsBGRA8() const; TArrayView64<FColor> AsBGRE8() const; TArrayView64<uint16> AsG16() const; TArrayView64<uint8> AsG8() const; TArrayView64<FFloat16> AsR16F() const; TArrayView64<float> AsR32F() const;
	TArrayView64<uint16> AsRGBA16() const; TArrayView64<FFloat16Color> AsRGBA16F() const; TArrayView64<FLinearColor> AsRGBA32F() const; void CopyTo(FImage& DestImage) const;
	void CopyTo(FImage& DestImage, ERawImageFormat::Type DestFormat, EGammaSpace DestGammaSpace) const; const FLinearColor GetOnePixelLinear(int32 X, int32 Y, int32 Slice) const;
	void* GetPixelPointer(int32 X, int32 Y, int32 Slice) const; FImageView GetSlice(int32 SliceIndex) const;
};
struct FImage : public FImageInfo
{
	FImage(); FImage(const FImage& CopyFrom); FImage(FImage&& MoveFrom); FImage(int32 InSizeX, int32 InSizeY, ERawImageFormat::Type InFormat); FImage(int32 InSizeX, int32 InSizeY, ERawImageFormat::Type InFormat, EGammaSpace InGammaSpace); FImage(int32 InSizeX, int32 InSizeY, int32 InNumSlices, ERawImageFormat::Type InFormat);
	FImage(int32 InSizeX, int32 InSizeY, int32 InNumSlices, ERawImageFormat::Type InFormat, EGammaSpace InGammaSpace); FImage& operator=(const FImage& CopyFrom); FImage& operator=(FImage&& MoveFrom); operator FImageView() const;
	TArray64<uint8> RawData;
	TArrayView64<const FColor> AsBGRA8() const; TArrayView64<FColor> AsBGRA8(); TArrayView64<const FColor> AsBGRE8() const; TArrayView64<FColor> AsBGRE8(); TArrayView64<const uint16> AsG16() const; TArrayView64<uint16> AsG16();
	TArrayView64<const uint8> AsG8() const; TArrayView64<uint8> AsG8(); TArrayView64<FFloat16> AsR16F(); TArrayView64<const FFloat16> AsR16F() const; TArrayView64<const float> AsR32F() const; TArrayView64<float> AsR32F();
	TArrayView64<const uint16> AsRGBA16() const; TArrayView64<uint16> AsRGBA16(); TArrayView64<FFloat16Color> AsRGBA16F(); TArrayView64<const FFloat16Color> AsRGBA16F() const; TArrayView64<FLinearColor> AsRGBA32F();
	TArrayView64<const FLinearColor> AsRGBA32F() const; void ChangeFormat(ERawImageFormat::Type DestFormat, EGammaSpace DestGammaSpace);
	void CopyTo(FImage& DestImage, ERawImageFormat::Type DestFormat, EGammaSpace DestGammaSpace) const; void CopyTo(FImage& DestImage) const; void FreeData(bool bAsyncDetached);
	const FLinearColor GetOnePixelLinear(int32 X, int32 Y, int32 Slice) const; void* GetPixelPointer(int32 X, int32 Y, int32 Slice) const; FImageView GetSlice(int32 SliceIndex) const;
	void Init(int32 InSizeX, int32 InSizeY, ERawImageFormat::Type InFormat); void Init(int32 InSizeX, int32 InSizeY, ERawImageFormat::Type InFormat, EGammaSpace InGammaSpace);
	void Init(int32 InSizeX, int32 InSizeY, int32 InNumSlices, ERawImageFormat::Type InFormat, EGammaSpace InGammaSpace); void Init(const FImageInfo& Info);
	void Init(int32 InSizeX, int32 InSizeY, int32 InNumSlices, ERawImageFormat::Type InFormat); void Linearize(FImage& DestImage) const; void Linearize(uint8 SourceEncoding, FImage& DestImage) const; void Reset();
	void ResizeTo(FImage& DestImage, int32 DestSizeX, int32 DestSizeY, ERawImageFormat::Type DestFormat, EGammaSpace DestGammaSpace) const; void Swap(FImage& Other);
};
struct FSharedImage : public FImage { FSharedImage(); virtual ~FSharedImage(); uint32 AddRef() const; uint32 Release() const; uint32 GetRefCount() const; };
typedef TRefCountPtr<FSharedImage> FSharedImageRef; typedef TRefCountPtr<const FSharedImage> FSharedImageConstRef;
