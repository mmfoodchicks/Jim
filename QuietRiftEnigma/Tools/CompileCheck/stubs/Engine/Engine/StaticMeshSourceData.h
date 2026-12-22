#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "PerPlatformProperties.h"
#include "MeshReductionSettings.h"
#include "UObject/ObjectPtr.h"
class UStaticMesh; class UStaticMeshDescription; class UStaticMeshDescriptionBulkData; struct FMeshDescription;
struct FMeshBuildSettings
{
	UE_STUB_STRUCT(FMeshBuildSettings)
	FMeshBuildSettings(); bool operator==(const FMeshBuildSettings& Other) const; bool operator!=(const FMeshBuildSettings& Other) const;
	UPROPERTY() uint8 bBuildReversedIndexBuffer:1; UPROPERTY() uint8 bComputeWeightedNormals:1; UPROPERTY() uint8 bGenerateDistanceFieldAsIfTwoSided:1; UPROPERTY() uint8 bGenerateLightmapUVs:1; UPROPERTY() uint8 bRecomputeNormals:1;
	UPROPERTY() uint8 bRecomputeTangents:1; UPROPERTY() uint8 bRemoveDegenerates:1; UPROPERTY() uint8 bSupportFaceRemap:1; UPROPERTY() FVector BuildScale3D; UPROPERTY() uint8 bUseBackwardsCompatibleF16TruncUVs:1;
	UPROPERTY() uint8 bUseFullPrecisionUVs:1; UPROPERTY() uint8 bUseHighPrecisionTangentBasis:1; UPROPERTY() uint8 bUseMikkTSpace:1; UPROPERTY() TObjectPtr<class UStaticMesh> DistanceFieldReplacementMesh;
	UPROPERTY() float DistanceFieldResolutionScale; UPROPERTY() int32 DstLightmapIndex; UPROPERTY() int32 MaxLumenMeshCards; UPROPERTY() int32 MinLightmapResolution; UPROPERTY() int32 SrcLightmapIndex;
};
#if WITH_EDITORONLY_DATA
struct FStaticMeshSourceModel
{
	UE_STUB_STRUCT(FStaticMeshSourceModel)
	FStaticMeshSourceModel(); ~FStaticMeshSourceModel(); FStaticMeshSourceModel(const FStaticMeshSourceModel&) = delete; FStaticMeshSourceModel& operator=(const FStaticMeshSourceModel&) = delete; FStaticMeshSourceModel(FStaticMeshSourceModel&& Other); FStaticMeshSourceModel& operator=(FStaticMeshSourceModel&& Other);
	UPROPERTY() bool bImportWithBaseMesh; UPROPERTY() FMeshBuildSettings BuildSettings; UPROPERTY() uint32 CacheMeshDescriptionTrianglesCount; UPROPERTY() uint32 CacheMeshDescriptionVerticesCount;
	UPROPERTY() FMeshReductionSettings ReductionSettings; UPROPERTY() FPerPlatformFloat ScreenSize; UPROPERTY() FString SourceImportFilename; UPROPERTY() TObjectPtr<UStaticMeshDescriptionBulkData> StaticMeshDescriptionBulkData;
	UStaticMesh* StaticMeshOwner;
	void ClearMeshDescription(); bool CloneMeshDescription(FMeshDescription& OutMeshDescription) const; void CommitMeshDescription(bool bUseHashAsGuid); void ConvertRawMesh(int32 LodIndex); FMeshDescription* CreateMeshDescription();
	void CreateSubObjects(UStaticMesh* Owner); void FillMaterialName(TMap<int32, FName>& OutMaterialMap) const; FMeshDescription* GetCachedMeshDescription() const; UStaticMeshDescription* GetCachedStaticMeshDescription() const;
	FMeshDescription* GetOrCacheMeshDescription(); UStaticMesh* GetStaticMeshOwner() const; bool IsMeshDescriptionValid() const; bool IsRawMeshEmpty() const; bool IsSourceModelInitialized() const;
	bool LoadMeshDescription(FMeshDescription& OutMeshDescription) const; void ResetReductionSetting(); void SerializeBulkData(FArchive& Ar, UObject* Owner);
};
#endif
