// Core, CoreUObject, RenderCore and RHI types that the asset headers need.
// The engine has them elsewhere; each block steps aside once a stub with the
// real header path exists.
#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"

#if __has_include("PixelFormat.h")
#include "PixelFormat.h"
#else
enum EPixelFormat : uint8 { PF_Unknown = 0, PF_A32B32G32R32F = 1, PF_B8G8R8A8 = 2, PF_G8 = 3, PF_G16 = 4, PF_DXT1 = 5, PF_DXT3 = 6, PF_DXT5 = 7, PF_UYVY = 8, PF_FloatRGB = 9, PF_FloatRGBA = 10, PF_DepthStencil = 11, PF_ShadowDepth = 12, PF_R32_FLOAT = 13, PF_G16R16 = 14, PF_G16R16F = 15, PF_G16R16F_FILTER = 16, PF_G32R32F = 17, PF_A2B10G10R10 = 18, PF_A16B16G16R16 = 19, PF_D24 = 20, PF_R16F = 21, PF_R16F_FILTER = 22, PF_BC5 = 23, PF_V8U8 = 24, PF_A1 = 25, PF_FloatR11G11B10 = 26, PF_A8 = 27, PF_R32_UINT = 28, PF_R32_SINT = 29, PF_PVRTC2 = 30, PF_PVRTC4 = 31, PF_R16_UINT = 32, PF_R16_SINT = 33, PF_R16G16B16A16_UINT = 34, PF_R16G16B16A16_SINT = 35, PF_R5G6B5_UNORM = 36, PF_R8G8B8A8 = 37, PF_A8R8G8B8 = 38, PF_BC4 = 39, PF_R8G8 = 40, PF_ATC_RGB = 41, PF_ATC_RGBA_E = 42, PF_ATC_RGBA_I = 43, PF_X24_G8 = 44, PF_ETC1 = 45, PF_ETC2_RGB = 46, PF_ETC2_RGBA = 47, PF_R32G32B32A32_UINT = 48, PF_R16G16_UINT = 49, PF_ASTC_4x4 = 50, PF_ASTC_6x6 = 51, PF_ASTC_8x8 = 52, PF_ASTC_10x10 = 53, PF_ASTC_12x12 = 54, PF_BC6H = 55, PF_BC7 = 56, PF_R8_UINT = 57, PF_L8 = 58, PF_XGXR8 = 59, PF_R8G8B8A8_UINT = 60, PF_R8G8B8A8_SNORM = 61, PF_R16G16B16A16_UNORM = 62, PF_R16G16B16A16_SNORM = 63, PF_PLATFORM_HDR_0 = 64, PF_PLATFORM_HDR_1 = 65, PF_PLATFORM_HDR_2 = 66, PF_NV12 = 67, PF_R32G32_UINT = 68, PF_ETC2_R11_EAC = 69, PF_ETC2_RG11_EAC = 70, PF_R8 = 71, PF_B5G5R5A1_UNORM = 72, PF_ASTC_4x4_HDR = 73, PF_ASTC_6x6_HDR = 74, PF_ASTC_8x8_HDR = 75, PF_ASTC_10x10_HDR = 76, PF_ASTC_12x12_HDR = 77, PF_G16R16_SNORM = 78, PF_R8G8_UINT = 79, PF_R32G32B32_UINT = 80, PF_R32G32B32_SINT = 81, PF_R32G32B32F = 82, PF_R8_SINT = 83, PF_R64_UINT = 84, PF_R9G9B9EXP5 = 85, PF_P010 = 86, PF_ASTC_4x4_NORM_RG = 87, PF_ASTC_6x6_NORM_RG = 88, PF_ASTC_8x8_NORM_RG = 89, PF_ASTC_10x10_NORM_RG = 90, PF_ASTC_12x12_NORM_RG = 91, PF_R16G16_SINT = 92, PF_R8G8B8 = 93, PF_MAX = 94 };
#endif

