#pragma once
#include "CoreMinimal.h"
#include "Engine/NetSerialization.h"
#include "Engine/TimerHandle.h"
#include "Templates/SubclassOf.h"
#include "UObject/Class.h"
#include "UObject/Object.h"
#include "UObject/ObjectMacros.h"
#include "UObject/ScriptMacros.h"
#include "UObject/SoftObjectPtr.h"
class AActor; class UActorComponent; class UDecalComponent; class UPhysicalMaterial; class UPrimitiveComponent; struct FHitResult; struct FOverlapResult; enum EPhysicalSurface : int;

// ── Networking, input and world ──────────────────────────────────────────
enum ENetRole : int { ROLE_None, ROLE_SimulatedProxy, ROLE_AutonomousProxy, ROLE_Authority, ROLE_MAX };
enum ENetDormancy : int { DORM_Never, DORM_Awake, DORM_DormantAll, DORM_DormantPartial, DORM_Initial, DORM_MAX };
namespace EAutoReceiveInput { enum Type : int { Disabled, Player0, Player1, Player2, Player3, Player4, Player5, Player6, Player7 }; }
enum class EAutoPossessAI : uint8 { Disabled, PlacedInWorld, Spawned, PlacedInWorldOrSpawned };
enum class EPhysicsReplicationMode : uint8 { Default, PredictiveInterpolation, Resimulation };
enum class ENetworkSmoothingMode : uint8 { Disabled, Linear, Exponential };
enum class ESpawnActorCollisionHandlingMethod : uint8 { Undefined, AlwaysSpawn, AdjustIfPossibleButAlwaysSpawn, AdjustIfPossibleButDontSpawnIfColliding, DontSpawnIfColliding };
namespace EEndPlayReason { enum Type : int { Destroyed, LevelTransition, EndPlayInEditor, RemovedFromWorld, Quit }; }
namespace EWorldType { enum Type { None, Game, Editor, PIE, EditorPreview, GamePreview, GameRPC, Inactive }; }
const TCHAR* LexToString(const EWorldType::Type Value);
enum class EFlushLevelStreamingType : uint8 { None, Full, Visibility };
enum EAspectRatioAxisConstraint : int { AspectRatio_MaintainYFOV, AspectRatio_MaintainXFOV, AspectRatio_MajorAxisFOV, AspectRatio_MAX };
enum EMovementMode : int { MOVE_None, MOVE_Walking, MOVE_NavWalking, MOVE_Falling, MOVE_Swimming, MOVE_Flying, MOVE_Custom, MOVE_MAX };
enum ETimelineSigType : int { ETS_EventSignature, ETS_FloatSignature, ETS_VectorSignature, ETS_LinearColorSignature, ETS_InvalidSignature, ETS_MAX };

// ── Transforms and attachment ────────────────────────────────────────────
namespace EComponentMobility { enum Type : int { Static, Stationary, Movable }; }
namespace EBrowseReturnVal { enum Type : int { Success, Failure, Pending }; }
enum class EPackageAutoSaveType : uint8 { None = 0, Transient = 1 << 0, Persistent = 1 << 1, Any = Transient | Persistent };
namespace EComponentSocketType { enum Type : int { Invalid, Bone, Socket }; }
enum class ETeleportType : uint8 { None, TeleportPhysics, ResetPhysics };
ETeleportType TeleportFlagToEnum(bool bTeleport); bool TeleportEnumToFlag(ETeleportType Teleport);
namespace EAttachLocation { enum Type : int { KeepRelativeOffset, KeepWorldPosition, SnapToTarget, SnapToTargetIncludingScale }; }
enum class EAttachmentRule : uint8 { KeepRelative, KeepWorld, SnapToTarget };
enum class EDetachmentRule : uint8 { KeepRelative, KeepWorld };
struct FAttachmentTransformRules
{
	static FAttachmentTransformRules KeepRelativeTransform; static FAttachmentTransformRules KeepWorldTransform; static FAttachmentTransformRules SnapToTargetNotIncludingScale; static FAttachmentTransformRules SnapToTargetIncludingScale;
	FAttachmentTransformRules(EAttachmentRule InRule, bool bInWeldSimulatedBodies); FAttachmentTransformRules(EAttachmentRule InLocationRule, EAttachmentRule InRotationRule, EAttachmentRule InScaleRule, bool bInWeldSimulatedBodies);
	EAttachmentRule LocationRule; EAttachmentRule RotationRule; EAttachmentRule ScaleRule; bool bWeldSimulatedBodies;
};
struct FDetachmentTransformRules
{
	static FDetachmentTransformRules KeepRelativeTransform; static FDetachmentTransformRules KeepWorldTransform;
	FDetachmentTransformRules(EDetachmentRule InRule, bool bInCallModify); FDetachmentTransformRules(EDetachmentRule InLocationRule, EDetachmentRule InRotationRule, EDetachmentRule InScaleRule, bool bInCallModify); FDetachmentTransformRules(const FAttachmentTransformRules& AttachmentRules, bool bInCallModify);
	EDetachmentRule LocationRule; EDetachmentRule RotationRule; EDetachmentRule ScaleRule; bool bCallModify;
};
struct FRotationConversionCache { FRotationConversionCache(); FRotationConversionCache& operator=(const FRotationConversionCache& Other); FQuat RotatorToQuat(const FRotator& InRotator) const; FQuat RotatorToQuat_ReadOnly(const FRotator& InRotator) const; FRotator QuatToRotator(const FQuat& InQuat) const; FRotator QuatToRotator_ReadOnly(const FQuat& InQuat) const; FRotator NormalizedQuatToRotator(const FQuat& InNormalizedQuat) const; FRotator NormalizedQuatToRotator_ReadOnly(const FQuat& InNormalizedQuat) const; FRotator GetCachedRotator() const; FQuat GetCachedQuat() const; };

