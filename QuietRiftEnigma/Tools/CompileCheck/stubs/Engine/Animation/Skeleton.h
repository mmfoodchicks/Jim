#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "UObject/Object.h"
#include "UObject/WeakObjectPtr.h"
#include "UObject/SoftObjectPtr.h"
#include "Misc/Guid.h"
#include "ReferenceSkeleton.h"
#include "Interfaces/Interface_AssetUserData.h"
#include "Interfaces/Interface_PreviewMeshProvider.h"
#include "Animation/AnimTypes.h"
#include "UObject/ObjectKey.h"
// forward declarations: found by compiling alone
#include "Delegates/IDelegateInstance.h"
class UAnimSequence; class UBlendProfile; class UBlendSpace; class URig; class USkeletalMesh; class USkeletalMeshSocket; class USkinnedAsset; class UDataAsset; class USkeleton; class UAnimSequenceBase; struct FAssetData; struct FSkeletonRemapping; struct FCurveMetaData; class UAssetUserData;
namespace EBoneTranslationRetargetingMode { enum Type : int { Animation, Skeleton, AnimationScaled, AnimationRelative, OrientAndScale }; }
struct FBoneNode { UE_STUB_STRUCT(FBoneNode) UPROPERTY() TEnumAsByte<EBoneTranslationRetargetingMode::Type> TranslationRetargetingMode; FBoneNode(); };
struct FReferencePose { UE_STUB_STRUCT(FReferencePose) UPROPERTY() FName PoseName; UPROPERTY() TArray<FTransform> ReferencePose; };
struct FSkeletonToMeshLinkup { UE_STUB_STRUCT(FSkeletonToMeshLinkup) UPROPERTY() TArray<int32> SkeletonToMeshTable; UPROPERTY() TArray<int32> MeshToSkeletonTable; };
struct FAnimSlotGroup { UE_STUB_STRUCT(FAnimSlotGroup) static const FName DefaultGroupName; static const FName DefaultSlotName; UPROPERTY() FName GroupName; UPROPERTY() TArray<FName> SlotNames; FAnimSlotGroup(); FAnimSlotGroup(FName InGroupName); };
struct FVirtualBone { UE_STUB_STRUCT(FVirtualBone) UPROPERTY() FName SourceBoneName; UPROPERTY() FName TargetBoneName; UPROPERTY() FName VirtualBoneName; FVirtualBone(); FVirtualBone(FName InSource, FName InTarget); };
DECLARE_MULTICAST_DELEGATE(FOnRetargetSourceChangedMulticaster_Stub);
class USkeleton : public UObject, public IInterface_AssetUserData, public IInterface_PreviewMeshProvider
{
	UE_STUB_CLASS(USkeleton, UObject)
	USkeleton(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	typedef TArray<FBoneNode> FBoneTreeType;
	static const FName AnimNotifyTag; static const FString AnimNotifyTagDelimiter; static const FName AnimSyncMarkerTag; static const FString AnimSyncMarkerTagDelimiter; static const FName AttributeTag;
	static const FName CompatibleSkeletonsNameTag; static const FString CompatibleSkeletonsTagDelimiter; static const FName CurveNameTag; static const FString CurveTagDelimiter; UPROPERTY() TArray<FName> AnimationNotifies;
	TMap<FName, FReferencePose> AnimRetargetSources; UPROPERTY() TArray<TObjectPtr<UBlendProfile>> BlendProfiles; TSoftObjectPtr<USkeleton> CachedSoftObjectPtr; UPROPERTY() TArray<TObjectPtr<class USkeletalMeshSocket>> Sockets;
	UPROPERTY() UE_DEPRECATED(5.0, "RefLocalPoses_DEPRECATED") TArray<FTransform> RefLocalPoses_DEPRECATED;
	void AccumulateCurveMetaData(FName CurveName, bool bMaterialSet, bool bMorphtargetSet); UFUNCTION() void AddCompatibleSkeleton(const USkeleton* SourceSkeleton);
	UFUNCTION() void AddCompatibleSkeletonSoft(const TSoftObjectPtr<USkeleton>& SourceSkeleton); bool AddCurveMetaData(FName CurveName, bool bTransact);
	const FSkeletonToMeshLinkup& AddMeshLinkupData(const USkinnedAsset* InSkinnedAsset); void AddNewAnimationNotify(FName NewAnimNotifyName);
	bool AddNewNamedVirtualBone(const FName SourceBoneName, const FName TargetBoneName, const FName NewVirtualBoneName); bool AddNewVirtualBone(const FName SourceBoneName, const FName TargetBoneName, FName& NewVirtualBoneName);
	bool AddNewVirtualBone(const FName SourceBoneName, const FName TargetBoneName); bool AddSlotGroupName(const FName& InNewGroupName); void CallbackRetargetSourceChanged(); void ClearCacheData(); void CollectAnimationNotifies();
	void CollectAnimationNotifies(TArray<FName>& OutNotifies) const; bool ContainsSlotName(const FName& InSlotName) const; UBlendProfile* CreateNewBlendProfile(const FName& InProfileName);
	FAnimSlotGroup* FindAnimSlotGroup(const FName& InGroupName); const FAnimSlotGroup* FindAnimSlotGroup(const FName& InGroupName) const; USkeletalMesh* FindCompatibleMesh() const;
	const FSkeletonToMeshLinkup& FindOrAddMeshLinkupData(const USkinnedAsset* InSkinnedAsset); USkeletalMeshSocket* FindSocket(FName InSocketName) const;
	USkeletalMeshSocket* FindSocketAndIndex(FName InSocketName, int32& OutIndex) const; void ForEachCurveMetaData(TFunctionRef<void(FName, const FCurveMetaData&)> InFunction) const;
	UDataAsset* GetAdditionalPreviewSkeletalMeshes() const; uint16 GetAnimCurveUidVersion() const; USkeletalMesh* GetAssetPreviewMesh(UObject* InAsset); UFUNCTION() UBlendProfile* GetBlendProfile(const FName& InProfileName);
	EBoneTranslationRetargetingMode::Type GetBoneTranslationRetargetingMode(const int32 BoneTreeIdx, bool bDisableRetargeting) const; int32 GetChildBones(int32 ParentBoneIndex, TArray<int32>& Children) const;
	void GetCompatibleAssets(UClass* AssetClass, const TCHAR* InTag, TArray<FAssetData>& OutAssets) const; void GetCompatibleSkeletonAssets(TArray<FAssetData>& OutAssets) const;
	const TArray<TSoftObjectPtr<USkeleton>>& GetCompatibleSkeletons() const; FCurveMetaData* GetCurveMetaData(FName CurveName); const FCurveMetaData* GetCurveMetaData(FName CurveName) const;
	bool GetCurveMetaDataMaterial(FName CurveName) const; bool GetCurveMetaDataMorphTarget(FName CurveName) const; void GetCurveMetaDataNames(TArray<FName>& OutNames) const; const TArray<FName>& GetExistingMarkerNames() const;
	const FGuid GetGuid() const; int32 GetMeshBoneIndexFromSkeletonBoneIndex(const USkinnedAsset* InSkinnedAsset, const int32 SkeletonBoneIndex); int32 GetNumCurveMetaData() const; EAxis::Type GetPreviewForwardAxis() const;
	int32 GetRawAnimationTrackIndex(const int32 InSkeletonBoneIndex, const UAnimSequence* InAnimSeq); const FReferenceSkeleton& GetReferenceSkeleton() const; const TArray<FTransform>& GetRefLocalPoses(FName RetargetSource) const;
	FName GetRetargetSourceForMesh(USkinnedAsset* InSkinnedAsset) const; void GetRetargetSources(TArray<FName>& OutRetargetSources) const;
	int32 GetSkeletonBoneIndexFromMeshBoneIndex(const USkinnedAsset* InSkinnedAsset, const int32 MeshBoneIndex); const FSkeletonRemapping* GetSkeletonRemapping(const USkeleton* SourceSkeleton) const;
	FName GetSlotGroupName(const FName& InSlotName) const; const TArray<FAnimSlotGroup>& GetSlotGroups() const; bool GetUseRetargetModesFromCompatibleSkeleton() const; FGuid GetVirtualBoneGuid() const;
	const TArray<FVirtualBone>& GetVirtualBones() const; void HandleVirtualBoneChanges(); bool IsCompatibleForEditor(const FString& SkeletonAssetString) const; bool IsCompatibleForEditor(const USkeleton* InSkeleton) const;
	bool IsCompatibleForEditor(const FAssetData& AssetData, const TCHAR* InTag) const; bool IsCompatibleMesh(const USkinnedAsset* InSkinnedAsset, bool bDoParentChainCheck) const; void LoadAdditionalPreviewSkeletalMeshes();
	bool MergeAllBonesToBoneTree(const USkinnedAsset* InSkinnedAsset, bool bShowProgress); bool MergeBonesToBoneTree(const USkinnedAsset* InSkinnedAsset, const TArray<int32>& RequiredRefBones, bool bShowProgress);
	void RebuildLinkup(const USkinnedAsset* InSkinnedAsset); bool RecreateBoneTree(USkinnedAsset* InSkinnedAsset); void RegisterMarkerName(FName MarkerName); bool RegisterSlotNode(const FName& InSlotName);
	void RemoveAnimationNotify(FName AnimNotifyName); void RemoveBonesFromSkeleton(const TArray<FName>& BonesToRemove, bool bRemoveChildBones); void RemoveCompatibleSkeleton(const USkeleton* SourceSkeleton);
	void RemoveCompatibleSkeleton(const TSoftObjectPtr<USkeleton>& SourceSkeleton); bool RemoveCurveMetaData(FName CurveName); bool RemoveCurveMetaData(TArrayView<FName> CurveNames);
	void RemoveLinkup(const USkinnedAsset* InSkinnedAsset); bool RemoveMarkerName(FName MarkerName); void RemoveSlotGroup(const FName& InSlotName); void RemoveSlotName(const FName& InSlotName);
	void RemoveVirtualBones(const TArray<FName>& BonesToRemove); void RenameAnimationNotify(FName OldAnimNotifyName, FName NewAnimNotifyName);
	UBlendProfile* RenameBlendProfile(const FName& InProfileName, const FName& InNewProfileName); bool RenameCurveMetaData(FName OldName, FName NewName); bool RenameMarkerName(FName InOldName, FName InNewName);
	void RenameSlotName(const FName& OldName, const FName& NewName); void RenameVirtualBone(const FName OriginalBoneName, const FName NewBoneName); void SetAdditionalPreviewSkeletalMeshes(UDataAsset* InPreviewCollectionAsset);
	void SetBoneTranslationRetargetingMode(const int32 BoneIndex, EBoneTranslationRetargetingMode::Type NewRetargetingMode, bool bChildrenToo); void SetCurveMetaDataMaterial(FName CurveName, bool bOverrideMaterial);
	void SetCurveMetaDataMorphTarget(FName CurveName, bool bOverrideMorphTarget); void SetSlotGroupName(const FName& InSlotName, const FName& InGroupName); void SetUseRetargetModesFromCompatibleSkeleton(bool bUse);
	bool ShouldFilterAsset(const FAssetData& InAssetData, const TCHAR* InTag) const; void UnregisterOnRetargetSourceChanged(FDelegateHandle Handle); void UnregisterOnSkeletonHierarchyChanged(FDelegateUserObject Unregister);
	void UpdateReferencePoseFromMesh(const USkinnedAsset* InSkinnedAsset); void UpdateRetargetSource(const FName InName); int32 ValidatePreviewAttachedObjects(); virtual void AddAssetUserData(UAssetUserData* InUserData);
	virtual const TArray<UAssetUserData*>* GetAssetUserDataArray() const; virtual UAssetUserData* GetAssetUserDataOfClass(TSubclassOf<UAssetUserData> InUserDataClass);
	virtual void RemoveUserDataOfClass(TSubclassOf<UAssetUserData> InUserDataClass); virtual USkeletalMesh* GetPreviewMesh() const; virtual USkeletalMesh* GetPreviewMesh(bool bFindIfNotSet = false);
	virtual void SetPreviewMesh(USkeletalMesh* PreviewMesh, bool bMarkAsDirty = true);
protected:
	UPROPERTY() TSoftObjectPtr<class UDataAsset> AdditionalPreviewSkeletalMeshes; UPROPERTY() TSoftObjectPtr<class USkeletalMesh> PreviewSkeletalMesh;
	TMap<TObjectKey<USkinnedAsset>, TUniquePtr<FSkeletonToMeshLinkup>> SkinnedAssetLinkupCache; TArray<FAnimSlotGroup> SlotGroups; TMap<FName, FName> SlotToGroupNameMap;
	void BuildLinkupData(const USkinnedAsset* InSkinnedAsset, FSkeletonToMeshLinkup& NewMeshLinkup); void ConvertToFReferenceSkeleton();
	bool CreateReferenceSkeletonFromMesh(const USkinnedAsset* InSkinnedAsset, const TArray<int32>& RequiredRefBones); bool DoesParentChainMatch(int32 StartBoneTreeIndex, const USkinnedAsset* InSkinnedAsset) const;
	void HandleSkeletonHierarchyChange(bool bShowProgress); void RefreshAllRetargetSources();
};
