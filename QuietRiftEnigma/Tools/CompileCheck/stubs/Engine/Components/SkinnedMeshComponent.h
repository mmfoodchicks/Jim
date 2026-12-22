#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "Engine/EngineTypes.h"
#include "Components/MeshComponent.h"
#include "Containers/SparseArray.h"
#include "Interfaces/Interface_AssetUserData.h"
#include "BoneIndices.h"
#include "ReferenceSkeleton.h"
#include "RHIFeatureLevel.h"
// forward declarations: found by compiling alone
struct FAnimUpdateRateParameters;
class USkeletalMesh; class USkinnedAsset; class USkeletalMeshSocket; class UPhysicsAsset; class USkinnedMeshComponent; class UMeshDeformer; class UMeshDeformerInstance; class UMeshDeformerInstanceSettings; class FSkeletalMeshObject; class FSkeletalMeshRenderData; class FColorVertexBuffer; class FSkinWeightVertexBuffer; class FSkeletalMeshLODRenderData; struct FSkelMeshRenderSection; struct FReferenceSkeleton; struct FSkelMeshComponentLODInfo; struct FVertexOffsetUsage; struct FExternalMorphSet; struct FExternalMorphSetWeights; struct FMeshDeformerSet; class UMorphTarget;
DECLARE_DELEGATE_OneParam(FOnAnimUpdateRateParamsCreated, FAnimUpdateRateParameters*);
DECLARE_DELEGATE_ThreeParams(FOnLODRequiredBonesUpdate, USkinnedMeshComponent*, int32, const TArray<FBoneIndexType>&);
DECLARE_MULTICAST_DELEGATE(FOnBoneTransformsFinalizedMultiCast);
enum EPhysBodyOp : int { PBO_None, PBO_Term, PBO_MAX };
enum EBoneVisibilityStatus : int { BVS_HiddenByParent, BVS_Visible, BVS_ExplicitlyHidden, BVS_MAX };
enum class EVisibilityBasedAnimTickOption : uint8 { AlwaysTickPoseAndRefreshBones, AlwaysTickPose, OnlyTickMontagesAndRefreshBonesWhenPlayingMontages, OnlyTickMontagesWhenNotRendered, OnlyTickPoseWhenRendered };
enum class ESkinCacheUsage : uint8;
enum class ESkinWeightProfileLayer : uint8 { Primary, Secondary };
namespace EBoneSpaces { enum Type : int { WorldSpace, ComponentSpace }; }
struct FActiveMorphTarget; using FMorphTargetWeightMap = TMap<const UMorphTarget*, int32>;
struct FSkelMeshComponentLODInfo { UE_STUB_STRUCT(FSkelMeshComponentLODInfo) UPROPERTY() TArray<bool> HiddenMaterials; FSkelMeshComponentLODInfo(); ~FSkelMeshComponentLODInfo(); FColorVertexBuffer* OverrideVertexColors; FSkinWeightVertexBuffer* OverrideSkinWeights; };
class USkinnedMeshComponent : public UMeshComponent
{
	UE_STUB_CLASS(USkinnedMeshComponent, UMeshComponent)
	USkinnedMeshComponent(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get()); virtual ~USkinnedMeshComponent();
	FMorphTargetWeightMap ActiveMorphTargets; FAnimUpdateRateParameters* AnimUpdateRateParams; UPROPERTY() uint8 bCanHighlightSelectedSections:1; UPROPERTY() uint8 bCastCapsuleDirectShadow:1;
	UPROPERTY() uint8 bCastCapsuleIndirectShadow:1; UPROPERTY() uint8 bComponentUseFixedSkelBounds:1; UPROPERTY() uint8 bConsiderAllBodiesForBounds:1; UPROPERTY() uint8 bCPUSkinning:1; UPROPERTY() uint8 bDisableMorphTarget:1;
	UPROPERTY() uint8 bDisplayBones:1; UPROPERTY() uint8 bDisplayDebugUpdateRateOptimizations:1; UPROPERTY() uint8 bEnableUpdateRateOptimizations:1; UPROPERTY() uint8 bForceWireframe:1; UPROPERTY() uint8 bHideSkin:1;
	UPROPERTY() uint8 bIgnoreLeaderPoseComponentLOD:1; UE_DEPRECATED(5.1, "bIgnoreMasterPoseComponentLOD") uint8 bIgnoreMasterPoseComponentLOD:1; UPROPERTY() uint8 bIncludeComponentLocationIntoBounds:1;
	UPROPERTY() uint8 bOverrideMinLod:1; UPROPERTY() uint8 bPerBoneMotionBlur:1; UPROPERTY() uint8 bRecentlyRendered:1; UPROPERTY() uint8 bRenderStatic:1; UPROPERTY() uint8 bSortTriangles:1; UPROPERTY() uint8 bSyncAttachParentLOD:1;
	UPROPERTY() uint8 bUseBoundsFromLeaderPoseComponent:1; UE_DEPRECATED(5.1, "bUseBoundsFromMasterPoseComponent") uint8 bUseBoundsFromMasterPoseComponent:1; UPROPERTY() uint8 bUseScreenRenderStateForUpdate:1;
	UPROPERTY() float CapsuleIndirectShadowMinVisibility; UPROPERTY() int32 ForcedLodModel; UPROPERTY() TWeakObjectPtr<USkinnedMeshComponent> LeaderPoseComponent; UPROPERTY() TArray<struct FSkelMeshComponentLODInfo> LODInfo;
	UE_DEPRECATED(5.1, "MasterPoseComponent") TWeakObjectPtr<USkinnedMeshComponent> MasterPoseComponent; float MaxDistanceFactor; UE_DEPRECATED(5.1, "MeshComponentUpdateFlag") uint8& MeshComponentUpdateFlag;
	FSkeletalMeshObject* MeshObject; void* MeshObjectFactoryUserData; UPROPERTY() int32 MinLodModel; TArray<float> MorphTargetWeights; UPROPERTY() float NanitePixelProgrammableDistance;
	FOnAnimUpdateRateParamsCreated OnAnimUpdateRateParamsCreated; UPROPERTY() TObjectPtr<class UPhysicsAsset> PhysicsAssetOverride; int32 PredictedLODLevel; FSkeletalMeshObject* PreviousMeshObject;
	UPROPERTY() UE_DEPRECATED(5.1, "SkeletalMesh") TObjectPtr<class USkeletalMesh> SkeletalMesh; UPROPERTY() TArray<ESkinCacheUsage> SkinCacheUsage; UPROPERTY() float StreamingDistanceMultiplier;
	UPROPERTY() EVisibilityBasedAnimTickOption VisibilityBasedAnimTickOption; UPROPERTY() UE_DEPRECATED(5.0, "MeshDeformerInstance_DEPRECATED") TObjectPtr<UMeshDeformerInstance> MeshDeformerInstance_DEPRECATED;
	UPROPERTY() UE_DEPRECATED(5.0, "WireframeColor_DEPRECATED") FColor WireframeColor_DEPRECATED;
	static void BindWorldDelegates();
	static void ComputeSkinnedPositions(USkinnedMeshComponent* Component, TArray<FVector3f>& OutPositions, TArray<FMatrix44f>& CachedRefToLocals, const FSkeletalMeshLODRenderData& LODData, const FSkinWeightVertexBuffer& SkinWeightBuffer);
	static void GetPhysicsRequiredBones(const USkinnedAsset* SkinnedAsset, const UPhysicsAsset* PhysicsAsset, TArray<FBoneIndexType>& OutRequiredBones);
	static FVector3f GetSkinnedVertexPosition(USkinnedMeshComponent* Component, int32 VertexIndex, const FSkeletalMeshLODRenderData& LODData, FSkinWeightVertexBuffer& SkinWeightBuffer, TArray<FMatrix44f>& CachedRefToLocals);
	static FVector3f GetSkinnedVertexPosition(USkinnedMeshComponent* Component, int32 VertexIndex, const FSkeletalMeshLODRenderData& LODDatal, FSkinWeightVertexBuffer& SkinWeightBuffer);
	static void GetSocketRequiredBones(const USkinnedAsset* SkinnedAsset, TArray<FBoneIndexType>& OutRequiredBones, TArray<FBoneIndexType>& NeededBonesForFillComponentSpaceTransforms);
	static void HandleFeatureLevelChanged(ERHIFeatureLevel::Type InFeatureLevel, TWeakObjectPtr<UWorld> InWorld); static void HandlePostWorldCreation(UWorld* InWorld);
	static void MergeInBoneIndexArrays(TArray<FBoneIndexType>& BaseArray, const TArray<FBoneIndexType>& InsertArray); static bool ShouldRenderNaniteSkinnedMeshes();
	void AddExternalMorphSet(int32 LOD, int32 ID, TSharedPtr<FExternalMorphSet> MorphSet); void AddSocketOverride(FName SourceSocketName, FName OverrideSocketName, bool bWarnHasOverrided = true);
	void AllowDuplicateTransformUpdates(bool bAllow); UFUNCTION() bool BoneIsChildOf(FName BoneName, FName ParentBoneName) const; void CacheRefToLocalMatrices(TArray<FMatrix44f>& OutRefToLocal) const;
	UFUNCTION() void ClearAllSkinWeightProfiles(); void ClearExternalMorphSets(int32 LOD); void ClearMotionVector(); virtual void ClearRefPoseOverride(); UFUNCTION() void ClearSkinWeightOverride(int32 LODIndex);
	UFUNCTION() void ClearSkinWeightProfile(ESkinWeightProfileLayer InLayer = ESkinWeightProfileLayer::Primary); UFUNCTION() void ClearVertexColorOverride(int32 LODIndex); int32 ComputeMinLOD() const;
	void EnableExternalEvaluationRateLimiting(bool bInEnable); void EnableExternalInterpolation(bool bInEnable); void EnableExternalTickRateControl(bool bInEnable); void EnableExternalUpdate(bool bInEnable);
	virtual void FinalizeBoneTransform(); FName FindClosestBone(FVector TestLocation, FVector* BoneLocation = nullptr, float IgnoreScale = 0.f, bool bRequirePhysicsAsset = false) const;
	UFUNCTION() FName FindClosestBone_K2(FVector TestLocation, FVector& BoneLocation, float IgnoreScale = 0.f, bool bRequirePhysicsAsset = false) const; virtual UMorphTarget* FindMorphTarget(FName MorphTargetName) const;
	void ForceMotionVector(); virtual void GetAdditionalRequiredBonesForLeader(int32 LODIndex, TArray<FBoneIndexType>& InOutRequiredBones) const; UFUNCTION() bool GetAlwaysUseMeshDeformer() const;
	const USkinnedMeshComponent* GetBaseComponent() const; FVector GetBoneAxis(FName BoneName, EAxis::Type Axis) const; UFUNCTION() int32 GetBoneIndex(FName BoneName) const;
	FVector GetBoneLocation(FName BoneName, EBoneSpaces::Type Space = EBoneSpaces::WorldSpace) const; FMatrix GetBoneMatrix(int32 BoneIndex) const; UFUNCTION() FName GetBoneName(int32 BoneIndex) const;
	void GetBoneNames(TArray<FName>& BoneNames); FQuat GetBoneQuaternion(FName BoneName, EBoneSpaces::Type Space = EBoneSpaces::WorldSpace) const; FTransform GetBoneTransform(int32 BoneIndex, const FTransform& LocalToWorld) const;
	UFUNCTION() FTransform GetBoneTransform(FName InBoneName, ERelativeTransformSpace TransformSpace = RTS_World) const; FTransform GetBoneTransform(int32 BoneIndex) const; uint32 GetBoneTransformRevisionNumber() const;
	const TArray<uint8>& GetBoneVisibilityStates() const; FBoxSphereBounds GetCachedLocalBounds() const; TObjectPtr<UMeshDeformer> GetComponentMeshDeformer() const; const TArray<FTransform>& GetComponentSpaceTransforms() const;
	bool GetCPUSkinningEnabled() const; uint32 GetCurrentBoneTransformFrame() const; void GetCurrentRefToLocalMatrices(TArray<FMatrix44f>& OutRefToLocals, int32 InLodIdx, const TArray<FBoneIndexType>* ExtraRequiredBoneIndices) const;
	UFUNCTION() TArray<FName> GetCurrentSkinWeightProfileLayerNames() const; UFUNCTION() FName GetCurrentSkinWeightProfileName(ESkinWeightProfileLayer InLayer) const;
	UFUNCTION() FTransform GetDeltaTransformFromRefPose(FName BoneName, FName BaseName) const; TArray<uint8>& GetEditableBoneVisibilityStates(); const TArray<uint8>& GetEditableBoneVisibilityStates() const;
	TArray<FTransform>& GetEditableComponentSpaceTransforms(); const TArray<FTransform>& GetEditableComponentSpaceTransforms() const; uint8 GetExternalTickRate() const;
	const TArray<TWeakObjectPtr<USkinnedMeshComponent>>& GetFollowerPoseComponents() const; UFUNCTION() int32 GetForcedLOD() const; bool GetForceUpdateDynamicDataImmediately() const; const TArray<int32>& GetLeaderBoneMap() const;
	virtual int32 GetLODBias() const; UE_DEPRECATED(5.1, "GetMasterBoneMap") const TArray<int32>& GetMasterBoneMap() const; int32 GetMaterialPreview() const; UFUNCTION() UMeshDeformerInstance* GetMeshDeformerInstance() const;
	UMeshDeformerInstance* GetMeshDeformerInstanceForLOD(int32 LODIndex) const; virtual int32 GetMeshDeformerMaxLOD() const; const FSkeletalMeshObject* GetMeshObject() const; UFUNCTION() int32 GetNumBones() const;
	int32 GetNumComponentSpaceTransforms() const; UFUNCTION() int32 GetNumLODs() const; UFUNCTION() FName GetParentBone(FName BoneName) const; UPhysicsAsset* GetPhysicsAsset() const; UFUNCTION() int32 GetPredictedLODLevel() const;
	void GetPreSkinnedLocalBounds(FBoxSphereBounds& OutBounds) const; uint32 GetPreviousBoneTransformRevisionNumber() const; const TArray<uint8>& GetPreviousBoneVisibilityStates() const;
	const TArray<FTransform>& GetPreviousComponentTransformsArray() const; UFUNCTION() FVector GetRefPosePosition(int32 BoneIndex) const; UFUNCTION() FTransform GetRefPoseTransform(int32 BoneIndex) const;
	int32 GetSectionPreview() const; int32 GetSelectedEditorMaterial() const; int32 GetSelectedEditorSection() const; FSkeletalMeshRenderData* GetSkeletalMeshRenderData() const; UFUNCTION() USkinnedAsset* GetSkinnedAsset() const;
	FSkinWeightVertexBuffer* GetSkinWeightBuffer(int32 LODIndex) const; UE_DEPRECATED(5.1, "GetSlavePoseComponents") const TArray<TWeakObjectPtr<USkinnedMeshComponent>>& GetSlavePoseComponents() const;
	UFUNCTION() FName GetSocketBoneName(FName InSocketName) const; USkeletalMeshSocket const* GetSocketByName(FName InSocketName) const;
	USkeletalMeshSocket const* GetSocketInfoByName(FName InSocketName, FTransform& OutTransform, int32& OutBoneIndex) const;
	UFUNCTION() bool GetTwistAndSwingAngleOfDeltaRotationFromRefPose(FName BoneName, float& OutTwistAngle, float& OutSwingAngle) const; int32 GetValidMinLOD(const int32 InMinLODIndex) const;
	FColor GetVertexColor(int32 VertexIndex) const; FVector2D GetVertexUV(int32 VertexIndex, uint32 UVChannel) const; bool HasAnyAttachedSockets() const; bool HasExternalMorphSet(int32 LOD, int32 ID) const;
	bool HasMeshDeformer() const; bool HasMeshDeformer(int32 LodIdx) const; virtual bool HasValidNaniteData() const; virtual void HideBone(int32 BoneIndex, EPhysBodyOp PhysBodyOption);
	UFUNCTION() void HideBoneByName(FName BoneName, EPhysBodyOp PhysBodyOption); void InitLODInfos(); void InvalidateCachedBounds(); bool IsBoneHidden(int32 BoneIndex) const; UFUNCTION() bool IsBoneHiddenByName(FName BoneName);
	UFUNCTION() bool IsMaterialSectionShown(int32 MaterialID, int32 LODIndex); virtual bool IsPlayingNetworkedRootMotionMontage() const; virtual bool IsPlayingRootMotion() const; virtual bool IsPlayingRootMotionFromEverything() const;
	bool IsSkinCacheAllowed(int32 LodIdx) const; bool IsSkinWeightProfilePending() const; bool IsUsingExternalInterpolation() const; bool IsUsingExternalTickRateControl() const; UFUNCTION() bool IsUsingSkinWeightProfile() const;
	bool IsValidExternalMorphSetLODIndex(int32 LOD) const; UFUNCTION() void OverrideMinLOD(int32 InNewMinLOD); virtual void PostAssetCompilation(); virtual void PostInitMeshObject(FSkeletalMeshObject*); void RebuildVisibilityArray();
	virtual void RefreshBoneTransforms(FActorComponentTickFunction* TickFunction = nullptr); void RefreshExternalMorphTargetWeights(bool bZeroOldWeights); void RefreshFollowerComponents(); void RefreshSlaveComponents();
	virtual FDelegateHandle RegisterOnBoneTransformsFinalizedDelegate(const FOnBoneTransformsFinalizedMultiCast::FDelegate&); void ReleaseResources(); void RemoveAllSocketOverrides(); void RemoveExternalMorphSet(int32 LOD, int32 ID);
	void RemoveSocketOverrides(FName SourceSocketName); void ResizeExternalMorphTargetSets(); UFUNCTION() void SetAlwaysUseMeshDeformer(bool bShouldAlwaysUseMeshDeformer);
	UFUNCTION() void SetCapsuleIndirectShadowMinVisibility(float NewValue); UFUNCTION() void SetCastCapsuleDirectShadow(bool bNewValue); UFUNCTION() void SetCastCapsuleIndirectShadow(bool bNewValue);
	void SetComponentSpaceTransformsDoubleBuffering(bool bInDoubleBufferedComponentSpaceTransforms); void SetCPUSkinningEnabled(bool bEnable, bool bRecreateRenderStateImmediately = false); void SetExternalDeltaTime(float InDeltaTime);
	void SetExternalInterpolationAlpha(float InAlpha); void SetExternalTickRate(uint8 InTickRate); UFUNCTION() void SetForcedLOD(int32 InNewForcedLOD); void SetForceUpdateDynamicDataImmediately(bool bForceUpdateImmediately);
	void SetForceWireframe(bool InForceWireframe); UFUNCTION() void SetLeaderPoseComponent(USkinnedMeshComponent* NewLeaderBoneComponent, bool bForceUpdate = false, bool bInFollowerShouldTickPose = false);
	UE_DEPRECATED(5.1, "SetMasterPoseComponent") void SetMasterPoseComponent(USkinnedMeshComponent* NewMasterBoneComponent, bool bForceUpdate = false); void SetMaterialPreview(int32 InMaterialIndexPreview);
	UFUNCTION() void SetMeshDeformer(UMeshDeformer* InMeshDeformer); UFUNCTION() UE_DEPRECATED(5.0, "SetMinLOD") void SetMinLOD(int32 InNewMinLOD);
	UFUNCTION() virtual void SetPhysicsAsset(UPhysicsAsset* NewPhysicsAsset, bool bForceReInit = false); virtual void SetRefPoseOverride(const TArray<FTransform>& NewRefPoseTransforms); UFUNCTION() void SetRenderStatic(bool bNewValue);
	void SetSectionPreview(int32 InSectionIndexPreview); void SetSelectedEditorMaterial(int32 NewSelectedEditorMaterial); void SetSelectedEditorSection(int32 NewSelectedEditorSection);
	UE_DEPRECATED(5.1, "SetSkeletalMesh") virtual void SetSkeletalMesh(USkeletalMesh* NewMesh, bool bReinitPose = true); void SetSkinnedAsset(USkinnedAsset* InSkinnedAsset);
	UFUNCTION() virtual void SetSkinnedAssetAndUpdate(USkinnedAsset* NewMesh, bool bReinitPose = true); UFUNCTION() bool SetSkinWeightProfile(FName InProfileName, ESkinWeightProfileLayer InLayer = ESkinWeightProfileLayer::Primary);
	void SetVertexColorOverride(int32 LODIndex, const TArray<FColor>& VertexColors); UFUNCTION() void SetVertexColorOverride_LinearColor(int32 LODIndex, const TArray<FLinearColor>& VertexColors); virtual bool ShouldCPUSkin();
	virtual bool ShouldNaniteSkin(); virtual bool ShouldTickPose() const; virtual bool ShouldUpdateTransform(bool bLODHasChanged) const; bool ShouldUseUpdateRateOptimizations() const;
	UFUNCTION() void ShowAllMaterialSections(int32 LODIndex); UFUNCTION() void ShowMaterialSection(int32 MaterialID, int32 SectionIndex, bool bShow, int32 LODIndex); virtual void TickPose(float DeltaTime, bool bNeedsValidRootMotion);
	UFUNCTION() void TransformFromBoneSpace(FName BoneName, FVector InPosition, FRotator InRotation, FVector& OutPosition, FRotator& OutRotation);
	UFUNCTION() void TransformToBoneSpace(FName BoneName, FVector InPosition, FRotator InRotation, FVector& OutPosition, FRotator& OutRotation) const; virtual void UnHideBone(int32 BoneIndex);
	UFUNCTION() void UnHideBoneByName(FName BoneName); UFUNCTION() void UnloadSkinWeightProfile(FName InProfileName); virtual void UnregisterOnBoneTransformsFinalizedDelegate(const FDelegateHandle&);
	UFUNCTION() void UnsetMeshDeformer(); virtual void UpdateFollowerComponent(); void UpdateLeaderBoneMap(); virtual bool UpdateLODStatus(); UE_DEPRECATED(5.1, "UpdateMasterBoneMap") void UpdateMasterBoneMap();
	void UpdateMorphMaterialUsageOnProxy(); void UpdateSkinWeightOverrideBuffer(); UE_DEPRECATED(5.1, "UpdateSlaveComponent") virtual void UpdateSlaveComponent(); virtual void UpdateVisualizeLODString(FString& DebugString);
	virtual bool PrestreamMeshLODs(float Seconds); virtual void RegisterLODStreamingCallback(FLODStreamingCallback&& CallbackStreamingStart, FLODStreamingCallback&& CallbackStreamingDone, float TimeoutStartSecs, float TimeoutDoneSecs);
	virtual void RegisterLODStreamingCallback(FLODStreamingCallback&& Callback, int32 LODIdx, float TimeoutSecs, bool bOnStreamIn); virtual FPrimitiveSceneProxy* CreateSceneProxy();
	virtual UMaterialInterface* GetMaterial(int32 ElementIndex) const; virtual int32 GetMaterialIndex(FName MaterialSlotName) const; virtual TArray<FName> GetMaterialSlotNames() const; virtual int32 GetNumMaterials() const;
	virtual float GetStreamingScale() const; virtual void GetUsedMaterials(TArray<UMaterialInterface*>& OutMaterials, bool bGetDebugMaterials = false) const; virtual bool IsMaterialSlotNameValid(FName MaterialSlotName) const;
	virtual FBoxSphereBounds CalcBounds(const FTransform& LocalToWorld) const; virtual bool DoesSocketExist(FName InSocketName) const;
	virtual bool GetMaterialPropertyPath(int32 ElementIndex, UObject*& OutOwner, FString& OutPropertyPath, FProperty*& OutProperty);
	virtual FTransform GetSocketTransform(FName InSocketName, ERelativeTransformSpace TransformSpace = RTS_World) const; virtual bool HasAnySockets() const; virtual void OnChildAttached(USceneComponent* ChildComponent);
	virtual void OnChildDetached(USceneComponent* ChildComponent); virtual void UpdateBounds();
	virtual bool UpdateOverlapsImpl(const TOverlapArrayView* NewPendingOverlaps, bool bDoNotifies, const TOverlapArrayView* OverlapsAtEndLocation); virtual bool IsCompiling() const;
	UFUNCTION() UE_DEPRECATED(5.0, "GetSkeletalMesh_DEPRECATED") USkeletalMesh* GetSkeletalMesh_DEPRECATED() const; UE_DEPRECATED(5.0, "SetSkeletalMesh_DEPRECATED") void SetSkeletalMesh_DEPRECATED(USkeletalMesh* NewMesh);
protected:
	UPROPERTY() uint8 bForceMeshObjectUpdate:1; TArray<FTransform> ComponentSpaceTransformsArray; int32 ForceStreamedLodModel; int32 MaterialIndexPreview; int32 SectionIndexPreview; int32 SelectedEditorMaterial;
	int32 SelectedEditorSection; UPROPERTY() TObjectPtr<class USkinnedAsset> SkinnedAsset;
	virtual void AddFollowerPoseComponent(USkinnedMeshComponent* SkinnedMeshComponent); UE_DEPRECATED(5.1, "AddSlavePoseComponent") virtual void AddSlavePoseComponent(USkinnedMeshComponent* SkinnedMeshComponent);
	virtual bool AllocateTransformData(); FBoxSphereBounds CalcMeshBound(const FVector3f& RootOffset, bool UsePhysicsAsset, const FTransform& Transform) const; uint8 ComputeMaxFirstLODIdxInAttachmentTree();
	virtual void DeallocateTransformData(); virtual void DispatchParallelTickPose(FActorComponentTickFunction* TickFunction); void FlipEditableSpaceBases(); FMeshDeformerSet GetActiveMeshDeformers() const;
	void RefreshUpdateRateParams(); void ReleaseUpdateRateParams(); virtual void RemoveFollowerPoseComponent(USkinnedMeshComponent* SkinnedMeshComponent);
	UE_DEPRECATED(5.1, "RemoveSlavePoseComponent") virtual void RemoveSlavePoseComponent(USkinnedMeshComponent* SkinnedMeshComponent); void SetMeshDeformer(bool bInSetMeshDeformer, UMeshDeformer* InMeshDeformer);
	virtual void SetPredictedLODLevel(int32 InPredictedLODLevel); bool ShouldUpdateBoneVisibility() const; void UpdateCachedSocketAttachmentFlag();
	bool UpdateLODStatus_Internal(int32 InLeaderPoseComponentPredictedLODLevel, bool bRequestedByLeaderPoseComponent);
	virtual void GetDefaultMaterialSlotsOverlayMaterial(TArray<TObjectPtr<UMaterialInterface>>& OutMaterialSlotOverlayMaterials) const; virtual UMaterialInterface* GetDefaultOverlayMaterial() const;
	virtual float GetDefaultOverlayMaterialMaxDrawDistance() const; virtual UObject const* AdditionalStatObject() const; virtual void BeginPlay(); virtual void CreateRenderState_Concurrent(FRegisterComponentContext* Context);
	virtual void DestroyRenderState_Concurrent(); virtual void OnRegister(); virtual void OnUnregister(); virtual bool RequiresGameThreadEndOfFrameRecreate() const; virtual void SendRenderDynamicData_Concurrent();
	virtual void TickComponent(float DeltaTime, enum ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction);
};