// ── Collision ────────────────────────────────────────────────────────────
enum ECollisionChannel : int { ECC_WorldStatic, ECC_WorldDynamic, ECC_Pawn, ECC_Visibility, ECC_Camera, ECC_PhysicsBody, ECC_Vehicle, ECC_Destructible, ECC_EngineTraceChannel1, ECC_EngineTraceChannel2, ECC_EngineTraceChannel3, ECC_EngineTraceChannel4, ECC_EngineTraceChannel5, ECC_EngineTraceChannel6, ECC_GameTraceChannel1, ECC_GameTraceChannel2, ECC_GameTraceChannel3, ECC_GameTraceChannel4, ECC_GameTraceChannel5, ECC_GameTraceChannel6, ECC_GameTraceChannel7, ECC_GameTraceChannel8, ECC_GameTraceChannel9, ECC_GameTraceChannel10, ECC_GameTraceChannel11, ECC_GameTraceChannel12, ECC_GameTraceChannel13, ECC_GameTraceChannel14, ECC_GameTraceChannel15, ECC_GameTraceChannel16, ECC_GameTraceChannel17, ECC_GameTraceChannel18, ECC_OverlapAll_Deprecated, ECC_MAX };
#define COLLISION_GIZMO ECC_EngineTraceChannel1
enum EOverlapFilterOption : int { OverlapFilter_All, OverlapFilter_DynamicOnly, OverlapFilter_StaticOnly };
enum EObjectTypeQuery : int { ObjectTypeQuery1, ObjectTypeQuery2, ObjectTypeQuery3, ObjectTypeQuery4, ObjectTypeQuery5, ObjectTypeQuery6, ObjectTypeQuery7, ObjectTypeQuery8, ObjectTypeQuery9, ObjectTypeQuery10, ObjectTypeQuery11, ObjectTypeQuery12, ObjectTypeQuery13, ObjectTypeQuery14, ObjectTypeQuery15, ObjectTypeQuery16, ObjectTypeQuery17, ObjectTypeQuery18, ObjectTypeQuery19, ObjectTypeQuery20, ObjectTypeQuery21, ObjectTypeQuery22, ObjectTypeQuery23, ObjectTypeQuery24, ObjectTypeQuery25, ObjectTypeQuery26, ObjectTypeQuery27, ObjectTypeQuery28, ObjectTypeQuery29, ObjectTypeQuery30, ObjectTypeQuery31, ObjectTypeQuery32, ObjectTypeQuery_MAX };
enum ETraceTypeQuery : int { TraceTypeQuery1, TraceTypeQuery2, TraceTypeQuery3, TraceTypeQuery4, TraceTypeQuery5, TraceTypeQuery6, TraceTypeQuery7, TraceTypeQuery8, TraceTypeQuery9, TraceTypeQuery10, TraceTypeQuery11, TraceTypeQuery12, TraceTypeQuery13, TraceTypeQuery14, TraceTypeQuery15, TraceTypeQuery16, TraceTypeQuery17, TraceTypeQuery18, TraceTypeQuery19, TraceTypeQuery20, TraceTypeQuery21, TraceTypeQuery22, TraceTypeQuery23, TraceTypeQuery24, TraceTypeQuery25, TraceTypeQuery26, TraceTypeQuery27, TraceTypeQuery28, TraceTypeQuery29, TraceTypeQuery30, TraceTypeQuery31, TraceTypeQuery32, TraceTypeQuery_MAX };
enum ECollisionResponse : int { ECR_Ignore, ECR_Overlap, ECR_Block, ECR_MAX };
namespace ECollisionEnabled { enum Type : int { NoCollision, QueryOnly, PhysicsOnly, QueryAndPhysics, ProbeOnly, QueryAndProbe }; }
struct FCollisionEnabledMask { int8 Bits; FCollisionEnabledMask(int8 InBits); FCollisionEnabledMask(const FCollisionEnabledMask&); FCollisionEnabledMask(ECollisionEnabled::Type CollisionEnabled); operator int8() const; operator bool() const; FCollisionEnabledMask operator&(const ECollisionEnabled::Type Other) const; FCollisionEnabledMask operator&(const FCollisionEnabledMask Other) const; FCollisionEnabledMask operator|(const ECollisionEnabled::Type Other) const; FCollisionEnabledMask operator|(const FCollisionEnabledMask Other) const; };
bool CollisionEnabledHasPhysics(ECollisionEnabled::Type CollisionEnabled); bool CollisionEnabledHasQuery(ECollisionEnabled::Type CollisionEnabled); bool CollisionEnabledHasProbe(ECollisionEnabled::Type CollisionEnabled); ECollisionEnabled::Type CollisionEnabledIntersection(ECollisionEnabled::Type CollisionEnabledA, ECollisionEnabled::Type CollisionEnabledB);
struct FResponseChannel { UE_STUB_STRUCT(FResponseChannel) UPROPERTY() FName Channel; UPROPERTY() TEnumAsByte<enum ECollisionResponse> Response; FResponseChannel(); FResponseChannel(FName InChannel, ECollisionResponse InResponse); bool operator==(const FResponseChannel& Other) const; };
struct FCollisionResponseContainer
{
	UE_STUB_STRUCT(FCollisionResponseContainer)
	union { struct { uint8 WorldStatic; uint8 WorldDynamic; uint8 Pawn; uint8 Visibility; uint8 Camera; uint8 PhysicsBody; uint8 Vehicle; uint8 Destructible; uint8 EngineTraceChannel1; uint8 EngineTraceChannel2; uint8 EngineTraceChannel3; uint8 EngineTraceChannel4; uint8 EngineTraceChannel5; uint8 EngineTraceChannel6; uint8 GameTraceChannel1; uint8 GameTraceChannel2; uint8 GameTraceChannel3; uint8 GameTraceChannel4; uint8 GameTraceChannel5; uint8 GameTraceChannel6; uint8 GameTraceChannel7; uint8 GameTraceChannel8; uint8 GameTraceChannel9; uint8 GameTraceChannel10; uint8 GameTraceChannel11; uint8 GameTraceChannel12; uint8 GameTraceChannel13; uint8 GameTraceChannel14; uint8 GameTraceChannel15; uint8 GameTraceChannel16; uint8 GameTraceChannel17; uint8 GameTraceChannel18; }; uint8 EnumArray[32]; };
	FCollisionResponseContainer(); FCollisionResponseContainer(ECollisionResponse DefaultResponse); bool SetResponse(ECollisionChannel Channel, ECollisionResponse NewResponse); bool SetAllChannels(ECollisionResponse NewResponse); bool ReplaceChannels(ECollisionResponse OldResponse, ECollisionResponse NewResponse); ECollisionResponse GetResponse(ECollisionChannel Channel) const; void UpdateResponsesFromArray(TArray<FResponseChannel>& ChannelResponses); int32 FillArrayFromResponses(TArray<FResponseChannel>& ChannelResponses); static FCollisionResponseContainer CreateMinContainer(const FCollisionResponseContainer& A, const FCollisionResponseContainer& B); static const struct FCollisionResponseContainer& GetDefaultResponseContainer(); bool operator==(const FCollisionResponseContainer& Other) const; bool operator!=(const FCollisionResponseContainer& Other) const;
private:
	static FCollisionResponseContainer DefaultResponseContainer; friend class UCollisionProfile;
};
enum EWalkableSlopeBehavior : int { WalkableSlope_Default, WalkableSlope_Increase, WalkableSlope_Decrease, WalkableSlope_Unwalkable, WalkableSlope_Max };
struct FWalkableSlopeOverride
{
	UE_STUB_STRUCT(FWalkableSlopeOverride) UPROPERTY() TEnumAsByte<EWalkableSlopeBehavior> WalkableSlopeBehavior; UPROPERTY() float WalkableSlopeAngle;
	FWalkableSlopeOverride(); FWalkableSlopeOverride(EWalkableSlopeBehavior NewSlopeBehavior, float NewSlopeAngle); EWalkableSlopeBehavior GetWalkableSlopeBehavior() const; float GetWalkableSlopeAngle() const; void SetWalkableSlopeBehavior(EWalkableSlopeBehavior NewSlopeBehavior); void SetWalkableSlopeAngle(float NewSlopeAngle); float ModifyWalkableFloorZ(float InWalkableFloorZ) const;
private:
	mutable float CachedSlopeAngle; mutable float CachedSlopeCos;
};
struct FMTDResult { UE_STUB_STRUCT(FMTDResult) FVector Direction; float Distance; FMTDResult(); };
struct FRigidBodyContactInfo { UE_STUB_STRUCT(FRigidBodyContactInfo) UPROPERTY() FVector ContactPosition; UPROPERTY() FVector ContactNormal; UPROPERTY() float ContactPenetration; UPROPERTY() bool bContactProbe; UPROPERTY() TObjectPtr<class UPhysicalMaterial> PhysMaterial[2]; FRigidBodyContactInfo(); FRigidBodyContactInfo(const FVector& InContactPosition, const FVector& InContactNormal, float InPenetration, bool bInProbe, UPhysicalMaterial* InPhysMat0, UPhysicalMaterial* InPhysMat1); void SwapOrder(); };
struct FCollisionImpactData { UE_STUB_STRUCT(FCollisionImpactData) UPROPERTY() TArray<struct FRigidBodyContactInfo> ContactInfos; UPROPERTY() FVector TotalNormalImpulse; UPROPERTY() FVector TotalFrictionImpulse; UPROPERTY() bool bIsVelocityDeltaUnderThreshold; FCollisionImpactData(); void SwapContactOrders(); };
class UEngineTypes : public UObject { UE_STUB_CLASS(UEngineTypes, UObject) UEngineTypes(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get()); static ECollisionChannel ConvertToCollisionChannel(ETraceTypeQuery TraceType); static ECollisionChannel ConvertToCollisionChannel(EObjectTypeQuery ObjectType); static EObjectTypeQuery ConvertToObjectType(ECollisionChannel CollisionChannel); static ETraceTypeQuery ConvertToTraceType(ECollisionChannel CollisionChannel); };

