#pragma once
#include "CoreMinimal.h"
#include "ImageCore.h"
enum class EImageFormat : int8 { Invalid = -1, PNG = 0, JPEG, GrayscaleJPEG, BMP, ICO, EXR, ICNS, TGA, HDR, TIFF, DDS, UEJPEG, GrayscaleUEJPEG };
enum class ERGBFormat : int8 { Invalid = -1, RGBA = 0, BGRA = 1, Gray = 2, RGBAF = 3, BGRE = 4, GrayF = 5 };
struct FDecompressedImageOutput;
class IImageWrapper
{
public:
	static void ConvertRawImageFormat(ERawImageFormat::Type RawFormat, ERGBFormat& OutFormat, int& OutBitDepth); static ERawImageFormat::Type ConvertRGBFormat(ERGBFormat RGBFormat, int BitDepth, bool* bIsExactMatch);
	static int64 GetRGBFormatBytesPerPel(ERGBFormat RGBFormat, int BitDepth);
	void AddMetadata(const FString& InKey, const FString& InValue); bool CanSetRawFormat(const ERGBFormat InFormat, const int32 InBitDepth) const; int32 GetBitDepth() const;
	ERawImageFormat::Type GetClosestRawImageFormat(bool* bIsExactMatch) const; TArray64<uint8> GetCompressed(int32 Quality); virtual TArray64<uint8> GetExportData(int32 Quality); ERGBFormat GetFormat() const; int64 GetHeight() const;
	bool GetRaw(const ERGBFormat InFormat, int32 InBitDepth, TArrayView64<uint8> OutRawData); bool GetRaw(const ERGBFormat InFormat, int32 InBitDepth, TArray<uint8>& OutRawData);
	bool GetRaw(const ERGBFormat InFormat, int32 InBitDepth, FDecompressedImageOutput& OutDecompressedImage); bool GetRaw(const ERGBFormat InFormat, int32 InBitDepth, TArray64<uint8>& OutRawData);
	bool GetRaw(FDecompressedImageOutput& OutDecompressedImage); bool GetRaw(TArray64<uint8>& OutRawData); bool GetRawImage(FDecompressedImageOutput& OutDecompressedImage); bool GetRawImage(FImage& OutImage); bool GetSRGB() const;
	ERawImageFormat::Type GetSupportedRawFormat(const ERawImageFormat::Type InFormat) const; int64 GetWidth() const; bool SetCompressed(const void* InCompressedData, int64 InCompressedSize);
	void SetDebugImageName(const TCHAR* InDebugImageName); bool SetRaw(const void* InRawData, int64 InRawSize, const int32 InWidth, const int32 InHeight, const ERGBFormat InFormat, const int32 InBitDepth, const int32 InBytesPerRow);
	bool SupportsMetadata() const;
	virtual ~IImageWrapper();
};
