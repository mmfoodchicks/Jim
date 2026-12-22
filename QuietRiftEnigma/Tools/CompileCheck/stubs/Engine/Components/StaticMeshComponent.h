#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "Misc/Guid.h"
#include "Engine/EngineTypes.h"
#include "Components/SceneComponent.h"
#include "Components/MeshComponent.h"
#include "StaticMeshComponentLODInfo.h"
#include "StubAssetTypes.h"
class UNavCollisionBase; class ITargetPlatform;
class UStaticMesh; class UStaticMeshComponent; class UStaticMeshSocket; class UTexture2D; class FStaticMeshStaticLightingMesh; class FStaticMeshComponentInstanceData; class ULightComponent; struct FStaticMeshLODResources; struct FEngineShowFlags;
class UStaticMeshComponent : public UMeshComponent
{
	UE_STUB_CLASS(UStaticMeshComponent, UMeshComponent)
	UStaticMeshComponent(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get()); virtual ~UStaticMeshComponent();
	DECLARE_MULTICAST_DELEGATE_OneParam(FOnStaticMeshChanged, UStaticMeshComponent*);
	UPROPERTY() uint8 bCastDistanceFieldIndirectShadow:1; UPROPERTY() uint8 bCustomOverrideVertexColorPerLOD:1; UPROPERTY() uint8 bDisallowNanite:1; UPROPERTY() uint8 bDisplayNaniteFallbackMesh:1;
	UPROPERTY() uint8 bDisplayPhysicalMaterialMasks:1; UPROPERTY() uint8 bDisplayVertexColors:1; uint8 bDrawMeshCollisionIfComplex:1; uint8 bDrawMeshCollisionIfSimple:1; UPROPERTY() uint8 bEnableTextureColorMeshPainting:1;
	UPROPERTY() uint8 bEnableVertexColorMeshPainting:1; UPROPERTY() uint8 bEvaluateWorldPositionOffset:1; UPROPERTY() uint8 bEvaluateWorldPositionOffsetInRayTracing:1; UPROPERTY() uint8 bForceDisableNanite:1;
	UPROPERTY() uint8 bForceNaniteForMasked:1; UPROPERTY() uint8 bForceNavigationObstacle:1; UPROPERTY() uint8 bIgnoreInstanceForTextureStreaming:1; UPROPERTY() uint8 bOverrideDistanceFieldSelfShadowBias:1;
	UPROPERTY() uint8 bOverrideLightMapRes:1; UPROPERTY() uint8 bOverrideMeshPaintTextureCoordinateIndex:1; UPROPERTY() uint8 bOverrideMeshPaintTextureResolution:1; UPROPERTY() uint8 bOverrideMinLOD:1;
	UPROPERTY() uint8 bOverrideNavigationExport:1; UPROPERTY() uint8 bOverrideWireframeColor:1; UPROPERTY() uint8 bRegistering:1; UPROPERTY() uint8 bReverseCulling:1; UPROPERTY() uint8 bSortTriangles:1;
	UPROPERTY() uint8 bUseDefaultCollision:1; UPROPERTY() uint8 bUseSubDivisions:1; UPROPERTY() uint8 bWorldPositionOffsetWritesVelocity:1; UPROPERTY() float DistanceFieldIndirectShadowMinVisibility;
	UPROPERTY() float DistanceFieldSelfShadowBias; UPROPERTY() int32 ForcedLodModel; UPROPERTY() TArray<struct FStaticMeshComponentLODInfo> LODData; UPROPERTY() FIntPoint MaterialCacheTileCount; UPROPERTY() int32 MaterialIndexPreview;
	UPROPERTY() TArray<uint32> MaterialStreamingRelativeBoxes; UPROPERTY() TObjectPtr<UTexture> MeshPaintTexture; UPROPERTY() TObjectPtr<UTexture> MeshPaintTextureCooked; UPROPERTY() TObjectPtr<UTexture> MeshPaintTextureOverride;
	UPROPERTY() int32 MinLOD; UPROPERTY() float NanitePixelProgrammableDistance; UPROPERTY() int32 OverriddenLightMapRes; UPROPERTY() int32 OverriddenMeshPaintTextureCoordinateIndex;
	UPROPERTY() int32 OverriddenMeshPaintTextureResolution; UPROPERTY() int32 SectionIndexPreview; UPROPERTY() int32 SelectedEditorMaterial; UPROPERTY() int32 SelectedEditorSection; UPROPERTY() FString StaticMeshDerivedDataKey;
	UPROPERTY() int32 StaticMeshImportVersion; UPROPERTY() float StreamingDistanceMultiplier; UPROPERTY() int32 SubDivisionStepSize; UPROPERTY() FColor WireframeColorOverride; UPROPERTY() int32 WorldPositionOffsetDisableDistance;
	UPROPERTY() UE_DEPRECATED(5.0, "bDisallowMeshPaintPerInstance_DEPRECATED") uint8 bDisallowMeshPaintPerInstance_DEPRECATED:1; UPROPERTY() UE_DEPRECATED(5.0, "IrrelevantLights_DEPRECATED") TArray<FGuid> IrrelevantLights_DEPRECATED;
	static void AddReferencedObjects(UObject* InThis, FReferenceCollector& Collector); static const FName GetMemberNameChecked_StaticMesh();
	virtual FStaticMeshStaticLightingMesh* AllocateStaticLightingMesh(int32 LODIndex, const TArray<ULightComponent*>& InRelevantLights); void ApplyComponentInstanceData(FStaticMeshComponentInstanceData* ComponentInstanceData);
	void CachePaintedDataIfNecessary(); bool CanMeshPaintTextureColors() const; bool CanMeshPaintVertexColors() const; void CopyInstanceVertexColorsIfCompatible(const UStaticMeshComponent* SourceComponent);
	bool FixupOverrideColorsIfNecessary(bool bRebuildingStaticMesh); int32 GetBlueprintCreatedComponentIndex() const;
	virtual bool GetEstimatedLightAndShadowMapMemoryUsage(int32& TextureLightMapMemoryUsage, int32& TextureShadowMapMemoryUsage, int32& VertexLightMapMemoryUsage, int32& VertexShadowMapMemoryUsage, int32& StaticLightingResolution, bool& bIsUsingTextureMapping, bool& bHasLightmapTexCoords) const;
	virtual void GetEstimatedLightMapResolution(int32& Width, int32& Height) const; int32 GetForcedLodModel() const; bool GetForceNaniteForMasked() const; UFUNCTION() bool GetInitialEvaluateWorldPositionOffset();
	UFUNCTION() void GetLocalBounds(FVector& Min, FVector& Max) const; int32 GetMeshPaintTextureResolution() const; int32 GetMinLOD() const; UMaterialInterface* GetNaniteAuditMaterial(int32 MaterialIndex) const;
	bool GetOverrideMinLOD() const; UStaticMeshSocket const* GetSocketByName(FName InSocketName) const; TObjectPtr<UStaticMesh> GetStaticMesh() const;
	virtual void GetTextureLightAndShadowMapMemoryUsage(int32 InWidth, int32 InHeight, int32& OutLightMapMemoryUsage, int32& OutShadowMapMemoryUsage) const; virtual float GetTextureStreamingTransformScale() const;
	FColor GetWireframeColor() const; virtual bool HasLightmapTextureCoordinates() const; virtual bool HasValidNaniteData() const; bool IsDisallowNanite() const; bool IsDisplayNaniteFallbackMesh() const;
	bool IsForceDisableNanite() const; bool IsForceNaniteForMasked() const; bool IsReverseCulling() const; bool IsStaticMeshFirstPersonRelevant() const; void OnMeshRebuild(bool bRenderDataChanged);
	void OnRep_StaticMesh(UStaticMesh* OldStaticMesh); virtual FOnStaticMeshChanged& OnStaticMeshChanged(); virtual void PostStaticMeshCompilation(); virtual void PreStaticMeshCompilation(); void ReleaseMaterialCacheTextures();
	void ReleaseResources(); void RemoveInstanceVertexColors(); void RemoveInstanceVertexColorsFromLOD(int32 LODToRemoveColorsFrom); bool RequiresOverrideVertexColorsFixup();
	UFUNCTION() void SetDistanceFieldSelfShadowBias(float NewValue); UFUNCTION() void SetEvaluateWorldPositionOffset(bool NewValue); UFUNCTION() void SetEvaluateWorldPositionOffsetInRayTracing(bool NewValue);
	UFUNCTION() void SetForceDisableNanite(bool bInForceDisableNanite); UFUNCTION() void SetForcedLodModel(int32 NewForcedLodModel); bool SetLODDataCount(const uint32 MinSize, const uint32 MaxSize);
	void SetMaterialPreview(int32 InMaterialIndexPreview); UFUNCTION() void SetReverseCulling(bool ReverseCulling); void SetSectionPreview(int32 InSectionIndexPreview);
	virtual bool SetStaticLightingMapping(bool bTextureMapping, int32 ResolutionToUse); UFUNCTION() virtual bool SetStaticMesh(UStaticMesh* NewMesh); UFUNCTION() void SetWorldPositionOffsetDisableDistance(int32 NewValue);
	virtual bool SupportsDefaultCollision(); virtual bool SupportsDitheredLODTransitions(ERHIFeatureLevel::Type FeatureLevel); void UpdateCollisionFromStaticMesh(); UFUNCTION() void UpdateInitialEvaluateWorldPositionOffset();
	void UpdateMapBuildDataId(); void UpdateMaterialCacheTextures(); void UpdateStaticLightingData(); virtual bool UsesTextureLightmaps(int32 InWidth, int32 InHeight) const;
	virtual void GetDefaultMaterialSlotsOverlayMaterial(TArray<TObjectPtr<UMaterialInterface>>& OutMaterialSlotOverlayMaterials) const; virtual UTexture* GetMeshPaintTexture() const;
	virtual int32 GetMeshPaintTextureCoordinateIndex() const; virtual bool PrestreamMeshLODs(float Seconds);
	virtual void RegisterLODStreamingCallback(FLODStreamingCallback&& CallbackStreamingStart, FLODStreamingCallback&& CallbackStreamingDone, float TimeoutStartSecs, float TimeoutDoneSecs);
	virtual void RegisterLODStreamingCallback(FLODStreamingCallback&& Callback, int32 LODIdx, float TimeoutSecs, bool bOnStreamIn); virtual void SetMeshPaintTexture(UTexture* Texture);
	virtual void SetMeshPaintTextureOverride(UTexture* OverrideTexture); virtual bool UseNaniteOverrideMaterials() const; virtual void AddMapBuildDataGUIDs(TSet<FGuid>& InGUIDs) const; virtual bool CanEditSimulatePhysics();
	virtual bool ComponentIsTouchingSelectionBox(const FBox& InSelBBox, const bool bConsiderOnlyBSP, const bool bMustEncompassEntireComponent) const; virtual uint32 ComputeHashTextureStreamingBuiltData() const;
	virtual FPrimitiveSceneProxy* CreateSceneProxy(); virtual UBodySetup* GetBodySetup(); virtual float GetDiffuseBoost(int32 ElementIndex) const; virtual UMaterialInterface* GetEditorMaterial(int32 ElementIndex) const;
	virtual float GetEmissiveBoost(int32 ElementIndex) const; virtual void GetLightAndShadowMapMemoryUsage(int32& LightMapMemoryUsage, int32& ShadowMapMemoryUsage) const;
	virtual bool GetLightMapResolution(int32& Width, int32& Height) const; virtual UMaterialInterface* GetMaterial(int32 ElementIndex) const;
	virtual UMaterialInterface* GetMaterialFromCollisionFaceIndex(int32 FaceIndex, int32& SectionIndex) const; virtual int32 GetMaterialIndex(FName MaterialSlotName) const; virtual TArray<FName> GetMaterialSlotNames() const;
	virtual int32 GetNumMaterials() const; virtual bool GetShadowIndirectOnly() const; virtual int32 GetStaticLightMapResolution() const; virtual float GetStreamingScale() const;
	virtual void GetUsedMaterials(TArray<UMaterialInterface*>& OutMaterials, bool bGetDebugMaterials = false) const; virtual bool HasValidSettingsForStaticLighting(bool bOverlookInvalidComponents) const;
	virtual bool IsMaterialSlotNameValid(FName MaterialSlotName) const; virtual bool IsShown(const FEngineShowFlags& ShowFlags) const; virtual void SetCollisionProfileName(FName InCollisionProfileName, bool bUpdateOverlaps = true);
	virtual bool ShouldRecreateProxyOnUpdateTransform() const; virtual bool ShouldRenderSelected() const; virtual bool SupportsWorldPositionOffsetVelocity() const; virtual bool UsesOnlyUnlitMaterials() const;
	virtual FBoxSphereBounds CalcBounds(const FTransform& LocalToWorld) const; virtual bool DoesSocketExist(FName InSocketName) const;
	virtual bool GetMaterialPropertyPath(int32 ElementIndex, UObject*& OutOwner, FString& OutPropertyPath, FProperty*& OutProperty);
	virtual FTransform GetSocketTransform(FName InSocketName, ERelativeTransformSpace TransformSpace = RTS_World) const; virtual bool HasAnySockets() const; virtual bool IsPrecomputedLightingValid() const;
	virtual void PropagateLightingScenarioChange(); virtual bool ShouldCollideWhenPlacing() const; virtual void UpdateBounds(); virtual UObject const* AdditionalStatObject() const; virtual void BeginPlay();
	virtual void CheckForErrors(); virtual void CreateRenderState_Concurrent(FRegisterComponentContext* Context); virtual void InitializeComponent();
	virtual void InvalidateLightingCacheDetailed(bool bInvalidateBuildEnqueuedLighting, bool bTranslationOnly); virtual bool IsHLODRelevant() const; virtual bool IsNavigationRelevant() const; virtual void OnCreatePhysicsState();
	virtual void OnDestroyPhysicsState(); virtual void PostApplyToComponent(); virtual void PrecachePSOs(); virtual bool RequiresGameThreadEndOfFrameRecreate() const; virtual bool ShouldCreatePhysicsState() const;
	virtual bool ShouldCreateRenderState() const; virtual bool ShouldIncrementalPreRegister(UWorld* WorldContext) const; virtual bool AllowsAsyncPhysicsStateCreation(); virtual bool AllowsAsyncPhysicsStateDestruction();
	virtual void OnAsyncDestroyPhysicsStateEnd_GameThread(); virtual bool DoCustomNavigableGeometryExport(FNavigableGeometryExport& GeomExport) const; virtual FBox GetNavigationBounds() const;
	virtual void GetNavigationData(FNavigationRelevantData& Data) const; virtual bool IsCompiling() const;
protected:
	UStaticMesh* KnownStaticMesh; FOnStaticMeshChanged OnStaticMeshChangedEvent;
	bool ShouldExportAsObstacle(const UNavCollisionBase& InNavCollision) const; virtual bool SupportsStaticLighting() const;
private:
	UPROPERTY() TObjectPtr<class UStaticMesh> StaticMesh;
};
