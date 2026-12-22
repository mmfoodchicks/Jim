#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "Animation/BoneReference.h"
#include "MeshUVChannelInfo.h"
#include "PerPlatformProperties.h"
#include "PerQualityLevelProperties.h"
#include "StubAssetTypes.h"
#include "UObject/ObjectPtr.h"
enum class ESkinCacheUsage : uint8 { Auto = 0, Disabled = uint8(-1), Enabled = 1 };
// forward declarations: found by compiling alone
struct FSkeletalMeshVertexAttributeInfo;
class UAnimSequence; class UMaterialInterface; class UMeshDeformer; struct FSkeletalMeshLODGroupSettings;
struct FSectionReference { UE_STUB_STRUCT(FSectionReference) FSectionReference(); FSectionReference(const int32& InSectionIndex); UPROPERTY() int32 SectionIndex; };
struct FSkeletalMeshLODInfo
{
	UE_STUB_STRUCT(FSkeletalMeshLODInfo)
	FSkeletalMeshLODInfo();
	UPROPERTY() TObjectPtr<UAnimSequence> BakePose; UPROPERTY() TObjectPtr<UAnimSequence> BakePoseOverride; UPROPERTY() uint8 bAllowCPUAccess:1; UPROPERTY() uint8 bAllowMeshDeformer:1; UPROPERTY() uint8 bBuildHalfEdgeBuffers:1;
	UPROPERTY() uint8 bHasBeenSimplified:1; UPROPERTY() uint8 bHasPerLODVertexColors:1; UPROPERTY() uint8 bImportWithBaseMesh:1; UPROPERTY() TArray<FBoneReference> BonesToPrioritize; UPROPERTY() TArray<FBoneReference> BonesToRemove;
	UPROPERTY() uint8 bSupportUniformlyDistributedSampling:1; UPROPERTY() float LODHysteresis; UPROPERTY() TArray<int32> LODMaterialMap; UPROPERTY() float MorphTargetPositionErrorTolerance; UPROPERTY() FPerPlatformFloat ScreenSize;
	UPROPERTY() TArray<FSectionReference> SectionsToPrioritize; UPROPERTY() ESkinCacheUsage SkinCacheUsage; UPROPERTY() FString SourceImportFilename; UPROPERTY() TArray<FSkeletalMeshVertexAttributeInfo> VertexAttributes;
	UPROPERTY() float WeightOfPrioritization; UPROPERTY() UE_DEPRECATED(5.0, "bEnableShadowCasting_DEPRECATED") TArray<bool> bEnableShadowCasting_DEPRECATED;
	UPROPERTY() UE_DEPRECATED(5.0, "RemovedBones_DEPRECATED") TArray<FName> RemovedBones_DEPRECATED;
	FGuid ComputeDeriveDataCacheKey(const FSkeletalMeshLODGroupSettings* SkeletalMeshLODGroupSettings);
};
struct FSkeletalMaterial
{
	UE_STUB_STRUCT(FSkeletalMaterial)
	FSkeletalMaterial(); FSkeletalMaterial(class UMaterialInterface* InMaterialInterface, bool bInEnableShadowCasting = true, bool bInRecomputeTangent = false, FName InMaterialSlotName = NAME_None, FName InImportedMaterialSlotName = NAME_None, UMaterialInterface* InOverlayMaterialInterface = nullptr); FSkeletalMaterial(class UMaterialInterface* InMaterialInterface, FName InMaterialSlotName, FName InImportedMaterialSlotName = NAME_None, UMaterialInterface* InOverlayMaterialInterface = nullptr);
	friend FArchive& operator<<(FArchive& Ar, FSkeletalMaterial& Elem); friend bool operator==(const FSkeletalMaterial& LHS, const FSkeletalMaterial& RHS); friend bool operator==(const FSkeletalMaterial& LHS, const UMaterialInterface& RHS); friend bool operator==(const UMaterialInterface& LHS, const FSkeletalMaterial& RHS);
	UPROPERTY() FName ImportedMaterialSlotName; UPROPERTY() TObjectPtr<UMaterialInterface> MaterialInterface; UPROPERTY() FName MaterialSlotName; TObjectPtr<UMaterialInterface> OverlayMaterialInterface;
	UPROPERTY() FMeshUVChannelInfo UVChannelData; UPROPERTY() UE_DEPRECATED(5.0, "bEnableShadowCasting_DEPRECATED") bool bEnableShadowCasting_DEPRECATED;
	UPROPERTY() UE_DEPRECATED(5.0, "bRecomputeTangent_DEPRECATED") bool bRecomputeTangent_DEPRECATED;
	static void DeclareCustomVersions(FArchive& Ar);
};
