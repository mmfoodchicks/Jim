#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "UObject/Object.h"
#include "BoneContainer.h"
#include "Engine/SkinnedAsset.h"
#include "Engine/SkinnedAssetCommon.h"
#include "Interfaces/Interface_CollisionDataProvider.h"
#include "Interfaces/Interface_AssetUserData.h"
#include "MeshReductionSettings.h"
#include "PerPlatformProperties.h"
#include "PerQualityLevelProperties.h"
#include "ReferenceSkeleton.h"
#include "RenderCommandFence.h"
#include "SceneTypes.h"
// forward declarations: found by compiling alone
class IConsoleVariable;
struct FVTableHelper;
class UAnimInstance; class UAnimSequence; class UAnimationAsset; class UAssetUserData; class UBlueprint; class UBodySetup; class UClothingAssetBase; class UMorphTarget; class UNodeMappingContainer; class UPhysicsAsset; class USkeletalMeshLODSettings; class USkeletalMeshSocket; class USkeleton; class USkeletalMesh; class UMeshDeformer; class USkeletalMeshEditorData; class UAssetImportData; class UThumbnailInfo; class UBlendProfile; class FSkeletalMeshModel; class FSkeletalMeshLODModel; class FSkeletalMeshRenderData; class FSkeletalMeshLODRenderData; class FReleaseSkeletalMeshSkinWeightResources_Stub;
struct FMeshDescription; struct FSkeletalMeshCompilationContext_Stub; struct FSkinWeightProfileInfo; struct FSkeletalMeshSamplingInfo; struct FSkeletalMeshVertexAttributeInfo;
class UNodeMappingProviderInterface : public UInterface { UE_STUB_CLASS(UNodeMappingProviderInterface, UInterface) UNodeMappingProviderInterface(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get()); };
class INodeMappingProviderInterface { UE_STUB_INTERFACE(NodeMappingProviderInterface) };
class USkeletalMesh : public USkinnedAsset, public IInterface_CollisionDataProvider, public IInterface_AssetUserData, public INodeMappingProviderInterface
{
	UE_STUB_CLASS(USkeletalMesh, USkinnedAsset)
	USkeletalMesh(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get()); USkeletalMesh(FVTableHelper& Helper); virtual ~USkeletalMesh();
	DECLARE_MULTICAST_DELEGATE(FOnMeshChanged); DECLARE_MULTICAST_DELEGATE_OneParam(FOnPostMeshCache, USkeletalMesh*);
	struct FCommitMeshDescriptionParams { bool bMarkPackageDirty; bool bForceUpdate; };
	static const FName MaterialParamNamesTag; static const FString MaterialParamNamesTagDelimiter; static const FName MorphNamesTag; static const FString MorphNamesTagDelimiter;
	UPROPERTY() UE_DEPRECATED(4.27, "AssetImportData") TObjectPtr<class UAssetImportData> AssetImportData; UPROPERTY() UE_DEPRECATED(4.27, "bEnablePerPolyCollision") uint8 bEnablePerPolyCollision:1; uint8 bHasActiveClothingAssets:1;
	UPROPERTY() bool bHasCustomDefaultEditorCamera; UPROPERTY() UE_DEPRECATED(4.27, "bHasVertexColors") uint8 bHasVertexColors:1; UPROPERTY() UE_DEPRECATED(4.27, "BodySetup") TObjectPtr<class UBodySetup> BodySetup;
	UPROPERTY() float BoneDrawSize; UPROPERTY() bool bOverrideLODStreamingSettings; uint32 bRequiresLODHysteresisConversion:1; uint32 bRequiresLODScreenSizeConversion:1; UPROPERTY() FPerPlatformBool bSupportLODStreaming;
	UPROPERTY() uint8 bSupportRayTracing:1; UPROPERTY() TSoftObjectPtr<UObject> DefaultAnimatingRig; UPROPERTY() FVector DefaultEditorCameraLocation; UPROPERTY() FVector DefaultEditorCameraLookAt;
	UPROPERTY() float DefaultEditorCameraOrthoZoom; UPROPERTY() FRotator DefaultEditorCameraRotation; UPROPERTY() UE_DEPRECATED(4.27, "DisableBelowMinLodStripping") FPerPlatformBool DisableBelowMinLodStripping;
	UPROPERTY() UE_DEPRECATED(4.27, "FloorOffset") float FloorOffset; UPROPERTY() UE_DEPRECATED(4.27, "LODSettings") TObjectPtr<USkeletalMeshLODSettings> LODSettings;
	UPROPERTY() UE_DEPRECATED(4.27, "Materials") TArray<FSkeletalMaterial> Materials; UPROPERTY() FPerPlatformInt MaxNumOptionalLODs; UPROPERTY() FPerPlatformInt MaxNumStreamedLODs;
	UPROPERTY() UE_DEPRECATED(4.27, "MeshClothingAssets") TArray<TObjectPtr<UClothingAssetBase>> MeshClothingAssets; UPROPERTY() UE_DEPRECATED(4.27, "MinLod") FPerPlatformInt MinLod; UPROPERTY() FPerQualityLevelInt MinQualityLevelLOD;
	UE_DEPRECATED(4.27, "MorphTargetIndexMap") TMap<FName, int32> MorphTargetIndexMap; UPROPERTY() UE_DEPRECATED(4.27, "MorphTargets") TArray<TObjectPtr<UMorphTarget>> MorphTargets;
	UPROPERTY() UE_DEPRECATED(4.27, "NodeMappingData") TArray<TObjectPtr<class UNodeMappingContainer>> NodeMappingData; UPROPERTY() UE_DEPRECATED(4.27, "PhysicsAsset") TObjectPtr<class UPhysicsAsset> PhysicsAsset;
	UPROPERTY() UE_DEPRECATED(4.27, "PostProcessAnimBlueprint") TSubclassOf<UAnimInstance> PostProcessAnimBlueprint; UPROPERTY() int32 RayTracingMinLOD; UE_DEPRECATED(4.27, "RefSkeleton") FReferenceSkeleton RefSkeleton;
	FRenderCommandFence ReleaseResourcesFence; UPROPERTY() UE_DEPRECATED(4.27, "ShadowPhysicsAsset") TObjectPtr<class UPhysicsAsset> ShadowPhysicsAsset; UPROPERTY() UE_DEPRECATED(4.27, "Skeleton") TObjectPtr<USkeleton> Skeleton;
	UPROPERTY() TEnumAsByte<EAxis::Type> SkelMirrorAxis; UPROPERTY() TEnumAsByte<EAxis::Type> SkelMirrorFlipAxis; UPROPERTY() UE_DEPRECATED(4.27, "ThumbnailInfo") TObjectPtr<UThumbnailInfo> ThumbnailInfo;
	UPROPERTY() FGuid VertexColorGuid; UPROPERTY() UE_DEPRECATED(5.0, "bUseFullPrecisionUVs_DEPRECATED") uint8 bUseFullPrecisionUVs_DEPRECATED:1;
	UPROPERTY() UE_DEPRECATED(5.0, "bUseHighPrecisionTangentBasis_DEPRECATED") uint8 bUseHighPrecisionTangentBasis_DEPRECATED:1; UPROPERTY() UE_DEPRECATED(5.0, "SourceFilePath_DEPRECATED") FString SourceFilePath_DEPRECATED;
	UPROPERTY() UE_DEPRECATED(5.0, "SourceFileTimestamp_DEPRECATED") FString SourceFileTimestamp_DEPRECATED;
	static void CalculateRequiredBones(FSkeletalMeshLODModel& LODModel, const FReferenceSkeleton& RefSkeleton, const TMap<FBoneIndexType, FBoneIndexType>* BonesToRemove); static void CancelAllPendingStreamingActions();
	static void CopyImportedData(int32 SrcLODIndex, USkeletalMesh* SrcSkeletalMesh, int32 DestLODIndex, USkeletalMesh* DestSkeletalMesh);
	static void DeclareConstructClasses(TArray<FTopLevelAssetPath>& OutConstructClasses, const UClass* SpecificSubclass); static void DeclareCustomVersions(FArchive& Ar, const UClass* SpecificSubclass);
	static FName GetAssetImportDataMemberName(); static FName GetbHasVertexColorsMemberName(); static FName GetBodySetupMemberName(); static FName GetDefaultAnimatingRigMemberName();
	static FName GetDefaultEditorCameraLocationMemberName(); static FName GetDefaultEditorCameraLookAtMemberName(); static FName GetDefaultEditorCameraOrthoZoomMemberName(); static FName GetDefaultEditorCameraRotationMemberName();
	static FName GetDisableBelowMinLodStrippingMemberName(); static FName GetEnablePerPolyCollisionMemberName(); static FName GetFloorOffsetMemberName(); static FName GetHasActiveClothingAssetsMemberName();
	static FName GetHasBeenSimplifiedMemberName(); static FName GetHasCustomDefaultEditorCameraMemberName(); static FName GetLODSettingsMemberName(); static FName GetMaterialsMemberName();
	static FName GetMaxNumOptionalLODsMemberName(); static FName GetMaxNumStreamedLODsMemberName(); static FName GetMeshClothingAssetsMemberName(); static FName GetMinLodMemberName(); static FName GetMorphTargetIndexMapMemberName();
	static FName GetMorphTargetsMemberName(); static FName GetNegativeBoundsExtensionMemberName(); static FName GetNodeMappingDataMemberName(); static FName GetOverrideLODStreamingSettingsMemberName();
	static FName GetPhysicsAssetMemberName(); static FName GetPositiveBoundsExtensionMemberName(); static FName GetPostProcessAnimBlueprintMemberName(); static FName GetQualityLevelMinLodMemberName();
	static FName GetRefBasesInvMatrixMemberName(); static FName GetRefSkeletonMemberName(); static FName GetSamplingInfoMemberName(); static FName GetShadowPhysicsAssetMemberName(); static FName GetSkeletonMemberName();
	static FText GetSourceFileLabelFromIndex(int32 SourceFileIndex); static FName GetSupportLODStreamingMemberName(); static FName GetThumbnailInfoMemberName(); static FName GetVertexColorGuidMemberName();
	static void OnLodStrippingQualityLevelChanged(IConsoleVariable* Variable); static void SetHasBeenSimplified(bool bInHasBeenSimplified);
	void AddBoneToReductionSetting(int32 LODIndex, FName BoneName); void AddBoneToReductionSetting(int32 LODIndex, const TArray<FName>& BoneNames); void AddClothingAsset(UClothingAssetBase* InNewAsset);
	int32 AddLODInfo(const FSkeletalMeshLODInfo& NewLODInfo); FSkeletalMeshLODInfo& AddLODInfo(); void AddSkinWeightProfile(const FSkinWeightProfileInfo& Profile);
	UFUNCTION() void AddSocket(USkeletalMeshSocket* InSocket, bool bAddToSkeleton = false); void AllocateResourceForRendering(); void Build(); void BuildPhysicsData(); void CalculateExtendedBounds(); void CalculateInvRefMatrices();
	void ClearAllMeshDescriptions(); void ClearCachedNaniteAssemblyReferences(); void ClearMeshDescription(const int32 InLODIndex); void ClearMeshDescriptionAndBulkData(const int32 InLODIndex);
	bool CloneMeshDescription(const int32 InLODIndex, FMeshDescription& OutMeshDescription) const; bool CommitMeshDescription(const int32 InLODIndex, const FCommitMeshDescriptionParams& InParams);
	bool ComputeActiveClothingAssets() const; void ConvertLegacyLODScreenSize(); void CreateBodySetup(); FMeshDescription* CreateMeshDescription(const int32 InLODIndex);
	FMeshDescription* CreateMeshDescription(const int32 InLODIndex, FMeshDescription&& InMeshDescription); void DebugVerifySkeletalMeshLOD(); void EmptyAllImportData(); void EmptyLODImportData(const int32 LODIndex);
	UMorphTarget* FindMorphTargetAndIndex(FName MorphTargetName, int32& OutIndex) const; UFUNCTION() USkeletalMeshSocket* FindSocketAndIndex(FName InSocketName, int32& OutIndex) const; void FlushRenderState();
	void ForceBulkDataResident(const int32 LODIndex); UAssetImportData* GetAssetImportData() const; const UAnimSequence* GetBakePose(int32 LODIndex) const; UBodySetup* GetBodySetup() const; float GetBoneDrawSize() const;
	const TArray<TObjectPtr<USkeletalMesh>>& GetCachedNaniteAssemblyReferences() const; UClothingAssetBase* GetClothingAsset(const FGuid& InAssetGuid) const; int32 GetClothingAssetIndex(const FGuid& InAssetGuid) const;
	int32 GetClothingAssetIndex(UClothingAssetBase* InAsset) const; void GetClothingAssetsInUse(TArray<UClothingAssetBase*>& OutClothingAssets) const; UFUNCTION() TSoftObjectPtr<UObject> GetDefaultAnimatingRig() const;
	const FVector& GetDefaultEditorCameraLocation() const; const FVector& GetDefaultEditorCameraLookAt() const; float GetDefaultEditorCameraOrthoZoom() const; const FRotator& GetDefaultEditorCameraRotation() const;
	const USkeletalMeshLODSettings* GetDefaultLODSetting() const; FString GetDerivedDataKey(); virtual bool GetEnableLODStreaming(const ITargetPlatform* TargetPlatform) const; bool GetEnablePerPolyCollision() const;
	float GetFloorOffset() const; UFUNCTION() TEnumAsByte<EAxis::Type> GetForwardAxis() const; bool GetHasBeenSimplified() const; bool GetHasCustomDefaultEditorCamera() const; UFUNCTION() FBoxSphereBounds GetImportedBounds() const;
	UFUNCTION() const USkeletalMeshLODSettings* GetLODSettings() const; USkeletalMeshLODSettings* GetLODSettings(); virtual int32 GetMaxNumOptionalLODs(const ITargetPlatform* TargetPlatform) const;
	const FPerPlatformInt& GetMaxNumOptionalLODs() const; const FPerPlatformInt& GetMaxNumStreamedLODs() const; virtual int32 GetMaxNumStreamedLODs(const ITargetPlatform* TargetPlatform) const;
	TArray<TObjectPtr<UClothingAssetBase>>& GetMeshClothingAssets(); UFUNCTION() const TArray<UClothingAssetBase*>& GetMeshClothingAssets() const; FMeshDescription* GetMeshDescription(const int32 InLODIndex) const;
	TArray<TObjectPtr<USkeletalMeshSocket>>& GetMeshOnlySocketList(); const TArray<USkeletalMeshSocket*>& GetMeshOnlySocketList() const;
	UFUNCTION() void GetMinLODForQualityLevels(TMap<EPerQualityLevels, int32>& QualityLevelMinimumLODs, int32& Default) const; TMap<FName, int32>& GetMorphTargetIndexMap(); const TMap<FName, int32>& GetMorphTargetIndexMap() const;
	UFUNCTION() TArray<UMorphTarget*> GetMorphTargetsPtrConv() const; const FVector& GetNegativeBoundsExtension() const; UFUNCTION() UNodeMappingContainer* GetNodeMappingContainer(UBlueprint* SourceAsset) const;
	UFUNCTION() const TArray<class UNodeMappingContainer*>& GetNodeMappingData() const; TArray<TObjectPtr<class UNodeMappingContainer>>& GetNodeMappingData(); int32 GetNumImportedVertices() const; int32 GetNumNaniteTriangles() const;
	int32 GetNumNaniteVertices() const; int32 GetNumSkinWeightProfiles() const; int32 GetNumSourceModels() const; const FOnMeshChanged& GetOnMeshChanged() const; FOnMeshChanged& GetOnMeshChanged();
	FSimpleMulticastDelegate& GetOnVertexAttributesArrayChanged(); bool GetOverrideLODStreamingSettings() const; const FVector& GetPositiveBoundsExtension() const; int32 GetPostEditChangeStackCounter();
	TSubclassOf<UAnimInstance> GetPostProcessAnimBlueprint() const; int32 GetPostProcessAnimBPLODThreshold() const; int32 GetPostProcessAnimGraphLODThreshold() const; const FPerQualityLevelInt& GetQualityLevelMinLod() const;
	FMatrix GetRefPoseMatrix(int32 BoneIndex) const; bool GetRequiresLODHysteresisConversion() const; bool GetRequiresLODScreenSizeConversion() const; const FSkeletalMeshSamplingInfo& GetSamplingInfo() const;
	UClothingAssetBase* GetSectionClothingAsset(int32 InLodIndex, int32 InSectionIndex); const UClothingAssetBase* GetSectionClothingAsset(int32 InLodIndex, int32 InSectionIndex) const;
	TArray<FSkinWeightProfileInfo>& GetSkinWeightProfiles(); const TArray<FSkinWeightProfileInfo>& GetSkinWeightProfiles() const; UFUNCTION() USkeletalMeshSocket* GetSocketByIndex(int32 Index) const;
	const FPerPlatformBool& GetSupportLODStreaming() const; UThumbnailInfo* GetThumbnailInfo() const; TMap<FVector3f, FColor> GetVertexColorData(const uint32 PaintingMeshLODIndex) const; FGuid GetVertexColorGuid() const;
	bool HasActiveClothingAssets() const; bool HasActiveClothingAssetsForLOD(int32 LODIndex) const; bool HasCachedNaniteAssemblyReferences() const; virtual bool HasCustomActorFactory() const;
	virtual bool HasCustomActorReimportFactory() const; bool HasMeshDescription(const int32 InLODIndex) const; void InitMorphTargets(bool bInKeepEmptyMorphTargets = false); void InitMorphTargetsAndRebuildRenderData();
	void InitResources(); void InvalidateDeriveDataCacheGUID(); bool IsLODImportedDataBuildAvailable(const int32 LODIndex) const; bool IsLODImportedDataEmpty(const int32 LODIndex) const; bool IsNaniteAssembly() const;
	bool IsNaniteEnabled() const; bool IsReadyToRenderInThumbnail() const; bool IsReductionActive(int32 LODIndex) const; UFUNCTION() bool IsSectionUsingCloth(int32 InSectionIndex, bool bCheckCorrespondingSections = true) const;
	bool IsSourceModelValid(const int32 InLODIndex) const; bool IsTransacting() const; UFUNCTION() TArray<FString> K2_GetAllMorphTargetNames() const; UFUNCTION() TArray<FString> K2_GetAllSkinWeightProfileNames() const;
	bool ModifyMeshDescription(const int32 InLODIndex, const bool bInAlwaysMarkPackageDirty); void NotifyNaniteSettingsChanged(); UFUNCTION() int32 NumSockets() const; FOnPostMeshCache& OnPostMeshCached(); void RebuildSocketMap();
	void RecacheNaniteAssemblyReferences(bool bWaitForAsyncCompile = true); bool RegisterMorphTarget(UMorphTarget* MorphTarget, bool bInvalidateRenderData = true);
	FDelegateHandle RegisterOnClothingChange(const FSimpleMulticastDelegate::FDelegate& InDelegate); void ReleaseCPUResources(); void ReleaseResources(); void ReleaseSkinWeightProfileResources();
	void RemoveClothingAsset(int32 InLodIndex, int32 InSectionIndex); void RemoveLegacyClothingSections(); void RemoveLODInfo(int32 Index); void RemoveMeshSection(int32 InLodIndex, int32 InSectionIndex);
	bool RemoveMorphTargets(TConstArrayView<FName> InMorphTargetNames); void RemoveSourceModel(const int32 InLODIndex); bool RenameMorphTarget(FName InOldName, FName InNewName); void ReserveLODImportData(int32 MaxLODIndex);
	void ResetLODInfo(); void SetAssetImportData(UAssetImportData* InAssetImportData); void SetBodySetup(UBodySetup* InBodySetup); void SetBoneDrawSize(float Size);
	UFUNCTION() void SetDefaultAnimatingRig(TSoftObjectPtr<UObject> InAnimatingRig); void SetDefaultEditorCameraLocation(FVector InDefaultEditorCameraLocation); void SetDefaultEditorCameraLookAt(FVector InDefaultEditorCameraLookAt);
	void SetDefaultEditorCameraOrthoZoom(float InDefaultEditorCameraOrthoZoom); void SetDefaultEditorCameraRotation(FRotator InDefaultEditorCameraRotation); void SetDefaultMeshDeformer(UMeshDeformer* InMeshDeformer);
	void SetDisableBelowMinLodStripping(FPerPlatformBool InDisableBelowMinLodStripping); void SetEnablePerPolyCollision(bool bInEnablePerPolyCollision); void SetFloorOffset(float InFloorOffset);
	void SetForwardAxis(TEnumAsByte<EAxis::Type> InForwardAxis); void SetHasActiveClothingAssets(const bool InbHasActiveClothingAssets); void SetHasCustomDefaultEditorCamera(bool bInHasCustomDefaultEditorCamera);
	void SetHasVertexColors(bool InbHasVertexColors); void SetImportedBounds(const FBoxSphereBounds& InBounds); UFUNCTION() void SetLODSettings(USkeletalMeshLODSettings* InLODSettings);
	UFUNCTION() void SetMaterials(const TArray<FSkeletalMaterial>& InMaterials); void SetMaxNumOptionalLODs(FPerPlatformInt InMaxNumOptionalLODs); void SetMaxNumStreamedLODs(FPerPlatformInt InMaxNumStreamedLODs);
	UFUNCTION() void SetMeshClothingAssets(const TArray<UClothingAssetBase*>& InMeshClothingAssets); void SetMinLod(FPerPlatformInt InMinLod);
	UFUNCTION() void SetMinLODForQualityLevels(const TMap<EPerQualityLevels, int32>& QualityLevelMinimumLODs, int32 Default); void SetMinLodIdx(int32 InMinLOD);
	void SetMorphTargetIndexMap(const TMap<FName, int32>& InMorphTargetIndexMap); UFUNCTION() void SetMorphTargets(const TArray<UMorphTarget*>& InMorphTargets); void SetNegativeBoundsExtension(const FVector& InExtension);
	void SetNodeMappingData(const TArray<class UNodeMappingContainer*>& InNodeMappingData); void SetNumSourceModels(const int32 InNumSourceModels); UFUNCTION() void SetOverlayMaterial(UMaterialInterface* NewOverlayMaterial);
	UFUNCTION() void SetOverlayMaterialMaxDrawDistance(float InMaxDrawDistance); void SetOverrideLODStreamingSettings(bool bInOverrideLODStreamingSettings); void SetPhysicsAsset(UPhysicsAsset* InPhysicsAsset);
	void SetPositiveBoundsExtension(const FVector& InExtension); void SetPostEditChangeStackCounter(int32 InPostEditChangeStackCounter); void SetPostProcessAnimBlueprint(TSubclassOf<UAnimInstance> InPostProcessAnimBlueprint);
	void SetPostProcessAnimBPLODThreshold(int32 InPostProcessAnimBPLODThreshold); void SetPostProcessAnimGraphLODThreshold(int32 LODThreshold); void SetQualityLevelMinLod(FPerQualityLevelInt InMinLod);
	void SetRayTracingMinLOD(int32 InRayTracingMinLOD); void SetRefBasesInvMatrix(const TArray<FMatrix44f>& InRefBasesInvMatrix); void SetRefSkeleton(const FReferenceSkeleton& InRefSkeleton);
	void SetRequiresLODHysteresisConversion(bool bInRequiresLODHysteresisConversion); void SetRequiresLODScreenSizeConversion(bool bInRequiresLODScreenSizeConversion);
	void SetSamplingInfo(const FSkeletalMeshSamplingInfo& InSamplingInfo); void SetShadowPhysicsAsset(UPhysicsAsset* InShadowPhysicsAsset); void SetSupportLODStreaming(FPerPlatformBool bInSupportLODStreaming);
	void SetSupportRayTracing(bool InSupportRayTracing); void SetThumbnailInfo(UThumbnailInfo* InThumbnailInfo); void SetVertexColorGuid(FGuid InVertexColorGuid); bool ShouldEvaluatePostProcessAnimBP(int32 LODLevel) const;
	bool ShouldEvaluatePostProcessAnimGraph(int32 LODLevel) const; int32 StackPostEditChange(); void UnregisterAllMorphTarget(); void UnregisterMorphTarget(UMorphTarget* MorphTarget, bool bInvalidateRenderData = true);
	void UnregisterOnClothingChange(const FDelegateHandle& InHandle); int32 UnStackPostEditChange(); void UpdateGenerateUpToData(); void ValidateAllLodMaterialIndexes(); void ValidateBoneWeights(const ITargetPlatform* TargetPlatform);
	void ValidateBoundsExtension(); int32 ValidatePreviewAttachedObjects(); virtual FString BuildDerivedDataKey(const ITargetPlatform* TargetPlatform);
	virtual void BuildLODModel(FSkeletalMeshRenderData& RenderData, const ITargetPlatform* TargetPlatform, int32 LODIndex); virtual UMorphTarget* FindMorphTarget(FName MorphTargetName) const;
	virtual USkeletalMeshSocket* FindSocket(FName InSocketName) const; virtual USkeletalMeshSocket* FindSocketInfo(FName InSocketName, FTransform& OutTransform, int32& OutBoneIndex, int32& OutIndex) const;
	virtual TArray<USkeletalMeshSocket*> GetActiveSocketList() const; UFUNCTION() virtual FBoxSphereBounds GetBounds() const; virtual FMatrix GetComposedRefPoseMatrix(FName InBoneName) const;
	virtual FMatrix GetComposedRefPoseMatrix(int32 InBoneIndex) const; UFUNCTION() virtual UMeshDeformer* GetDefaultMeshDeformer() const; virtual int32 GetDefaultMinLod() const;
	virtual const FPerPlatformBool& GetDisableBelowMinLodStripping() const; UFUNCTION() virtual bool GetHasVertexColors() const; virtual FSkeletalMeshModel* GetImportedModel() const;
	virtual const FSkeletalMeshLODInfo* GetLODInfo(int32 Index) const; virtual FSkeletalMeshLODInfo* GetLODInfo(int32 Index); virtual const TArray<FSkeletalMeshLODInfo>& GetLODInfoArray() const;
	virtual TArray<FSkeletalMeshLODInfo>& GetLODInfoArray(); virtual int32 GetLODNum() const; UFUNCTION() virtual const TArray<FSkeletalMaterial>& GetMaterials() const; virtual TArray<FSkeletalMaterial>& GetMaterials();
	virtual const FPerPlatformInt& GetMinLod() const; virtual int32 GetMinLodIdx(bool bForceLowestLODIdx = false) const; virtual TArray<TObjectPtr<UMorphTarget>>& GetMorphTargets();
	virtual const TArray<TObjectPtr<UMorphTarget>>& GetMorphTargets() const; UFUNCTION() virtual UMaterialInterface* GetOverlayMaterial() const; UFUNCTION() virtual float GetOverlayMaterialMaxDrawDistance() const;
	UFUNCTION() virtual UPhysicsAsset* GetPhysicsAsset() const; virtual int32 GetPlatformMinLODIdx(const ITargetPlatform* TargetPlatform) const; virtual int32 GetRayTracingMinLOD() const;
	virtual TArray<FMatrix44f>& GetRefBasesInvMatrix(); virtual const TArray<FMatrix44f>& GetRefBasesInvMatrix() const; virtual const FReferenceSkeleton& GetRefSkeleton() const; virtual FReferenceSkeleton& GetRefSkeleton();
	virtual FSkeletalMeshRenderData* GetResourceForRendering() const; UFUNCTION() virtual UPhysicsAsset* GetShadowPhysicsAsset() const; UFUNCTION() virtual const USkeleton* GetSkeleton() const; virtual USkeleton* GetSkeleton();
	virtual TArray<USkinnedAsset*> GetSkinnedAssetDependencies() const; virtual bool GetSupportRayTracing() const; virtual const FMeshUVChannelInfo* GetUVChannelData(int32 MaterialIndex) const;
	virtual bool HasAnyDependenciesCompiling() const; virtual bool HasCompileDependencies() const; virtual bool HasHalfEdgeBuffer(int32 LODIndex) const; virtual bool IsAsyncTaskComplete() const; virtual bool IsInitialBuildDone() const;
	virtual bool IsMaterialUsed(int32 MaterialIndex) const; virtual bool IsMinLodQualityLevelEnable() const; virtual bool IsValidLODIndex(int32 Index) const; virtual bool NeedCPUData(int32 LODIndex) const;
	virtual void PrepareForAsyncCompilation(); UFUNCTION() virtual void SetSkeleton(USkeleton* InSkeleton); virtual int32 CalcCumulativeLODSize(int32 NumLODs) const; virtual bool DoesMipDataExist(const int32 MipIndex) const;
	virtual EStreamableRenderAssetType GetRenderAssetType() const; virtual bool HasPendingRenderResourceInitialization() const; virtual bool StreamIn(int32 NewMipCount, bool bHighPrio); virtual bool StreamOut(int32 NewMipCount);
	virtual bool ContainsPhysicsTriMeshData(bool InUseAllTriData) const; virtual void GetMeshId(FString& OutMeshId); virtual bool GetPhysicsTriMeshData(FTriMeshCollisionData* CollisionData, bool InUseAllTriData);
	virtual bool GetTriMeshSizeEstimates(FTriMeshCollisionDataEstimates& OutTriMeshEstimates, bool bInUseAllTriData) const; virtual bool WantsNegXTriMesh(); virtual void AddAssetUserData(UAssetUserData* InUserData);
	virtual const TArray<UAssetUserData*>* GetAssetUserDataArray() const; virtual UAssetUserData* GetAssetUserDataOfClass(TSubclassOf<UAssetUserData> InUserDataClass);
	virtual void RemoveUserDataOfClass(TSubclassOf<UAssetUserData> InUserDataClass);
protected:
	UPROPERTY() TArray<TObjectPtr<USkeletalMesh>> AssemblyReferenceCache; bool bTransacting; TArray<FMatrix> CachedComposedRefPoseMatrices; UPROPERTY() FBoxSphereBounds ExtendedBounds; UPROPERTY() FBoxSphereBounds ImportedBounds;
	TSharedPtr<FSkeletalMeshModel> ImportedModel; FSimpleMulticastDelegate OnClothingChange; FSimpleMulticastDelegate OnVertexAttributesArrayChanged; int32 PostEditChangeStackCounter; FOnPostMeshCache PostMeshCached;
	UPROPERTY() int32 PostProcessAnimBPLODThreshold; TUniquePtr<FSkeletalMeshRenderData> SkeletalMeshRenderData; TArray<TObjectPtr<class USkeletalMeshSocket>> Sockets;
	virtual void UpdateMaterialUVChannelData(FMeshUVChannelInfo& UVChannelData, int32 MaterialIndex);
};
