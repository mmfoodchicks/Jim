#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "UObject/Object.h"
#include "Misc/Guid.h"
#include "Async/Async.h"
#include "Engine/EngineTypes.h"
#include "Engine/TextureDefines.h"
#include "Engine/StreamableRenderAsset.h"
#include "Interfaces/Interface_AssetUserData.h"
#include "PerPlatformProperties.h"
#include "StubAssetTypes.h"
#include "RenderCommandFence.h"
class FTextureResource; class FTextureReference; class ITargetPlatform; class IImageWrapperModule; class UTexture; class UAssetImportData; struct FImage; struct FImageView; struct FImageInfo; struct FTexture2DMipMap; struct FSharedImage; struct FPropertyChangedEvent;
enum EMaterialValueType : uint64; enum class EGammaSpace : uint8;
struct FOptTexturePlatformData { uint32 ExtData; uint32 NumMipsInTail; bool operator==(FOptTexturePlatformData const& RHS) const; bool operator!=(FOptTexturePlatformData const& RHS) const; };
struct FTexturePlatformData
{
	UE_STUB_STRUCT(FTexturePlatformData)
	FTexturePlatformData(); ~FTexturePlatformData(); FTexturePlatformData(FTexturePlatformData const&) = delete; FTexturePlatformData& operator=(FTexturePlatformData const&) = delete;
	TRefCountPtr<const struct FSharedImage> CPUCopy; TIndirectArray<struct FTexture2DMipMap> Mips; FOptTexturePlatformData OptData; uint32 PackedData; EPixelFormat PixelFormat; uint64 PreEncodeMipsHash; int32 SizeX; int32 SizeY;
	bool AreDerivedMipsAvailable(FStringView Context) const; bool AreDerivedMipsAvailable() const; bool AreDerivedVTChunksAvailable() const; bool AreDerivedVTChunksAvailable(FStringView Context) const; bool CanBeLoaded() const;
	void CancelCache(); void FinishCache(); FString GetDerivedDataMipKeyString(int32 MipIndex, const FTexture2DMipMap& Mip) const; int32 GetExtData() const; bool GetHasCpuCopy() const; bool GetHasOptData() const;
	EPixelFormat GetLayerPixelFormat(uint32 LayerIndex) const; int32 GetNumMipsInTail() const; int32 GetNumNonOptionalMips() const; int32 GetNumNonStreamingMips(bool bIsStreamingPossible) const; int32 GetNumSlices() const;
	int32 GetNumVTMips() const; int64 GetPayloadSize(int32 MipBias) const; bool IsAsyncWorkComplete() const; bool IsCubemap() const; bool IsReadyForAsyncPostLoad() const; void Reset(); void Serialize(FArchive& Ar, UTexture* Owner);
	void SerializeCooked(FArchive& Ar, UTexture* Owner, bool bStreamable, const bool bSerializeMipData); void SetHasCpuCopy(bool bInHasCpuCopy); void SetIsCubemap(bool bCubemap); void SetNumSlices(int32 NumSlices);
	void SetOptData(FOptTexturePlatformData Data); void SetPackedData(int32 InNumSlices, bool bInHasOptData, bool bInCubeMap, bool bInHasCpuCopy); void TouchStreamingMipDDCData(int32 InMipCount, FStringView DebugContext);
	bool TryCancelCache(); bool TryInlineMipData(int32 FirstMipToLoad, FStringView DebugContext); bool TryLoadMips(int32 FirstMipToLoad, void** OutMipData, FStringView DebugContext);
	bool TryLoadMipsWithSizes(int32 FirstMipToLoad, void** OutMipData, int64* OutMipSize, FStringView DebugContext);
};
struct FTextureSourceBlock { UE_STUB_STRUCT(FTextureSourceBlock) FTextureSourceBlock(); UPROPERTY() int32 BlockX; UPROPERTY() int32 BlockY; UPROPERTY() int32 SizeX; UPROPERTY() int32 SizeY; UPROPERTY() int32 NumSlices; UPROPERTY() int32 NumMips; };
struct FTextureSource
{
	UE_STUB_STRUCT(FTextureSource)
	FTextureSource();
	enum class ELockState : uint8 { None, ReadOnly, ReadWrite };
	static int64 GetBytesPerPixel(ETextureSourceFormat Format); static bool IsHDR(ETextureSourceFormat Format);
	bool AreAllBlocksPowerOfTwo() const; int64 CalcMipOffset(int32 BlockIndex, int32 LayerIndex, int32 MipIndex) const; int64 CalcMipSize(int32 MipIndex) const;
	int64 CalcMipSize(int32 BlockIndex, int32 LayerIndex, int32 MipIndex) const; void Compress(); bool ComputeChannelLinearMinMax(int32 InLayerIndex, FLinearColor& OutMinColor, FLinearColor& OutMaxColor) const;
	FTextureSource CopyTornOff() const; void ExportCustomProperties(FOutputDevice& Out, uint32 Indent); void ForceGenerateGuid(); void GetBlock(int32 Index, FTextureSourceBlock& OutBlock) const;
	int64 GetBytesPerPixel(int32 LayerIndex) const; ETextureSourceFormat GetFormat(int32 LayerIndex) const; EGammaSpace GetGammaSpace(int LayerIndex) const; FGuid GetId() const; FString GetIdString() const;
	FIntPoint GetLogicalSize() const; bool GetMipData(TArray64<uint8>& OutMipData, int32 MipIndex, IImageWrapperModule* ImageWrapperModule);
	bool GetMipData(TArray64<uint8>& OutMipData, int32 BlockIndex, int32 LayerIndex, int32 MipIndex, IImageWrapperModule* ImageWrapperModule); bool GetMipImage(FImage& OutImage, int32 BlockIndex, int32 LayerIndex, int32 MipIndex);
	bool GetMipImage(FImage& OutImage, int32 MipIndex); bool GetMipImageInfo(FImageInfo& OutImageInfo, int32 BlockIndex, int32 LayerIndex, int32 MipIndex) const; int GetMippedNumSlices(int NumSlices, int MipIndex) const;
	int32 GetNumBlocks() const; int32 GetNumLayers() const; int32 GetNumMips() const; int32 GetNumSlices() const; FGuid GetPersistentId() const; FIntPoint GetSizeInBlocks() const; int64 GetSizeOnDisk() const; int64 GetSizeX() const;
	int64 GetSizeY() const; ETextureSourceCompressionFormat GetSourceCompression() const; FString GetSourceCompressionAsString() const; ETextureClass GetTextureClass() const; int64 GetTotalTopMipPixelCount() const;
	int GetVolumeSizeZ() const; bool HasHadBulkDataCleared() const; bool HasLayerColorInfo() const; bool HasPayloadData() const;
	void Init(int32 NewSizeX, int32 NewSizeY, int32 NewNumSlices, int32 NewNumMips, ETextureSourceFormat NewFormat, const uint8* NewData); void Init(const FImageView& Image);
	void Init2DWithMipChain(int32 NewSizeX, int32 NewSizeY, ETextureSourceFormat NewFormat);
	void InitBlocked(const ETextureSourceFormat* InLayerFormats, const FTextureSourceBlock* InBlocks, int32 InNumLayers, int32 InNumBlocks, const uint8** InDataPerBlock);
	void InitCubeWithMipChain(int32 NewSizeX, int32 NewSizeY, ETextureSourceFormat NewFormat);
	void InitLayered(int32 NewSizeX, int32 NewSizeY, int32 NewNumSlices, int32 NewNumLayers, int32 NewNumMips, const ETextureSourceFormat* NewLayerFormat, const uint8* NewData);
	void InitLayered2DWithMipChain(int32 NewSizeX, int32 NewSizeY, int32 NewNumLayers, const ETextureSourceFormat* NewFormat);
	void InitWithCompressedSourceData(int32 NewSizeX, int32 NewSizeY, int32 NewNumMips, ETextureSourceFormat NewFormat, const TArrayView64<uint8> NewSourceData, ETextureSourceCompressionFormat NewSourceFormat);
	bool IsBlockPowerOfTwo(int32 BlockIndex) const; bool IsBulkDataLoaded() const; bool IsCubeOrCubeArray() const; bool IsLongLatCubemap() const; bool IsPowerOfTwo(int32 BlockIndex) const; bool IsSourceCompressed() const;
	bool IsValid() const; bool IsVolume() const; bool LoadBulkDataWithFileReader(); uint8* LockMip(int32 BlockIndex, int32 LayerIndex, int32 MipIndex); uint8* LockMip(int32 MipIndex); const uint8* LockMipReadOnly(int32 MipIndex);
	const uint8* LockMipReadOnly(int32 BlockIndex, int32 LayerIndex, int32 MipIndex); void ReleaseSourceMemory(); void RemoveBulkData(); void RemoveCompression(); void Reset(); void ResetLayerColorInfo();
	void SetId(const FGuid& InId, bool bInGuidIsHash); void SetOwner(UTexture* InOwner); void UnlockMip(int32 BlockIndex, int32 LayerIndex, int32 MipIndex); void UnlockMip(int32 MipIndex); bool UpdateChannelLinearMinMax();
	void UseHashAsGuid();
protected:
	UPROPERTY() int32 BaseBlockX; UPROPERTY() int32 BaseBlockY; UPROPERTY() bool bGuidIsHash; TArray<int64> BlockDataOffsets; UPROPERTY() TArray<FTextureSourceBlock> Blocks; UPROPERTY() bool bLongLatCubemap;
	UPROPERTY() TEnumAsByte<enum ETextureSourceCompressionFormat> CompressionFormat; UPROPERTY() TEnumAsByte<enum ETextureSourceFormat> Format; UPROPERTY() FGuid Id;
	UPROPERTY() TArray<TEnumAsByte<enum ETextureSourceFormat>> LayerFormat; ELockState LockState; UPROPERTY() int32 NumLayers; uint32 NumLockedMips; UPROPERTY() int32 NumMips; UPROPERTY() int32 NumSlices; UTexture* Owner;
	UPROPERTY() int32 SizeX; UPROPERTY() int32 SizeY; TArray<EGammaSpace, TInlineAllocator<1>> TornOffGammaSpace; FString TornOffOwnerName; ETextureClass TornOffTextureClass;
};
struct FTextureFormatSettings { UE_STUB_STRUCT(FTextureFormatSettings) FTextureFormatSettings(); UPROPERTY() TEnumAsByte<enum TextureCompressionSettings> CompressionSettings; UPROPERTY() uint8 CompressionNoAlpha:1; UPROPERTY() uint8 CompressionForceAlpha:1; UPROPERTY() uint8 CompressionNone:1; UPROPERTY() uint8 CompressionYCoCg:1; UPROPERTY() uint8 SRGB:1; };
DECLARE_MULTICAST_DELEGATE_OneParam(FOnTextureSaved, class UTexture*);
class UTexture : public UStreamableRenderAsset, public IInterface_AssetUserData
{
	UE_STUB_CLASS(UTexture, UStreamableRenderAsset)
	UTexture(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get()); virtual ~UTexture();
	static FOnTextureSaved PreSaveEvent;
	UPROPERTY() float AdjustBrightness; UPROPERTY() float AdjustBrightnessCurve; UPROPERTY() float AdjustHue; UPROPERTY() float AdjustMaxAlpha; UPROPERTY() float AdjustMinAlpha; UPROPERTY() float AdjustRGBCurve;
	UPROPERTY() float AdjustSaturation; UPROPERTY() float AdjustVibrance; UPROPERTY() FVector4 AlphaCoverageThresholds; UPROPERTY() TObjectPtr<class UAssetImportData> AssetImportData; UPROPERTY() ETextureAvailability Availability;
	UPROPERTY() bool bChromaKeyTexture; uint8 bCustomPropertiesImported:1; UPROPERTY() bool bDoScaleMipsForAlphaCoverage; UPROPERTY() uint32 bFlipGreenChannel:1; uint8 bIsImporting:1; UPROPERTY() uint8 bNormalizeNormals:1;
	UPROPERTY() uint8 bNoTiling:1; UPROPERTY() uint8 bNotOfflineProcessed:1; UPROPERTY() bool bOodlePreserveExtremes; UPROPERTY() bool bPadWithBorderColor; UPROPERTY() uint32 bPreserveBorder:1; UPROPERTY() uint8 bUseLegacyGamma:1;
	UPROPERTY() bool bUseNewMipFilter; UPROPERTY() uint32 bUseVirtualTextureStreamingPriority:1; UPROPERTY() FColor ChromaKeyColor; UPROPERTY() float ChromaKeyThreshold; UPROPERTY() float CompositePower;
	UPROPERTY() TEnumAsByte<enum ECompositeTextureMode> CompositeTextureMode; UPROPERTY() uint32 CompressFinal:1; UPROPERTY() FGuid CompressionCacheId; UPROPERTY() uint32 CompressionForceAlpha:1;
	UPROPERTY() uint32 CompressionNoAlpha:1; UPROPERTY() uint32 CompressionNone:1; UPROPERTY() TEnumAsByte<enum ETextureCompressionQuality> CompressionQuality;
	UPROPERTY() TEnumAsByte<enum TextureCompressionSettings> CompressionSettings; UPROPERTY() uint8 CompressionYCoCg:1; UPROPERTY() uint32 DeferCompression:1; TMap<FString, bool> DidSerializeStreamingMipsForPlatform;
	UPROPERTY() FPerPlatformFloat Downscale; UPROPERTY() ETextureDownscaleOptions DownscaleOptions; UPROPERTY() TEnumAsByte<enum TextureFilter> Filter; UPROPERTY() TArray<FTextureFormatSettings> LayerFormatSettings;
	UPROPERTY() int32 LevelIndex; int LoadedMainStreamObjectVersion; UPROPERTY() int32 LODBias; UPROPERTY() TEnumAsByte<enum TextureGroup> LODGroup; UPROPERTY() TEnumAsByte<ETextureLossyCompressionAmount> LossyCompressionAmount;
	UPROPERTY() int32 MaxTextureSize; UPROPERTY() TEnumAsByte<enum TextureMipGenSettings> MipGenSettings; UPROPERTY() ETextureMipLoadOptions MipLoadOptions; UPROPERTY() FName OodleTextureSdkVersion; FName OverrideRunningPlatformName;
	UPROPERTY() FColor PaddingColor; UPROPERTY() TEnumAsByte<enum ETexturePowerOfTwoSetting::Type> PowerOfTwoMode; FRenderCommandFence ReleaseFence; UPROPERTY() int32 ResizeDuringBuildX; UPROPERTY() int32 ResizeDuringBuildY;
	UPROPERTY() FTextureSource Source; UPROPERTY() uint8 SRGB:1; FTextureReference& TextureReference; UPROPERTY() uint8 VirtualTexturePrefetchMips; UPROPERTY() uint8 VirtualTextureStreaming:1;
	UPROPERTY() UE_DEPRECATED(5.0, "bDitherMipMapAlpha_DEPRECATED") uint32 bDitherMipMapAlpha_DEPRECATED:1; UPROPERTY() UE_DEPRECATED(5.0, "SourceFilePath_DEPRECATED") FString SourceFilePath_DEPRECATED;
	static void CancelPendingTextureStreaming(); static bool ForceUpdateTextureStreaming(); static int32 GetMaximumDimensionOfNonVT(); static TextureMipGenSettings GetMipGenSettingsFromString(const TCHAR* InStr, bool bTextureGroup);
	static const TCHAR* GetMipGenSettingsString(TextureMipGenSettings InEnum); static UEnum* GetPixelFormatEnum(); static int32 GetStaticMinTextureResidentMipCount(); static const TCHAR* GetTextureGroupString(TextureGroup InGroup);
	static void SetMinTextureResidentMipCount(int32 InMinTextureResidentMipCount);
	virtual bool AreDownscalePropertiesEditable() const; void BeginCachePlatformData(); virtual void BlockOnAnyAsyncBuild(); UFUNCTION() FVector3f Blueprint_GetBuiltTextureSize() const;
	UFUNCTION() int64 Blueprint_GetMemorySize() const; UFUNCTION() void Blueprint_GetTextureSourceDiskAndMemorySize(int64& OutDiskSize, int64& OutMemorySize) const;
	UFUNCTION() bool Blueprint_GetTextureSourceIdString(FString& OutTextureSourceId); virtual FGuid BuildLightingGuid(); FGuid BuildLightingGuidFromHash(); virtual uint32 CalcTextureMemorySizeEnum(ETextureMipCount Enum) const;
	int32 CalculateLODBias(bool bWithCinematicMipBias) const; void CleanupCachedRunningPlatformData(); UFUNCTION() bool ComputeTextureSourceChannelMinMax(FLinearColor& OutColorMin, FLinearColor& OutColorMax) const;
	virtual FTextureResource* CreateResource(); bool DownsizeImageUsingTextureSettings(const ITargetPlatform* TargetPlatform, FImage& InOutImage, int32 TargetSize, int32 LayerIndex, bool& OutMadeChanges) const;
	void FinishCachePlatformData(); void ForceRebuildPlatformData(); virtual float GetAverageBrightness(bool bIgnoreTrueBlack, bool bUseGrayscale); int64 GetBuildRequiredMemory() const;
	void GetBuiltTextureSize(const ITargetPlatform* TargetPlatform, int32& OutSizeX, int32& OutSizeY, int32& OutSizeZ) const; void GetBuiltTextureSize(const ITargetPlatform* TargetPlatform, int32& OutSizeX, int32& OutSizeY) const;
	UTexture* GetCompositeTexture() const; virtual TMap<FString, FTexturePlatformData*>* GetCookedPlatformData(); void GetDefaultFormatSettings(FTextureFormatSettings& OutSettings) const; virtual FGuid GetExternalTextureGuid() const;
	EGammaSpace GetGammaSpace() const; void GetLayerFormatSettings(int32 LayerIndex, FTextureFormatSettings& OutSettings) const; const FGuid& GetLightingGuid() const; virtual EMaterialValueType GetMaterialType() const;
	virtual uint32 GetMaximumDimension() const; void GetPlatformTextureFormatNamesWithPrefix(const ITargetPlatform* TargetPlatform, TArray<TArray<FName>>& OutFormats) const; const FTextureResource* GetResource() const;
	FTextureResource* GetResource(); virtual FTexturePlatformData** GetRunningPlatformData(); virtual uint32 GetSurfaceArraySize() const; virtual float GetSurfaceDepth() const; virtual float GetSurfaceHeight() const;
	virtual float GetSurfaceWidth() const; virtual TextureAddress GetTextureAddressX() const; virtual TextureAddress GetTextureAddressY() const; virtual TextureAddress GetTextureAddressZ() const;
	virtual ETextureClass GetTextureClass() const; bool HasHDRSource(int32 LayerIndex) const; bool IsAsyncCacheComplete() const; bool IsCandidateForTextureStreamingOnPlatformDuringCook(const ITargetPlatform* InTargetPlatform) const;
	bool IsCookPlatformTilingDisabled(const ITargetPlatform* TargetPlatform) const; virtual bool IsCurrentlyVirtualTextured() const; virtual bool IsDefaultTexture() const; bool IsNormalMap() const; bool IsPossibleToStream() const;
	bool IsUncompressed() const; void MarkPlatformDataTransient(); void ReleaseResource(); bool RequiresVirtualTexturing() const; void SerializeCookedPlatformData(FArchive& Ar, const bool bSerializeMipData);
	void SetCompositeTexture(UTexture* InCompositeTexture); void SetDeterministicLightingGuid(); void SetLayerFormatSettings(int32 LayerIndex, const FTextureFormatSettings& InSettings); void SetLightingGuid(const FGuid& Guid);
	void SetLightingGuid(); virtual void SetModernSettingsForNewOrChangedTexture(); void SetResource(FTextureResource* Resource); UFUNCTION() void SetVirtualTextureStreaming(bool bVirtualTextureStreaming); void UpdateCachedLODBias();
	virtual void UpdateOodleTextureSdkVersionToLatest(bool bDoPrePostEditChangeIfChanging); virtual void UpdateResource(); virtual void ValidateSettingsAfterImportOrEdit(bool* pRequiresNotifyMaterials);
	virtual bool DoesMipDataExist(const int32 MipIndex) const; virtual int32 GetCachedLODBias() const; virtual float GetLastRenderTimeForStreaming() const; virtual int32 GetLODGroupForStreaming() const;
	virtual EStreamableRenderAssetType GetRenderAssetType() const; virtual bool HasPendingLODTransition() const; virtual bool HasPendingRenderResourceInitialization() const; virtual void InvalidateLastRenderTimeForStreaming();
	virtual bool ShouldMipLevelsBeForcedResident() const; virtual void AddAssetUserData(UAssetUserData* InUserData); virtual const TArray<UAssetUserData*>* GetAssetUserDataArray() const;
	virtual UAssetUserData* GetAssetUserDataOfClass(TSubclassOf<UAssetUserData> InUserDataClass); virtual void RemoveUserDataOfClass(TSubclassOf<UAssetUserData> InUserDataClass); virtual bool IsCompiling() const;
protected:
	UPROPERTY() uint8 bAsyncResourceReleaseHasBeenStarted:1; UTexture* KnownCompositeTexture; FGuid LightingGuid; FTextureResource* PrivateResource; FTextureResource* PrivateResourceRenderThread;
	void BeginFinalReleaseResource(); FStreamableRenderResourceState GetResourcePostInitState(const FTexturePlatformData* PlatformData, bool bAllowStreaming, int32 MinRequestMipCount, int32 MaxMipCount, bool bSkipCanBeLoaded) const;
	bool TryCancelCachePlatformData();
private:
	UPROPERTY() TObjectPtr<class UTexture> CompositeTexture;
};