#if __has_include("Containers/IndirectArray.h")
#include "Containers/IndirectArray.h"
#else
template<typename T, typename Allocator = FDefaultAllocator>
class TIndirectArray
{
public:
	typedef T ElementType; typedef TArray<void*, Allocator> InternalArrayType;
	TIndirectArray() = default; TIndirectArray(TIndirectArray&&) = default; TIndirectArray(const TIndirectArray& Other); TIndirectArray& operator=(const TIndirectArray& Other); TIndirectArray& operator=(TIndirectArray&& Other) = default; ~TIndirectArray();
	int32 Num() const; T** GetData(); const T** GetData() const; bool IsValidIndex(int32 Index) const; bool IsEmpty() const; T& operator[](int32 Index); const T& operator[](int32 Index) const; T& Last(int32 IndexFromTheEnd = 0); const T& Last(int32 IndexFromTheEnd = 0) const;
	void Shrink(); void Reset(int32 NewSize = 0); void RemoveAt(int32 Index); void RemoveAt(int32 Index, int32 Count); void RemoveAtSwap(int32 Index); void Swap(int32 FirstIndexToSwap, int32 SecondIndexToSwap); void Empty(int32 Slack = 0); int32 Add(T* Item); void Insert(T* Item, int32 Index); void Reserve(int32 Number);
	struct FIterator_Stub { T& operator*() const; FIterator_Stub& operator++(); bool operator!=(const FIterator_Stub&) const; }; struct FConstIterator_Stub { const T& operator*() const; FConstIterator_Stub& operator++(); bool operator!=(const FConstIterator_Stub&) const; };
	FIterator_Stub begin(); FIterator_Stub end(); FConstIterator_Stub begin() const; FConstIterator_Stub end() const;
};
#endif

template<typename T> using TArrayView64 = TArrayView<T, int64>;
template<typename T> using TConstArrayView64 = TArrayView<const T, int64>;

#if __has_include("Serialization/BulkData.h")
#include "Serialization/BulkData.h"
#else
enum EBulkDataLockFlags { LOCK_READ_ONLY = 1, LOCK_READ_WRITE = 2 };
enum EBulkDataFlags : uint32 { BULKDATA_None = 0, BULKDATA_PayloadAtEndOfFile = 1 << 0, BULKDATA_SerializeCompressedZLIB = 1 << 1, BULKDATA_ForceSingleElementSerialization = 1 << 2, BULKDATA_SingleUse = 1 << 3, BULKDATA_ForceInlinePayload = 1 << 6, BULKDATA_SerializeCompressed = BULKDATA_SerializeCompressedZLIB, BULKDATA_Force_NOT_InlinePayload = 1 << 10 };
template<typename ElementType> class FBulkDataBuffer { public: typedef TArrayView<ElementType, int64> ViewType; const ViewType& GetView() const; };
class FBulkData
{
public:
	FBulkData(); FBulkData(const FBulkData& Other); FBulkData& operator=(const FBulkData& Other); ~FBulkData();
	void ClearBulkDataFlags(uint32 BulkDataFlagsToClear); void ForceBulkDataResident(); uint32 GetBulkDataFlags() const; int64 GetBulkDataSize() const; int64 GetBulkDataSizeOnDisk() const;
	void GetCopy(void** Dest, bool bDiscardInternalCopy); FString GetDebugName() const; bool IsAvailableForUse() const; bool IsBulkDataLoaded() const; bool IsInlined() const; bool IsLocked() const; bool IsUnlocked() const;
	bool LoadBulkDataWithFileReader(); void* Lock(uint32 LockFlags); const void* LockReadOnly() const; void* Realloc(int64 ElementCount, int64 ElementSize); void RemoveBulkData(); void ResetBulkDataFlags(uint32 BulkDataFlagsToSet);
	void SetBulkDataFlags(uint32 BulkDataFlagsToSet); bool UnloadBulkData(); void Unlock() const;
};
template<typename ElementType> class TBulkData : public FBulkData
{
public:
	int32 GetElementSize() const; int64 GetElementCount() const; ElementType* Realloc(int64 ElementCount); FBulkDataBuffer<ElementType> GetCopyAsBuffer(int64 RequestedElementCount, bool bDiscardInternalCopy);
};
using FByteBulkData = TBulkData<uint8>; using FWordBulkData = TBulkData<uint16>; using FIntBulkData = TBulkData<int32>; using FFloatBulkData = TBulkData<float>;
#endif

struct FFrameRate; namespace ERHIFeatureLevel { enum Type : int; }
class FRHITexture; class FRHITextureReference; class FRHICommandListBase;
