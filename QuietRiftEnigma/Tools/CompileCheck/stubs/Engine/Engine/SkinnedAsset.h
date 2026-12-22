#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "Animation/AnimationAsset.h"
#include "Animation/AnimSequenceBase.h"
#include "Engine/StreamableRenderAsset.h"
#include "Engine/EngineTypes.h"
#include "Interfaces/Interface_AsyncCompilation.h"
#include "PerQualityLevelProperties.h"
#include "ReferenceSkeleton.h"
#include "StubAssetTypes.h"
#include "PerPlatformProperties.h"
struct FMeshUVChannelInfo; class FSkeletalMeshModel;
class FSkeletalMeshRenderData; class UMeshDeformerCollection_Stub; class UMaterialInterface; class UMeshDeformer; class UMorphTarget; class UPhysicsAsset; class USkeletalMeshSocket; class USkeleton; class UAnimInstance; class USkeletalMeshLODSettings; class USkinnedAsset; struct FSkeletalMaterial; struct FSkeletalMeshLODInfo; struct FSkinWeightProfileInfo; class FSkinnedAssetCompilationContext; class ITargetPlatform;
class USkinnedAsset : public UStreamableRenderAsset, public IInterface_AsyncCompilation
{
	UE_STUB_CLASS(USkinnedAsset, UStreamableRenderAsset)
	USkinnedAsset(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get()); virtual ~USkinnedAsset();
	static FString GetLODPathName(const USkinnedAsset* Mesh, int32 LODIndex); static TArray<FSkeletalMeshLODInfo>& GetMeshLodInfoDummyArray(); static TArray<FSkeletalMaterial>& GetSkeletalMaterialDummyArray();
	static bool GetUseLegacyMeshDerivedDataKey();
	virtual FString BuildDerivedDataKey(const ITargetPlatform* TargetPlatform); virtual void BuildLODModel(FSkeletalMeshRenderData& RenderData, const ITargetPlatform* TargetPlatform, int32 LODIndex);
	virtual void BuildLODModel(const ITargetPlatform* TargetPlatform, int32 LODIndex);
	void FillComponentSpaceTransforms(const TArray<FTransform>& InBoneSpaceTransforms, const TArray<FBoneIndexType>& InFillComponentSpaceTransformsRequiredBones, TArray<FTransform>& OutComponentSpaceTransforms) const;
	virtual UMorphTarget* FindMorphTarget(FName MorphTargetName) const; UFUNCTION() virtual USkeletalMeshSocket* FindSocket(FName InSocketName) const;
	UFUNCTION() virtual USkeletalMeshSocket* FindSocketInfo(FName InSocketName, FTransform& OutTransform, int32& OutBoneIndex, int32& OutIndex) const; virtual TArray<class USkeletalMeshSocket*> GetActiveSocketList() const;
	virtual FBoxSphereBounds GetBounds() const; virtual FMatrix GetComposedRefPoseMatrix(FName InBoneName) const; virtual FMatrix GetComposedRefPoseMatrix(int32 InBoneIndex) const; virtual UMeshDeformer* GetDefaultMeshDeformer() const;
	virtual int32 GetDefaultMinLod() const; virtual const FPerPlatformBool& GetDisableBelowMinLodStripping() const; virtual bool GetEnableLODStreaming(const ITargetPlatform* TargetPlatform) const;
	virtual bool GetHasVertexColors() const; virtual FSkeletalMeshModel* GetImportedModel() const; virtual FSkeletalMeshLODInfo* GetLODInfo(int32 Index); virtual const FSkeletalMeshLODInfo* GetLODInfo(int32 Index) const;
	virtual TArray<FSkeletalMeshLODInfo>& GetLODInfoArray(); virtual const TArray<FSkeletalMeshLODInfo>& GetLODInfoArray() const; virtual int32 GetLODNum() const; virtual TArray<FSkeletalMaterial>& GetMaterials();
	virtual const TArray<FSkeletalMaterial>& GetMaterials() const; virtual int32 GetMaxNumOptionalLODs(const ITargetPlatform* TargetPlatform) const; virtual int32 GetMaxNumStreamedLODs(const ITargetPlatform* TargetPlatform) const;
	virtual const FPerPlatformInt& GetMinLod() const; virtual int32 GetMinLodIdx(bool bForceLowestLODIdx = false) const; virtual const TArray<TObjectPtr<UMorphTarget>>& GetMorphTargets() const;
	virtual TArray<TObjectPtr<UMorphTarget>>& GetMorphTargets(); virtual int32 GetNumMaterials() const; virtual UMaterialInterface* GetOverlayMaterial() const; virtual float GetOverlayMaterialMaxDrawDistance() const;
	virtual UPhysicsAsset* GetPhysicsAsset() const; virtual int32 GetPlatformMinLODIdx(const ITargetPlatform* TargetPlatform) const; virtual int32 GetRayTracingMinLOD() const; virtual TArray<FMatrix44f>& GetRefBasesInvMatrix();
	virtual const TArray<FMatrix44f>& GetRefBasesInvMatrix() const; virtual FReferenceSkeleton& GetRefSkeleton(); virtual const FReferenceSkeleton& GetRefSkeleton() const;
	virtual FSkeletalMeshRenderData* GetResourceForRendering() const; virtual UPhysicsAsset* GetShadowPhysicsAsset() const; virtual const USkeleton* GetSkeleton() const; virtual USkeleton* GetSkeleton();
	virtual TArray<USkinnedAsset*> GetSkinnedAssetDependencies() const; virtual bool GetSupportRayTracing() const; virtual const FMeshUVChannelInfo* GetUVChannelData(int32 MaterialIndex) const;
	virtual bool HasAnyDependenciesCompiling() const; virtual bool HasCompileDependencies() const; virtual bool HasHalfEdgeBuffer(int32 LODIndex) const; virtual bool IsInitialBuildDone() const;
	virtual bool IsMaterialUsed(int32 MaterialIndex) const; virtual bool IsMinLodQualityLevelEnable() const; virtual bool IsValidLODIndex(int32 Index) const; virtual bool IsValidMaterialIndex(int32 Index) const;
	virtual bool NeedCPUData(int32 LODIndex) const; virtual void SetSkeleton(USkeleton* InSkeleton); void UpdateUVChannelData(bool bResetOverrides); virtual bool IsCompiling() const;
protected:
	virtual bool TryCancelAsyncTasks(); virtual void UpdateMaterialUVChannelData(FMeshUVChannelInfo& UVChannelData, int32 MaterialIndex);
};
