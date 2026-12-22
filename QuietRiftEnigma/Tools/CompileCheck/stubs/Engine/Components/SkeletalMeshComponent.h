#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "UObject/WeakObjectPtr.h"
#include "Templates/SubclassOf.h"
#include "Engine/EngineTypes.h"
#include "CollisionQueryParams.h"
#include "Animation/AnimationAsset.h"
#include "Animation/AnimCurveTypes.h"
#include "Interfaces/Interface_CollisionDataProvider.h"
#include "Components/SkinnedMeshComponent.h"
#include "SingleAnimationPlayData.h"
#include "Animation/PoseSnapshot.h"
// forward declarations: found by compiling alone
struct FEngineShowFlags;
class UParticleSystemComponent;
struct FAnimationEvaluationContext;
struct FCanvas;
class UAnimInstance; class UAnimSequence; class UAnimSequenceBase; class UAnimSingleNodeInstance; class USkeletalMesh; class USkeletalMeshComponent; class UPhysicsAsset; class UPhysicalMaterial; class UBodySetup; class UClothingAssetBase; class UClothingSimulationFactory; class UClothingSimulationInteractor; class UClothingInteractor; class UAnimSharingManager; class IClothingSimulation; class IClothingSimulationContext; class IClothingSimulationInterface; class FPhysScene; struct FConstraintInstance; struct FConstraintInstanceAccessor; struct FConstraintProfileProperties; struct FConstrainComponentPropName; struct FClosestPointOnPhysicsAsset; struct FPhysicalAnimationData; struct FPoseSnapshot; class UAnimBlueprint; class UAnimBlueprintGeneratedClass; struct FClothCollisionSource; struct FBodyInstance; struct FCompactHeapPose_Stub;
DECLARE_MULTICAST_DELEGATE(FOnSkelMeshTeleportedMultiCast); DECLARE_MULTICAST_DELEGATE_OneParam(FOnSkelMeshPhysicsCreatedMultiCast_Stub, USkeletalMeshComponent*);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnAnimInitialized);
namespace EAnimationMode { enum Type : int { AnimationBlueprint, AnimationSingleNode, AnimationCustomMode }; }
namespace EKinematicBonesUpdateToPhysics { enum Type : int { SkipSimulatingBones, SkipAllBones }; }
namespace EPhysicsTransformUpdateMode { enum Type : int { SimulationUpatesComponentTransform, ComponentTransformIsKinematic }; }
class USkeletalMeshComponent : public USkinnedMeshComponent, public IInterface_CollisionDataProvider
{
	UE_STUB_CLASS(USkeletalMeshComponent, USkinnedMeshComponent)
	USkeletalMeshComponent(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get()); virtual ~USkeletalMeshComponent();
	UPROPERTY() FSingleAnimationPlayData AnimationData; UPROPERTY() TObjectPtr<class UAnimBlueprintGeneratedClass> AnimBlueprintGeneratedClass; UPROPERTY() TSubclassOf<UAnimInstance> AnimClass;
	UPROPERTY() TObjectPtr<UAnimInstance> AnimScriptInstance; UPROPERTY() uint8 bAllowClothActors:1; UPROPERTY() uint8 bAnimTreeInitialised:1; UPROPERTY() uint8 bBlendPhysics:1; UPROPERTY() uint8 bCollideWithAttachedChildren:1;
	UPROPERTY() uint8 bCollideWithEnvironment:1; UPROPERTY() uint8 bDeferKinematicBoneUpdate:1; UPROPERTY() uint8 bDisableClothSimulation:1; UPROPERTY() uint8 bEnableAnimation:1; UPROPERTY() uint8 bEnableLineCheckWithBounds:1;
	UPROPERTY() uint8 bEnablePerPolyCollision:1; UPROPERTY() uint8 bEnablePhysicsOnDedicatedServer:1; UPROPERTY() uint8 bForceCollisionUpdate:1; UPROPERTY() uint8 bForceRefpose:1; UPROPERTY() uint8 bHasValidBodies:1;
	UPROPERTY() uint8 bIsAutonomousTickPose:1; uint8 bLocalSpaceKinematics:1; UPROPERTY() uint8 bNoSkeletonUpdate:1; TArray<struct FBodyInstance*> Bodies; int32 BodyIndex; UPROPERTY() TObjectPtr<class UBodySetup> BodySetup;
	UPROPERTY() uint8 bOldForceRefPose:1; TArray<FTransform> BoneSpaceTransforms; UPROPERTY() uint8 bOnlyAllowAutonomousTickPose:1; UPROPERTY() uint8 bPauseAnims:1; uint8 bPrevDisableClothSimulation:1;
	UPROPERTY() uint8 bPropagateCurvesToFollowers:1; UE_DEPRECATED(5.1, "bPropagateCurvesToSlaves") uint8 bPropagateCurvesToSlaves:1; UPROPERTY() uint8 bRequiredBonesUpToDate:1; UPROPERTY() uint8 bResetAfterTeleport:1;
	UPROPERTY() uint8 bShowPrePhysBones:1; uint8 bSimulationUpdatesChildTransforms:1; UPROPERTY() uint8 bSkipBoundsUpdateWhenInterpolating:1; UPROPERTY() uint8 bSkipKinematicUpdateWhenInterpolating:1;
	UPROPERTY() uint8 bUpdateJointsFromAnimation:1; UPROPERTY() uint8 bUpdateMeshWhenKinematic:1; UPROPERTY() uint8 bUpdateOverlapsOnAnimationFinalize:1; UPROPERTY() uint8 bUseRefPoseOnInitAnim:1;
	UPROPERTY() bool bWaitForParallelClothTask; UPROPERTY() uint16 CachedAnimCurveUidVersion; UPROPERTY() float ClothBlendWeight; UPROPERTY() float ClothGeometryScale;
	UPROPERTY() TSubclassOf<class UClothingSimulationFactory> ClothingSimulationFactory; UPROPERTY() float ClothMaxDistanceScale; UPROPERTY() float ClothVelocityScale; TArray<struct FConstraintInstance*> Constraints;
	int32 DeferredKinematicUpdateIndex; TArray<FBoneIndexType> FillComponentSpaceTransformsRequiredBones; UPROPERTY() float GlobalAnimRateScale; UPROPERTY() TEnumAsByte<EKinematicBonesUpdateToPhysics::Type> KinematicBonesUpdateType;
	UPROPERTY() FVector LineCheckBoundsScale; UPROPERTY() FOnAnimInitialized OnAnimInitialized; UPROPERTY() TSubclassOf<UAnimInstance> OverridePostProcessAnimBP;
	UPROPERTY() TEnumAsByte<EPhysicsTransformUpdateMode::Type> PhysicsTransformUpdateMode; UPROPERTY() TObjectPtr<UAnimInstance> PostProcessAnimInstance; int32 RagdollAggregateThreshold; TArray<FBoneIndexType> RequiredBones;
	UPROPERTY() FVector RootBoneTranslation; UPROPERTY() TArray<TObjectPtr<UAnimInstance>> SubInstances; FTransform TransformToRoot;
	UPROPERTY() UE_DEPRECATED(5.0, "AnimationBlueprint_DEPRECATED") TObjectPtr<class UAnimBlueprint> AnimationBlueprint_DEPRECATED;
	static void ComputeSkinnedPositions(USkeletalMeshComponent* Component, TArray<FVector3f>& OutPositions, TArray<FMatrix44f>& CachedRefToLocals, const FSkeletalMeshLODRenderData& Model, const FSkinWeightVertexBuffer& SkinWeightBuffer);
	static void ComputeSkinnedTangentBasis(USkeletalMeshComponent* Component, TArray<FVector3f>& OutTangenXYZ, TArray<FMatrix44f>& CachedRefToLocals, const FSkeletalMeshLODRenderData& Model, const FSkinWeightVertexBuffer& SkinWeightBuffer);
	static void ExcludeHiddenBones(const USkeletalMeshComponent* SkeletalMeshComponent, const USkeletalMesh* SkeletalMesh, TArray<FBoneIndexType>& OutRequiredBones); static const FName& GetAnimationModePropertyNameChecked();
	static void GetMirroringRequiredBones(const USkeletalMesh* SkeletalMesh, TArray<FBoneIndexType>& OutRequiredBones); static void GetRequiredVirtualBones(const USkeletalMesh* SkeletalMesh, TArray<FBoneIndexType>& OutRequiredBones);
	static void GetShadowShapeRequiredBones(const USkeletalMeshComponent* SkeletalMeshComponent, TArray<FBoneIndexType>& OutRequiredBones); static FName GetSkeletalMeshAssetPropertyNameChecked();
	static void GetSkinnedTangentBasis(USkeletalMeshComponent* Component, int32 VertexIndex, const FSkeletalMeshLODRenderData& Model, const FSkinWeightVertexBuffer& SkinWeightBuffer, TArray<FMatrix44f>& CachedRefToLocals, FVector3f& OutTangentX, FVector3f& OutTangentY, FVector3f& OutTangentZ);
	static FVector3f GetSkinnedVertexPosition(USkeletalMeshComponent* Component, int32 VertexIndex, const FSkeletalMeshLODRenderData& Model, const FSkinWeightVertexBuffer& SkinWeightBuffer);
	static FVector3f GetSkinnedVertexPosition(USkeletalMeshComponent* Component, int32 VertexIndex, const FSkeletalMeshLODRenderData& Model, const FSkinWeightVertexBuffer& SkinWeightBuffer, TArray<FMatrix44f>& CachedRefToLocals);
	UFUNCTION() void AccumulateAllBodiesBelowPhysicsBlendWeight(const FName& InBoneName, float AddPhysicsBlendWeight, bool bSkipCustomPhysicsType = false);
	UFUNCTION() void AddClothCollisionSource(USkeletalMeshComponent* InSourceComponent, UPhysicsAsset* InSourcePhysicsAsset); void AddClothingBounds(FBoxSphereBounds& InOutBounds, const FTransform& LocalToWorld) const;
	UFUNCTION() virtual void AddForceToAllBodiesBelow(FVector Force, FName BoneName = NAME_None, bool bAccelChange = false, bool bIncludeSelf = true);
	UFUNCTION() virtual void AddImpulseToAllBodiesBelow(FVector Impulse, FName BoneName = NAME_None, bool bVelChange = false, bool bIncludeSelf = true); UFUNCTION() void AllowAnimCurveEvaluation(FName NameOfCurve, bool bAllow);
	void AllowQueuedAnimEventsNextDispatch(); void ApplyAnimationCurvesToComponent(const TMap<FName, float>* InMaterialParameterCurves, const TMap<FName, float>* InAnimationMorphCurves);
	void ApplyDeltaToAllPhysicsTransforms(const FVector& DeltaLocation, const FQuat& DeltaRotation); void ApplyEditedComponentSpaceTransforms(); UFUNCTION() void BindClothToLeaderPoseComponent();
	UE_DEPRECATED(5.1, "BindClothToMasterPoseComponent") void BindClothToMasterPoseComponent(); void BlendInPhysics(FTickFunction& ThisTickFunction); void BlendPhysicsBones(TArray<FBoneIndexType>& Bones);
	UFUNCTION() void BreakConstraint(FVector Impulse, FVector HitLocation, FName InBoneName); bool CanSimulateClothing() const; virtual void CheckClothTeleport(); virtual void ClearAnimNotifyErrors(UObject* InSourceNotify);
	void ClearAnimScriptInstance(); void ClearCachedAnimProperties(); UE_DEPRECATED(4.24, "ClearLayerOverlay") void ClearLayerOverlay(TSubclassOf<UAnimInstance> InClass); UFUNCTION() void ClearMorphTargets();
	virtual void CompleteParallelAnimationEvaluation(bool bDoPostAnimEvaluation); void CompleteParallelClothSimulation();
	void ComputeRequiredBones(TArray<FBoneIndexType>& OutRequiredBones, TArray<FBoneIndexType>& OutFillComponentSpaceTransformsRequiredBones, int32 LODIndex, bool bIgnorePhysicsAsset) const;
	void ConditionallyDispatchQueuedAnimEvents(); FRootMotionMovementParams ConsumeRootMotion(); FTransform ConvertLocalRootMotionToWorld(const FTransform& InTransform); void CreateBodySetup();
	void DebugDrawClothing(FPrimitiveDrawInterface* PDI); void DebugDrawClothingTexts(FCanvas* Canvas, const FSceneView* SceneView); UFUNCTION() FName FindConstraintBoneName(int32 ConstraintIndex);
	int32 FindConstraintIndex(FName ConstraintName); FConstraintInstance* FindConstraintInstance(FName ConName); int32 FindRootBodyIndex() const; UFUNCTION() void ForceClothNextUpdateTeleport();
	UFUNCTION() void ForceClothNextUpdateTeleportAndReset(); void ForEachAnimInstance(TFunctionRef<void(UAnimInstance*)> InFunction);
	int32 ForEachBodyBelow(FName BoneName, bool bIncludeSelf, bool bSkipCustomType, TFunctionRef<void(FBodyInstance*)> Func); UFUNCTION() bool GetAllowClothActors() const; UFUNCTION() bool GetAllowedAnimCurveEvaluate() const;
	UFUNCTION() bool GetAllowRigidBodyAnimNode() const; const FBlendedHeapCurve& GetAnimationCurves() const; UFUNCTION() EAnimationMode::Type GetAnimationMode() const; UFUNCTION() UClass* GetAnimClass();
	const FBlendedHeapCurve& GetAnimCurves() const; UFUNCTION() UAnimInstance* GetAnimInstance() const; UFUNCTION() FVector GetBoneLinearVelocity(const FName& InBoneName);
	UFUNCTION() float GetBoneMass(FName BoneName = NAME_None, bool bScaleMass = true) const; TArray<FTransform> GetBoneSpaceTransforms(); TArrayView<const FTransform> GetBoneSpaceTransformsView();
	const TArray<FTransform>& GetCachedComponentSpaceTransforms() const; FVector GetClosestCollidingRigidBodyLocation(const FVector& TestLocation) const;
	bool GetClosestPointOnPhysicsAsset(const FVector& WorldPosition, FClosestPointOnPhysicsAsset& ClosestPointOnPhysicsAsset, bool bApproximate) const; const TArray<FClothCollisionSource>& GetClothCollisionSources() const;
	IClothingSimulation* GetClothingSimulation(); const IClothingSimulation* GetClothingSimulation() const; IClothingSimulationContext* GetClothingSimulationContext();
	const IClothingSimulationContext* GetClothingSimulationContext() const; UFUNCTION() UClothingSimulationInteractor* GetClothingSimulationInteractor(const FName ClothingAssetName) const;
	UFUNCTION() float GetClothMaxDistanceScale() const; bool GetClothSimulatedPosition_GameThread(const FGuid& AssetGuid, int32 VertexIndex, FVector& OutSimulPos) const;
	UFUNCTION() FConstraintInstanceAccessor GetConstraintByName(FName ConstraintName, bool bIncludesTerminated); FConstraintInstance* GetConstraintInstanceByIndex(uint32 Index);
	bool GetConstraintProfilePropertiesOrDefault(FConstraintProfileProperties& OutProperties, FName JointName, FName ProfileName);
	UFUNCTION() void GetConstraints(bool bIncludesTerminated, TArray<FConstraintInstanceAccessor>& OutConstraints);
	UFUNCTION() void GetConstraintsFromBody(FName BodyName, bool bParentConstraints, bool bChildConstraints, bool bIncludesTerminated, TArray<FConstraintInstanceAccessor>& OutConstraints);
	UFUNCTION() void GetCurrentJointAngles(FName InBoneName, float& Swing1Angle, float& TwistAngle, float& Swing2Angle); UFUNCTION() bool GetCurveValue(FName CurveName, float DefaultValue, float& Value) const;
	UFUNCTION() TSoftObjectPtr<UObject> GetDefaultAnimatingRig() const; UFUNCTION() TSoftObjectPtr<UObject> GetDefaultAnimatingRigOverride() const; UFUNCTION() bool GetDisableAnimCurves() const;
	UFUNCTION() bool GetDisablePostProcessBlueprint() const; const TArray<FName>& GetDisallowedAnimCurvesEvaluation() const; const FBlendedHeapCurve& GetEditableAnimationCurves() const; FBlendedHeapCurve& GetEditableAnimationCurves();
	UE_DEPRECATED(4.24, "GetLayerSubInstanceByClass") UAnimInstance* GetLayerSubInstanceByClass(TSubclassOf<UAnimInstance> InClass) const;
	UE_DEPRECATED(4.24, "GetLayerSubInstanceByGroup") UAnimInstance* GetLayerSubInstanceByGroup(FName InGroup) const; UFUNCTION() UAnimInstance* GetLinkedAnimGraphInstanceByTag(FName InTag) const;
	UFUNCTION() UE_DEPRECATED(4.24, "GetLinkedAnimGraphInstancesByTag") void GetLinkedAnimGraphInstancesByTag(FName InTag, TArray<UAnimInstance*>& OutLinkedInstances) const; const TArray<UAnimInstance*>& GetLinkedAnimInstances() const;
	UFUNCTION() UAnimInstance* GetLinkedAnimLayerInstanceByClass(TSubclassOf<UAnimInstance> InClass) const; UFUNCTION() UAnimInstance* GetLinkedAnimLayerInstanceByGroup(FName InGroup) const;
	UFUNCTION() float GetMorphTarget(FName MorphTargetName) const; const TMap<FName, float>& GetMorphTargetCurves() const; UFUNCTION() float GetPlayRate() const; UFUNCTION() float GetPosition() const;
	TSubclassOf<UAnimInstance> GetPostProcessAnimBPClassToBeUsed() const; UFUNCTION() UAnimInstance* GetPostProcessInstance() const; TSharedPtr<struct FBoneContainer> GetSharedRequiredBones();
	UAnimSingleNodeInstance* GetSingleNodeInstance() const; UFUNCTION() FVector GetSkeletalCenterOfMass() const; UFUNCTION() USkeletalMesh* GetSkeletalMeshAsset() const;
	UE_DEPRECATED(4.24, "GetSubInstanceByName") UAnimInstance* GetSubInstanceByName(FName InTag) const; UE_DEPRECATED(4.24, "GetSubInstanceByTag") UAnimInstance* GetSubInstanceByTag(FName InTag) const;
	UE_DEPRECATED(4.24, "GetSubInstancesByTag") void GetSubInstancesByTag(FName InTag, TArray<UAnimInstance*>& OutSubInstances) const; UFUNCTION() float GetTeleportDistanceThreshold() const;
	UFUNCTION() float GetTeleportRotationThreshold() const; float GetTotalMassBelowBone(FName InBoneName); bool GetUpdateAnimationInEditor() const; bool GetUpdateClothInEditor() const;
	bool HandleExistingParallelEvaluationTask(bool bBlockOnTask, bool bPerformPostAnimEvaluation); UFUNCTION() bool HasValidAnimationInstance() const; virtual void InitAnim(bool bForceReinit);
	void InitArticulated(FPhysScene* PhysScene); void InitCollisionRelationships(); bool InitializeAnimScriptInstance(bool bForceReinit = true, bool bInDeferRootNodeInitialization = false); void InitSkelControls();
	bool IsAnimBlueprintInstanced() const; UFUNCTION() bool IsBodyGravityEnabled(FName BoneName); bool IsClothBoundToLeaderComponent() const; bool IsClothBoundToMasterComponent() const;
	UFUNCTION() bool IsClothingSimulationSuspended() const; UFUNCTION() bool IsPlaying() const; bool IsPostEvaluatingAnimation() const; bool IsRunningParallelEvaluation() const; virtual bool IsWindEnabled() const;
	UFUNCTION() bool K2_GetClosestPointOnPhysicsAsset(const FVector& WorldPosition, FVector& ClosestWorldPosition, FVector& Normal, FName& BoneName, float& Distance) const; virtual void K2_SetAnimInstanceClass(UClass* NewClass);
	UFUNCTION() void LinkAnimClassLayers(TSubclassOf<UAnimInstance> InClass); UFUNCTION() void LinkAnimGraphByTag(FName InTag, TSubclassOf<UAnimInstance> InClass);
	UFUNCTION() void OverrideAnimationData(UAnimationAsset* InAnimToPlay, bool bIsLooping = true, bool bIsPlaying = true, float Position = 0.f, float PlayRate = 1.f); void ParallelAnimationEvaluation();
	void PerformAnimationEvaluation(const USkeletalMesh* InSkeletalMesh, UAnimInstance* InAnimInstance, TArray<FTransform>& OutSpaceBases, TArray<FTransform>& OutBoneSpaceTransforms, FVector& OutRootBoneTranslation, FBlendedHeapCurve& OutCurve);
	UFUNCTION() void Play(bool bLooping); UFUNCTION() void PlayAnimation(UAnimationAsset* NewAnimToPlay, bool bLooping); bool PoseTickedThisFrame() const; void PostAnimEvaluation(FAnimationEvaluationContext& EvaluationContext);
	void RecalcRequiredBones(int32 LODIndex); void RecalcRequiredCurves(); UFUNCTION() void RecreateClothingActors(); void RefreshSkeletalMeshAsset(); void RegisterClothTick(bool bRegister);
	virtual void RegisterEndPhysicsTick(bool bRegister); FDelegateHandle RegisterOnLODRequiredBonesUpdate(const FOnLODRequiredBonesUpdate& Delegate); void ReleaseAllClothingResources(); void RemoveAllClothingActors();
	void RemoveClothCollisionSource(USkeletalMeshComponent* InSourceComponent); UFUNCTION() void RemoveClothCollisionSource(USkeletalMeshComponent* InSourceComponent, UPhysicsAsset* InSourcePhysicsAsset);
	UFUNCTION() void RemoveClothCollisionSources(USkeletalMeshComponent* InSourceComponent); virtual void ReportAnimNotifyError(const FText& Error, UObject* InSourceNotify); UFUNCTION() void ResetAllBodiesSimulatePhysics();
	UFUNCTION() void ResetAllowedAnimCurveEvaluation(); UFUNCTION() void ResetAnimInstanceDynamics(ETeleportType InTeleportType = ETeleportType::ResetPhysics); UFUNCTION() void ResetClothCollisionSources();
	UFUNCTION() void ResetClothTeleportMode(); void ResetRootBodyIndex(); UFUNCTION() void ResumeClothingSimulation();
	UFUNCTION() void SetAllBodiesBelowLinearVelocity(const FName& InBoneName, const FVector& LinearVelocity, bool bIncludeSelf = true);
	UFUNCTION() void SetAllBodiesBelowPhysicsBlendWeight(const FName& InBoneName, float PhysicsBlendWeight, bool bSkipCustomPhysicsType = false, bool bIncludeSelf = true);
	UFUNCTION() void SetAllBodiesBelowPhysicsDisabled(const FName& InBoneName, bool bDisabled, bool bIncludeSelf = true);
	UFUNCTION() void SetAllBodiesBelowSimulatePhysics(const FName& InBoneName, bool bNewSimulate, bool bIncludeSelf = true); void SetAllBodiesCollisionObjectType(ECollisionChannel NewChannel);
	void SetAllBodiesNotifyRigidBodyCollision(bool bNewNotifyRigidBodyCollision); UFUNCTION() void SetAllBodiesPhysicsBlendWeight(float PhysicsBlendWeight, bool bSkipCustomPhysicsType = false);
	UFUNCTION() void SetAllBodiesSimulatePhysics(bool bNewSimulate); UFUNCTION() void SetAllMotorsAngularDriveParams(float InSpring, float InDamping, float InForceLimit, bool bSkipCustomPhysicsType = false);
	UFUNCTION() void SetAllMotorsAngularPositionDrive(bool bEnableSwingDrive, bool bEnableTwistDrive, bool bSkipCustomPhysicsType = false);
	UFUNCTION() void SetAllMotorsAngularVelocityDrive(bool bEnableSwingDrive, bool bEnableTwistDrive, bool bSkipCustomPhysicsType = false); UFUNCTION() void SetAllowAnimCurveEvaluation(bool bInAllow);
	UFUNCTION() void SetAllowClothActors(bool bInAllow); UFUNCTION() void SetAllowedAnimCurvesEvaluation(const TArray<FName>& List, bool bAllow); UFUNCTION() void SetAllowRigidBodyAnimNode(bool bInAllow, bool bReinitAnim = true);
	UFUNCTION() void SetAngularLimits(FName InBoneName, float Swing1LimitAngle, float TwistLimitAngle, float Swing2LimitAngle); UFUNCTION() void SetAnimation(UAnimationAsset* NewAnimToPlay);
	UFUNCTION() void SetAnimationMode(EAnimationMode::Type InAnimationMode, bool bForceInitAnimScriptInstance = true); virtual void SetAnimClass(UClass* NewClass); UFUNCTION() virtual void SetAnimInstanceClass(UClass* NewClass);
	UFUNCTION() virtual void SetBodyNotifyRigidBodyCollision(bool bNewNotifyRigidBodyCollision, FName BoneName = NAME_None); UFUNCTION() void SetBodySimulatePhysics(const FName& InBoneName, bool bSimulate);
	UFUNCTION() void SetClothMaxDistanceScale(float Scale); UFUNCTION() void SetConstraintProfile(FName JointName, FName ProfileName, bool bDefaultIfNotFound = false);
	UFUNCTION() void SetConstraintProfileForAll(FName ProfileName, bool bDefaultIfNotFound = false); UFUNCTION() void SetDefaultAnimatingRigOverride(TSoftObjectPtr<UObject> InAnimatingRig);
	UFUNCTION() void SetDisableAnimCurves(bool bInDisableAnimCurves); UFUNCTION() void SetDisablePostProcessBlueprint(bool bInDisablePostProcess); UFUNCTION() void SetEnableAnimation(bool bNewEnableAnimation);
	UFUNCTION() void SetEnableBodyGravity(bool bEnableGravity, FName BoneName); UFUNCTION() void SetEnableGravityOnAllBodiesBelow(bool bEnableGravity, FName BoneName, bool bIncludeSelf = true);
	UFUNCTION() void SetEnablePerPolyCollision(bool bInEnablePerPolyCollision); UFUNCTION() void SetEnablePhysicsBlending(bool bNewBlendPhysics); void SetForceRefPose(bool bNewForceRefPose);
	UE_DEPRECATED(4.24, "SetLayerOverlay") void SetLayerOverlay(TSubclassOf<UAnimInstance> InClass); UFUNCTION() void SetMorphTarget(FName MorphTargetName, float Value, bool bRemoveZeroWeight = true);
	void SetNamedMotorsAngularPositionDrive(bool bEnableSwingDrive, bool bEnableTwistDrive, const TArray<FName>& BoneNames, bool bSetOtherBodiesToComplement = false);
	void SetNamedMotorsAngularVelocityDrive(bool bEnableSwingDrive, bool bEnableTwistDrive, const TArray<FName>& BoneNames, bool bSetOtherBodiesToComplement = false);
	UFUNCTION() virtual void SetNotifyRigidBodyCollisionBelow(bool bNewNotifyRigidBodyCollision, FName BoneName = NAME_None, bool bIncludeSelf = true);
	UFUNCTION() void SetOverridePostProcessAnimBP(TSubclassOf<UAnimInstance> InPostProcessAnimBlueprint, bool ReinitAnimInstances = true); UFUNCTION() void SetPhysicsBlendWeight(float PhysicsBlendWeight);
	UFUNCTION() void SetPlayRate(float Rate); UFUNCTION() void SetPosition(float InPos, bool bFireNotifies = true); void SetRootBodyIndex(int32 InBodyIndex); UFUNCTION() void SetSkeletalMeshAsset(USkeletalMesh* NewMesh);
	void SetSkeletalMeshWithoutResettingAnimation(USkeletalMesh* NewMesh); UE_DEPRECATED(4.24, "SetSubInstanceClassByTag") void SetSubInstanceClassByTag(FName InTag, TSubclassOf<UAnimInstance> InClass);
	UFUNCTION() void SetTeleportDistanceThreshold(float Threshold); UFUNCTION() void SetTeleportRotationThreshold(float Threshold); UFUNCTION() void SetUpdateAnimationInEditor(const bool NewUpdateState);
	UFUNCTION() void SetUpdateClothInEditor(const bool NewUpdateState); bool ShouldEvaluatePostProcessAnimBP() const; bool ShouldEvaluatePostProcessInstance() const; bool ShouldOnlyTickMontages(const float DeltaTime) const;
	bool ShouldOnlyTickMontagesAndRefreshBones(const float DeltaTime) const; bool ShouldPostUpdatePostProcessInstance() const; bool ShouldTickAnimation() const; bool ShouldUpdatePostProcessInstance() const;
	virtual void SkelMeshCompOnParticleSystemFinished(UParticleSystemComponent* PSC); UFUNCTION() void SnapshotPose(FPoseSnapshot& Snapshot); UFUNCTION() void Stop(); UFUNCTION() void SuspendClothingSimulation();
	void TermArticulated(); UFUNCTION() void TermBodiesBelow(FName ParentBoneName); void TermCollisionRelationships(); void TickAnimation(float DeltaTime, bool bNeedsValidRootMotion);
	void TickAnimInstances(float DeltaTime, bool bNeedsValidRootMotion); void TickClothing(float DeltaTime, FTickFunction& ThisTickFunction); UFUNCTION() void ToggleDisablePostProcessBlueprint();
	UFUNCTION() void UnbindClothFromLeaderPoseComponent(bool bRestoreSimulationSpace = true); UE_DEPRECATED(5.1, "UnbindClothFromMasterPoseComponent") void UnbindClothFromMasterPoseComponent(bool bRestoreSimulationSpace = true);
	UFUNCTION() void UnlinkAnimClassLayers(TSubclassOf<UAnimInstance> InClass); void UnregisterOnLODRequiredBonesUpdate(const FDelegateHandle& DelegateHandle);
	void UnregisterOnPhysicsCreatedDelegate(const FDelegateHandle& DelegateHandle); void UnregisterOnSkeletalMeshPropertyChanged(FDelegateHandle Handle); void UnregisterOnSkeletalMeshUnregistered(FDelegateHandle Handle);
	void UnregisterOnTeleportDelegate(const FDelegateHandle& DelegateHandle); void UpdateBoneBodyMapping(); void UpdateClothCollision(); void UpdateClothStateAndSimulate(float DeltaTime, FTickFunction& ThisTickFunction);
	void UpdateClothTransform(); void UpdateClothTransform(ETeleportType TeleportType); void UpdateHasValidBodies(); void UpdateMeshForBrokenConstraints(); void UpdatePoseWatches(); void UpdateRBJointMotors();
	void UpdateRigidBodyScaling(ETeleportType TeleportType); void ValidateAnimation(); void WaitForExistingParallelClothSimulation_GameThread(); virtual bool AllocateTransformData(); virtual void ClearRefPoseOverride();
	virtual void DeallocateTransformData(); virtual void FinalizeBoneTransform(); virtual void HideBone(int32 BoneIndex, EPhysBodyOp PhysBodyOption); virtual bool IsPlayingNetworkedRootMotionMontage() const;
	virtual bool IsPlayingRootMotion() const; virtual bool IsPlayingRootMotionFromEverything() const; virtual void RefreshBoneTransforms(FActorComponentTickFunction* TickFunction = nullptr);
	virtual FDelegateHandle RegisterOnBoneTransformsFinalizedDelegate(const FOnBoneTransformsFinalizedMultiCast::FDelegate& Delegate); virtual void SetPhysicsAsset(UPhysicsAsset* NewPhysicsAsset, bool bForceReInit = false);
	virtual void SetPredictedLODLevel(int32 InPredictedLODLevel); virtual void SetRefPoseOverride(const TArray<FTransform>& NewRefPoseTransforms); virtual void SetSkeletalMesh(USkeletalMesh* NewMesh, bool bReinitPose = true);
	virtual void SetSkinnedAssetAndUpdate(USkinnedAsset* InSkinnedAsset, bool bReinitPose = true); virtual bool ShouldTickPose() const; virtual bool ShouldUpdateTransform(bool bLODHasChanged) const;
	virtual void TickPose(float DeltaTime, bool bNeedsValidRootMotion); virtual void UnHideBone(int32 BoneIndex); virtual void UnregisterOnBoneTransformsFinalizedDelegate(const FDelegateHandle&); virtual void UpdateFollowerComponent();
	virtual bool UpdateLODStatus(); UE_DEPRECATED(5.1, "UpdateSlaveComponent") virtual void UpdateSlaveComponent(); virtual void UpdateVisualizeLODString(FString& DebugString);
	virtual void AddRadialForce(FVector Origin, float Radius, float Strength, ERadialImpulseFalloff Falloff, bool bAccelChange = false);
	virtual void AddRadialImpulse(FVector Origin, float Radius, float Strength, ERadialImpulseFalloff Falloff, bool bVelChange = false); virtual float CalculateMass(FName BoneName = NAME_None); virtual bool CanEditSimulatePhysics();
	virtual bool ComponentIsTouchingSelectionBox(const FBox& InSelBBox, const bool bConsiderOnlyBSP, const bool bMustEncompassEntireComponent) const;
	virtual FBodyInstance* GetBodyInstance(FName BoneName = NAME_None, bool bGetWelded = true, int32 Index = INDEX_NONE) const; virtual UBodySetup* GetBodySetup(); virtual float GetMass() const;
	virtual bool GetSquaredDistanceToCollision(const FVector& Point, float& OutSquaredDistance, FVector& OutClosestPointOnCollision) const;
	virtual void GetWeldedBodies(TArray<FBodyInstance*>& OutWeldedBodies, TArray<FName>& OutLabels, bool bIncludingAutoWeld); virtual bool IsAnyRigidBodyAwake(); virtual bool IsGravityEnabled() const;
	virtual bool IsShown(const FEngineShowFlags& ShowFlags) const; virtual bool LineTraceComponent(FHitResult& OutHit, const FVector Start, const FVector End, const FCollisionQueryParams& Params);
	virtual void OnComponentCollisionSettingsChanged(bool bUpdateOverlaps); virtual bool OverlapComponent(const FVector& Pos, const FQuat& Rot, const FCollisionShape& CollisionShape) const; virtual void PutAllRigidBodiesToSleep();
	virtual void SendRenderDebugPhysics(FPrimitiveSceneProxy* OverrideSceneProxy); virtual void SetAllMassScale(float InMassScale);
	virtual void SetAllPhysicsAngularVelocityInRadians(FVector const& NewAngVel, bool bAddToCurrent = false); virtual void SetAllPhysicsLinearVelocity(FVector NewVel, bool bAddToCurrent = false);
	virtual void SetAllPhysicsPosition(FVector NewPos); virtual void SetAllPhysicsRotation(const FQuat& NewRot); virtual void SetAllPhysicsRotation(FRotator NewRot); virtual void SetAllUseCCD(bool InUseCCD);
	virtual void SetCollisionObjectType(ECollisionChannel Channel); virtual void SetEnableGravity(bool bGravityEnabled); virtual void SetNotifyRigidBodyCollision(bool bNewNotifyRigidBodyCollision);
	virtual void SetPhysMaterialOverride(UPhysicalMaterial* NewPhysMaterial); virtual void SetSimulatePhysics(bool bSimulate);
	virtual bool SweepComponent(FHitResult& OutHit, const FVector Start, const FVector End, const FQuat& ShapRotation, const FCollisionShape& CollisionShape, bool bTraceComplex); virtual void UpdateCollisionProfile();
	virtual void UpdatePhysicsToRBChannels(); virtual void WakeAllRigidBodies(); virtual FBoxSphereBounds CalcBounds(const FTransform& LocalToWorld) const; virtual const bool CanHaveStaticMobility() const;
	virtual bool IsAnySimulatingPhysics() const; virtual bool IsSimulatingPhysics(FName BoneName = NAME_None) const; virtual void OnUpdateTransform(EUpdateTransformFlags UpdateTransformFlags, ETeleportType Teleport);
	virtual bool UpdateOverlapsImpl(const TOverlapArrayView* NewPendingOverlaps, bool bDoNotifies, const TOverlapArrayView* OverlapsAtEndLocation); virtual void BeginPlay(); virtual bool HasValidPhysicsState() const;
	virtual void InitializeComponent(); virtual void OnComponentDestroyed(bool bDestroyingHierarchy); virtual void OnPreEndOfFrameSync(); virtual bool RequiresPreEndOfFrameSync() const;
	virtual void SetComponentTickEnabled(bool bEnabled); virtual void TickComponent(float DeltaTime, enum ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction);
	virtual bool DoCustomNavigableGeometryExport(FNavigableGeometryExport& GeomExport) const;
protected:
	UPROPERTY() uint8 bAllowAnimCurveEvaluation:1; uint8 bBindClothToLeaderComponent:1; UPROPERTY() uint8 bDisablePostProcessBlueprint:1; UPROPERTY() uint8 bDisableRigidBodyAnimNode:1; UPROPERTY() bool bFilteredAnimCurvesIsAllowList;
	UPROPERTY() uint8 bNeedsQueuedAnimEventsDispatched:1; uint8 bPendingClothCollisionUpdate:1; uint8 bPendingClothTransformUpdate:1; uint8 bPostEvaluatingAnimation:1; UPROPERTY() TArray<FTransform> CachedBoneSpaceTransforms;
	UPROPERTY() TArray<FTransform> CachedComponentSpaceTransforms; UPROPERTY() uint16 CachedMeshCurveMetaDataVersion; TArray<FClothCollisionSource> ClothCollisionSources; float ClothTeleportCosineThresholdInRad;
	float ClothTeleportDistThresholdSquared; UPROPERTY() TSoftObjectPtr<UObject> DefaultAnimatingRigOverride; UPROPERTY() TArray<FName> FilteredAnimCurves; UPROPERTY() uint32 LastPoseTickFrame;
	UPROPERTY() TArray<TObjectPtr<UAnimInstance>> LinkedInstances; UPROPERTY() TMap<FName, float> MorphTargetCurves; FOnSkelMeshTeleportedMultiCast OnSkelMeshPhysicsTeleported; FGraphEventRef ParallelAnimationEvaluationTask;
	FGraphEventRef ParallelBlendPhysicsCompletionTask; FGraphEventRef ParallelClothTask; ETeleportType PendingTeleportType; FMatrix PrevRootBoneMatrix; FVector3f PrevRootRigidBodyScale;
	TSharedPtr<struct FBoneContainer> SharedRequiredBones; UPROPERTY() TObjectPtr<USkeletalMesh> SkeletalMeshAsset; UPROPERTY() float TeleportDistanceThreshold; UPROPERTY() float TeleportRotationThreshold;
	FRootMotionMovementParams ConsumeRootMotion_Internal(float InAlpha); void CopyChildrenClothCollisionsToParent(); void CopyClothCollisionSources(); void CopyClothCollisionsToChildren(); void DoInstancePostEvaluation();
	void DoInstancePreEvaluation(); bool NeedToSpawnAnimScriptInstance() const; bool NeedToSpawnPostPhysicsInstance(bool bForceReinit) const; virtual void OnSyncComponentToRBPhysics(); void ProcessClothCollisionWithEnvironment();
	virtual bool ShouldBlendPhysicsBones() const; virtual bool ShouldRunClothTick() const; virtual void DispatchParallelTickPose(FActorComponentTickFunction* TickFunction);
	virtual bool ComponentOverlapComponentImpl(UPrimitiveComponent* PrimComp, const FVector Pos, const FQuat& Rot, const FCollisionQueryParams& Params);
	virtual bool ComponentOverlapMultiImpl(TArray<struct FOverlapResult>& OutOverlaps, const UWorld* InWorld, const FVector& Pos, const FQuat& Rot, ECollisionChannel TestChannel, const FComponentQueryParams& Params, const FCollisionObjectQueryParams& ObjectQueryParams) const;
	virtual FTransform GetComponentTransformFromBodyInstance(FBodyInstance* UseBI);
	virtual bool MoveComponentImpl(const FVector& Delta, const FQuat& NewRotation, bool bSweep, FHitResult* Hit, EMoveComponentFlags MoveFlags, ETeleportType Teleport); virtual void OnCreatePhysicsState();
	virtual void OnDestroyPhysicsState(); virtual void OnRegister(); virtual void OnUnregister(); virtual void RegisterComponentTickFunctions(bool bRegister); virtual void SendRenderDynamicData_Concurrent();
	virtual bool ShouldCreatePhysicsState() const;
private:
	UPROPERTY() int32 PostProcessAnimBPLODThreshold;
};
