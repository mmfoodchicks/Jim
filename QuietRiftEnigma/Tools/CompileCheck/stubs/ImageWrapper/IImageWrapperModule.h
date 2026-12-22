#pragma once
#include "CoreMinimal.h"
#include "IImageWrapper.h"
#include "Modules/ModuleInterface.h"
class IImageWrapperModule : public IModuleInterface
{
public:
	bool CompressImage(TArray64<uint8>& OutData, EImageFormat ToFormat, const FImageView& InImage, int32 Quality = 0); void ConvertRawImageFormat(ERawImageFormat::Type RawFormat, ERGBFormat& OutFormat, int& OutBitDepth);
	ERawImageFormat::Type ConvertRGBFormat(ERGBFormat Format, int BitDepth, bool* bIsExactMatch); TSharedPtr<IImageWrapper> CreateImageWrapper(const EImageFormat InFormat, const TCHAR* InOptionalDebugImageName);
	bool DecompressImage(const void* InCompressedData, int64 InCompressedSize, FImage& OutImage); bool DecompressImage(const void* InCompressedData, int64 InCompressedSize, FDecompressedImageOutput& OutDecompressedImage);
	EImageFormat DetectImageFormat(const void* InCompressedData, int64 InCompressedSize); EImageFormat GetDefaultOutputFormat(ERawImageFormat::Type RawFormat); const TCHAR* GetExtension(EImageFormat Format);
	EImageFormat GetImageFormatFromExtension(const TCHAR* Name);
};
