#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "ActorPartition/PartitionActor.h"
#include "Engine/EngineTypes.h"
#include "ILandscapeSplineInterface.h"
#include "PhysicsEngine/BodyInstance.h"
class ALandscape; class ALandscapeProxy; class UHierarchicalInstancedStaticMeshComponent; class ULandscapeComponent; class ULandscapeHeightfieldCollisionComponent; class ULandscapeInfo; class ULandscapeLayerInfoObject; class ULandscapeSplinesComponent; class UMaterialInterface; class UPhysicalMaterial; class URuntimeVirtualTexture; class USplineComponent; class UTexture; class UTextureRenderTarget2D;
struct FLandscapeInfoLayerSettings; struct FLandscapeLayer;
enum class ELandscapeImportAlphamapType : uint8 { Additive, Layered };
enum class EHeightfieldSource; // its underlying type and values are not modelled
struct FLandscapeTargetLayerSettings
{
	UE_STUB_STRUCT(FLandscapeTargetLayerSettings)
	FLandscapeTargetLayerSettings(); FLandscapeTargetLayerSettings(ULandscapeLayerInfoObject* InLayerInfo, const FString& InFilePath);
	UPROPERTY() TObjectPtr<ULandscapeLayerInfoObject> LayerInfoObj; FString ReimportLayerFilePath;
	bool operator==(const FLandscapeTargetLayerSettings& Other) const;
};
struct FLandscapeImportLayerInfo
{
	UE_STUB_STRUCT(FLandscapeImportLayerInfo)
	FLandscapeImportLayerInfo(FName InLayerName = NAME_None); FLandscapeImportLayerInfo(const FLandscapeInfoLayerSettings& InLayerSettings);
	TArray<uint8> LayerData; UPROPERTY() TObjectPtr<ULandscapeLayerInfoObject> LayerInfo; UPROPERTY() FName LayerName; UPROPERTY() FString SourceFilePath;
};
// Only the members a level tool is likely to touch are declared; the page lists many more.
class ALandscapeProxy : public APartitionActor, public ILandscapeSplineInterface
{
	UE_STUB_CLASS(ALandscapeProxy, APartitionActor)
	ALandscapeProxy(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get()); virtual ~ALandscapeProxy();
	UPROPERTY() uint8 bAffectDistanceFieldLighting:1; UPROPERTY() uint8 bCastDynamicShadow:1; UPROPERTY() uint32 bCastFarShadow:1; UPROPERTY() uint8 bCastHiddenShadow:1; UPROPERTY() uint32 bCastShadowAsTwoSided:1; UPROPERTY() uint8 bCastStaticShadow:1; UPROPERTY() uint32 bFillCollisionUnderLandscapeForNavmesh:1; UPROPERTY() uint32 bGenerateOverlapEvents:1; UPROPERTY() FBodyInstance BodyInstance;
	UPROPERTY() uint32 bRenderCustomDepth:1; UPROPERTY() uint32 bUsedForNavigation:1; UPROPERTY() bool bUseDynamicMaterialInstance; UPROPERTY() uint8 CastShadow; UPROPERTY() TArray<TObjectPtr<ULandscapeHeightfieldCollisionComponent>> CollisionComponents; UPROPERTY() int32 CollisionMipLevel; UPROPERTY() int32 ComponentSizeQuads; UPROPERTY() int32 CustomDepthStencilValue;
	UPROPERTY() TObjectPtr<UPhysicalMaterial> DefaultPhysMaterial; UPROPERTY() TArray<TObjectPtr<UHierarchicalInstancedStaticMeshComponent>> FoliageComponents; UPROPERTY() TArray<TObjectPtr<ULandscapeComponent>> LandscapeComponents; UPROPERTY() TObjectPtr<UMaterialInterface> LandscapeHoleMaterial; UPROPERTY() TObjectPtr<UMaterialInterface> LandscapeMaterial; FIntPoint LandscapeSectionOffset;
	UPROPERTY() float LDMaxDrawDistance; UPROPERTY() FLightingChannels LightingChannels; UPROPERTY() float LOD0DistributionSetting; UPROPERTY() float LOD0ScreenSize; UPROPERTY() float LODDistributionSetting; UPROPERTY() int32 MaxLODLevel; UPROPERTY() float NegativeZBoundsExtension; UPROPERTY() int32 NumSubsections; UPROPERTY() float PositiveZBoundsExtension;
	UPROPERTY() TArray<TObjectPtr<URuntimeVirtualTexture>> RuntimeVirtualTextures; UPROPERTY() int32 SimpleCollisionMipLevel; UPROPERTY() int32 StaticLightingLOD; UPROPERTY() float StaticLightingResolution; UPROPERTY() float StreamingDistanceMultiplier; UPROPERTY() int32 SubsectionSizeQuads;
	UFUNCTION() virtual void ChangeLODDistanceFactor(float InLODDistanceFactor); void FlushGrassComponents(const TSet<ULandscapeComponent*>* OnlyForComponents = nullptr, bool bFlushGrassMaps = true); FIntRect GetBoundingRect() const; TOptional<float> GetHeightAtLocation(FVector Location, EHeightfieldSource HeightFieldSource) const;
	UFUNCTION() virtual ALandscape* GetLandscapeActor() PURE_VIRTUAL(GetLandscapeActor, return nullptr;); virtual const ALandscape* GetLandscapeActor() const PURE_VIRTUAL(GetLandscapeActor, return nullptr;); virtual UMaterialInterface* GetLandscapeHoleMaterial() const; virtual UMaterialInterface* GetLandscapeMaterial(int8 InLODIndex = INDEX_NONE) const; FBox GetProxyBounds() const; FIntPoint GetSectionBase() const;
	FIntPoint GetSectionBaseOffset() const; virtual bool HasLayersContent() const; virtual bool IsNaniteEnabled() const; virtual void PostLoad() override; void RecreateComponentsRenderState(TFunctionRef<void(ULandscapeComponent*)> Fn); void RecreateComponentsState(); virtual void Serialize(FArchive& Ar) override; void SetAbsoluteSectionBase(FIntPoint SectionOffset);
	void SetLandscapeGuid(const FGuid& Guid, bool bValidateGuid = true); UFUNCTION() void SetLandscapeMaterialScalarParameterValue(FName ParameterName, float Value); UFUNCTION() void SetLandscapeMaterialTextureParameterValue(FName ParameterName, UTexture* Value); UFUNCTION() void SetLandscapeMaterialVectorParameterValue(FName ParameterName, FLinearColor Value); void SetSectionBase(FIntPoint SectionOffset);
	virtual FGuid GetLandscapeGuid() const override; virtual ULandscapeInfo* GetLandscapeInfo() const override; virtual ULandscapeSplinesComponent* GetSplinesComponent() const override; virtual FTransform LandscapeActorToWorld() const override; virtual bool SupportsForeignSplineMesh() const override;
#if WITH_EDITOR
	UPROPERTY() int32 MaxPaintedLayersPerComponent; FString ReimportHeightmapFilePath; bool CanHaveLayersContent() const; ULandscapeInfo* CreateLandscapeInfo(bool bMapCheck = false, bool bUpdateAllAddCollisions = true); ULandscapeLayerInfoObject* CreateLayerInfo(const TCHAR* InLayerName, const ULandscapeLayerInfoObject* InTemplate);
	UFUNCTION() void EditorApplySpline(USplineComponent* InSplineComponent, float StartWidth = 200, float EndWidth = 200, float StartSideFalloff = 200, float EndSideFalloff = 200, float StartRoll = 0, float EndRoll = 0, int32 NumSubdivisions = 20, bool bRaiseHeights = true, bool bLowerHeights = true, ULandscapeLayerInfoObject* PaintLayer = nullptr, FName EditLayerName = TEXT(""));
	UFUNCTION() void EditorSetLandscapeMaterial(UMaterialInterface* NewLandscapeMaterial); virtual uint32 GetDefaultGridSize(UWorld* InWorld) const override; virtual FGuid GetGridGuid() const override; const TArray<FName> GetLayersFromMaterial() const; const TMap<FName, FLandscapeTargetLayerSettings>& GetTargetLayers() const; bool HasTargetLayer(const FLandscapeTargetLayerSettings& TargetLayerSettings) const;
	bool HasTargetLayer(const ULandscapeLayerInfoObject* LayerInfoObject) const; bool HasTargetLayer(const FName& Name) const;
	void Import(const FGuid& InGuid, int32 InMinX, int32 InMinY, int32 InMaxX, int32 InMaxY, int32 InNumSubsections, int32 InSubsectionSizeQuads, const TMap<FGuid, TArray<uint16>>& InImportHeightData, const TCHAR* const InHeightmapFileName, const TMap<FGuid, TArray<FLandscapeImportLayerInfo>>& InImportMaterialLayerInfos, ELandscapeImportAlphamapType InImportMaterialLayerType, const TArrayView<const struct FLandscapeLayer>& InImportLayers);
	void InvalidateGeneratedComponentData(bool bInvalidateLightingCache = false); UFUNCTION() bool LandscapeExportHeightmapToRenderTarget(UTextureRenderTarget2D* InRenderTarget, bool InExportHeightIntoRGChannel = false, bool InExportLandscapeProxies = true);
	UFUNCTION() bool LandscapeImportHeightmapFromRenderTarget(UTextureRenderTarget2D* InRenderTarget, bool InImportHeightFromRGChannel = false, int32 InEditLayerIndex = 0); UFUNCTION() bool LandscapeImportWeightmapFromRenderTarget(UTextureRenderTarget2D* InRenderTarget, FName InLayerName, int32 InEditLayerIndex = 0); virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
	virtual void PostEditImport() override; virtual void PostEditMove(bool bFinished) override; void RecreateCollisionComponents(); void UpdateAllComponentMaterialInstances(bool bInInvalidateCombinationMaterials = true); static ULandscapeLayerInfoObject* CreateLayerInfo(const TCHAR* InLayerName, const ULevel* InLevel, const ULandscapeLayerInfoObject* InTemplate);
	static ULandscapeLayerInfoObject* CreateLayerInfo(const TCHAR* InLayerName, const FString& InFilePath, const ULandscapeLayerInfoObject* InTemplate); static const TArray<FName> GetLayersFromMaterial(UMaterialInterface* Material);
#endif
};