// ── Component references ─────────────────────────────────────────────────
struct FConstrainComponentPropName { UE_STUB_STRUCT(FConstrainComponentPropName) UPROPERTY() FName ComponentName; };
struct FBaseComponentReference { UE_STUB_STRUCT(FBaseComponentReference) FBaseComponentReference(); UPROPERTY() FName ComponentProperty; UPROPERTY() FString PathToComponent; TWeakObjectPtr<class UActorComponent> OverrideComponent; class UActorComponent* ExtractComponent(AActor* SearchActor) const; bool operator==(const FBaseComponentReference& Other) const; };
struct FComponentReference : public FBaseComponentReference { UE_STUB_STRUCT(FComponentReference) FComponentReference(); UPROPERTY() TWeakObjectPtr<AActor> OtherActor; class UActorComponent* GetComponent(AActor* OwningActor) const; bool operator==(const FComponentReference& Other) const; };
struct FSoftComponentReference : public FBaseComponentReference { UE_STUB_STRUCT(FSoftComponentReference) FSoftComponentReference(); UPROPERTY() TSoftObjectPtr<AActor> OtherActor; class UActorComponent* GetComponent(AActor* OwningActor) const; bool operator==(const FSoftComponentReference& Other) const; };

// ── Rendering enums that live here ───────────────────────────────────────
enum ESceneDepthPriorityGroup : int { SDPG_World, SDPG_Foreground, SDPG_MAX };
enum EBlendMode : int { BLEND_Opaque, BLEND_Masked, BLEND_Translucent, BLEND_Additive, BLEND_Modulate, BLEND_AlphaComposite, BLEND_AlphaHoldout, BLEND_TranslucentColoredTransmittance, BLEND_MAX, BLEND_TranslucentGreyTransmittance = BLEND_Translucent, BLEND_ColoredTransmittanceOnly = BLEND_Modulate };
enum EMaterialShadingModel : int { MSM_Unlit, MSM_DefaultLit, MSM_Subsurface, MSM_PreintegratedSkin, MSM_ClearCoat, MSM_SubsurfaceProfile, MSM_TwoSidedFoliage, MSM_Hair, MSM_Cloth, MSM_Eye, MSM_SingleLayerWater, MSM_ThinTranslucent, MSM_Strata, MSM_NUM, MSM_FromMaterialExpression, MSM_MAX };
enum ESamplerSourceMode : int { SSM_FromTextureAsset, SSM_Wrap_WorldGroupSettings, SSM_Clamp_WorldGroupSettings, SSM_TerrainWeightmapGroupSettings };
enum ETranslucencyLightingMode : int { TLM_VolumetricNonDirectional, TLM_VolumetricDirectional, TLM_VolumetricPerVertexNonDirectional, TLM_VolumetricPerVertexDirectional, TLM_Surface, TLM_SurfacePerPixelLighting, TLM_MAX };
enum ERefractionMode : int { RM_IndexOfRefraction, RM_PixelNormalOffset, RM_2DOffset, RM_None, RM_IndexOfRefractionFromF0 };
enum ESceneCaptureSource : int { SCS_SceneColorHDR, SCS_SceneColorHDRNoAlpha, SCS_FinalColorLDR, SCS_SceneColorSceneDepth, SCS_SceneDepth, SCS_DeviceDepth, SCS_Normal, SCS_BaseColor, SCS_FinalColorHDR, SCS_FinalToneCurveHDR, SCS_MAX };
enum ESceneCaptureCompositeMode : int { SCCM_Overwrite, SCCM_Additive, SCCM_Composite };
namespace ETranslucentSortPolicy { enum Type : int { SortByDistance = 0, SortByProjectedZ = 1, SortAlongAxis = 2 }; }
enum EIndirectLightingCacheQuality : int { ILCQ_Off, ILCQ_Point, ILCQ_Volume };
enum class ELightmapType : uint8 { Default, ForceSurface, ForceVolumetric };
enum ELightingBuildQuality : int { Quality_Preview, Quality_Medium, Quality_High, Quality_Production, Quality_MAX };
struct FLightingChannels { UE_STUB_STRUCT(FLightingChannels) FLightingChannels(); UPROPERTY() uint8 bChannel0:1; UPROPERTY() uint8 bChannel1:1; UPROPERTY() uint8 bChannel2:1; };
struct FComponentSocketDescription { FName Name; TEnumAsByte<EComponentSocketType::Type> Type; FComponentSocketDescription(); FComponentSocketDescription(FName SocketName, EComponentSocketType::Type SocketType); };
struct FBasedPosition { UE_STUB_STRUCT(FBasedPosition) UPROPERTY() TObjectPtr<class AActor> Base; UPROPERTY() FVector Position; mutable FVector CachedBaseLocation; mutable FRotator CachedBaseRotation; mutable FVector CachedTransPosition; FBasedPosition(); explicit FBasedPosition(class AActor* InBase, const FVector& InPosition); FVector operator*() const; void Set(class AActor* InBase, const FVector& InPosition); void Clear(); };
struct FDepthFieldGlowInfo { UE_STUB_STRUCT(FDepthFieldGlowInfo) UPROPERTY() uint32 bEnableGlow:1; UPROPERTY() FLinearColor GlowColor; UPROPERTY() FVector2D GlowOuterRadius; UPROPERTY() FVector2D GlowInnerRadius; FDepthFieldGlowInfo(); bool operator==(const FDepthFieldGlowInfo& Other) const; bool operator!=(const FDepthFieldGlowInfo& Other) const; };
struct FFontRenderInfo { UE_STUB_STRUCT(FFontRenderInfo) UPROPERTY() uint32 bClipText:1; UPROPERTY() uint32 bEnableShadow:1; UPROPERTY() FDepthFieldGlowInfo GlowInfo; FFontRenderInfo(); };
struct FCanvasUVTri { UE_STUB_STRUCT(FCanvasUVTri) UPROPERTY() FVector2D V0_Pos; UPROPERTY() FVector2D V0_UV; UPROPERTY() FLinearColor V0_Color; UPROPERTY() FVector2D V1_Pos; UPROPERTY() FVector2D V1_UV; UPROPERTY() FLinearColor V1_Color; UPROPERTY() FVector2D V2_Pos; UPROPERTY() FVector2D V2_UV; UPROPERTY() FLinearColor V2_Color; FCanvasUVTri(); };
struct FReplicationFlags { union { struct { uint32 bNetOwner:1; uint32 bNetInitial:1; uint32 bNetSimulated:1; uint32 bRepPhysics:1; uint32 bReplay:1; uint32 bIgnoreRPCs:1; uint32 bSkipRoleSwap:1; uint32 bRolesOnly:1; uint32 bSerializePropertyNames:1; uint32 bClientReplay:1; uint32 bUseCustomSubobjectReplication:1; }; uint32 Value; }; FReplicationFlags(); };
