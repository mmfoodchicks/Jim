#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "UObject/Object.h"
#include "UObject/ScriptMacros.h"
#include "Misc/Guid.h"
#include "Engine/EngineTypes.h"
#include "Engine/BlendableInterface.h"
#include "Interfaces/Interface_AssetUserData.h"
#include "MaterialDomain.h"
#include "MaterialTypes.h"
#include "RenderCommandFence.h"
#include "SceneTypes.h"
#include "StubAssetTypes.h"
struct FMeshUVChannelInfo; struct FMaterialRelevance;
class FMaterialCompiler; class FMaterialRenderProxy; class FMaterialResource; class FSceneView; class UMaterial; class UMaterialInstance; class UMaterialInstanceDynamic; class UPhysicalMaterial; class UPhysicalMaterialMask; class USubsurfaceProfile; class USpecularProfile; class UNeuralProfile; class UTexture; class UMaterialFunctionInterface; class UMaterialExpression; class UAssetImportData; class UThumbnailInfo; class UMaterialParameterCollection; class UMaterialInterface;
struct FMaterialParameterInfo; struct FMaterialResourceLocOnDisk; struct FPrimaryAssetId; struct FStaticParameterSet; struct FMaterialLayersFunctions; struct FMaterialInheritanceChain;
enum EMaterialUsage : int { MATUSAGE_SkeletalMesh, MATUSAGE_ParticleSprites, MATUSAGE_BeamTrails, MATUSAGE_MeshParticles, MATUSAGE_StaticLighting, MATUSAGE_MorphTargets, MATUSAGE_SplineMesh, MATUSAGE_InstancedStaticMeshes, MATUSAGE_GeometryCollections, MATUSAGE_Clothing, MATUSAGE_NiagaraSprites, MATUSAGE_NiagaraRibbons, MATUSAGE_NiagaraMeshParticles, MATUSAGE_GeometryCache, MATUSAGE_Water, MATUSAGE_HairStrands, MATUSAGE_LidarPointCloud, MATUSAGE_VirtualHeightfieldMesh, MATUSAGE_Nanite, MATUSAGE_Voxels, MATUSAGE_VolumetricCloud, MATUSAGE_HeterogeneousVolumes, MATUSAGE_MaterialCache, MATUSAGE_NeuralNetworks, MATUSAGE_MAX };
enum class EMaterialGetParameterValueFlags : uint32 { None = 0u, CheckNonOverrides = (1u << 0), CheckInstanceOverrides = (1u << 1), CheckAll = CheckNonOverrides | CheckInstanceOverrides, Default = CheckAll };
struct FLightmassMaterialInterfaceSettings { UE_STUB_STRUCT(FLightmassMaterialInterfaceSettings) FLightmassMaterialInterfaceSettings(); UPROPERTY() float EmissiveBoost; UPROPERTY() float DiffuseBoost; UPROPERTY() float ExportResolutionScale; UPROPERTY() uint8 bCastShadowAsMasked:1; UPROPERTY() uint8 bOverrideCastShadowAsMasked:1; UPROPERTY() uint8 bOverrideEmissiveBoost:1; UPROPERTY() uint8 bOverrideDiffuseBoost:1; UPROPERTY() uint8 bOverrideExportResolutionScale:1; };
struct FMaterialTextureInfo { UE_STUB_STRUCT(FMaterialTextureInfo) explicit FMaterialTextureInfo(ENoInit); FMaterialTextureInfo(); UPROPERTY() float SamplingScale; UPROPERTY() int32 UVChannelIndex; UPROPERTY() FName TextureName; bool IsValid(bool bCheckTextureIndex = false) const; };
class UMaterialInterface : public UObject, public IBlendableInterface, public IInterface_AssetUserData
{
	UE_STUB_CLASS(UMaterialInterface, UObject)
	UMaterialInterface(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get()); virtual ~UMaterialInterface();
	static uint32 FeatureLevelsForAllMaterials; static UEnum* SamplerTypeEnum; UPROPERTY() TObjectPtr<class UAssetImportData> AssetImportData; UPROPERTY() uint8 bIncludedInBaseGame:1;
	UPROPERTY() TMap<FString, bool> LayerParameterExpansion; UPROPERTY() TObjectPtr<class UNeuralProfile> NeuralProfile; UPROPERTY() TMap<FString, bool> ParameterOverviewExpansion; FRenderCommandFence ParentRefFence;
	UPROPERTY() FSoftObjectPath PreviewMesh; UPROPERTY() TArray<TObjectPtr<class USpecularProfile>> SpecularProfiles; UPROPERTY() TObjectPtr<class USubsurfaceProfile> SubsurfaceProfile;
	UPROPERTY() TArray<TObjectPtr<class USubsurfaceProfile>> SubsurfaceProfiles; UPROPERTY() TArray<FMaterialTextureInfo> TextureStreamingDataMissingEntries; UPROPERTY() TObjectPtr<class UThumbnailInfo> ThumbnailInfo;
	static void AddReferencedObjects(UObject* InThis, FReferenceCollector& Collector); static void AssertDefaultMaterialsExist(); static void AssertDefaultMaterialsPostLoaded();
	static void DeclareConstructClasses(TArray<FTopLevelAssetPath>& OutConstructClasses, const UClass* SpecificSubclass); static uint32 GetFeatureLevelsToCompileForAllMaterials(); static UEnum* GetSamplerTypeEnum();
	static void InitDefaultMaterials(); static bool IsDefaultMaterialInitialized(); static void PostLoadDefaultMaterials(); static void PrecacheDefaultMaterialPSOs();
	static void RecacheAllMaterialUniformExpressions(bool bRecreateUniformBuffer); static void SetGlobalRequiredFeatureLevel(ERHIFeatureLevel::Type FeatureLevel, bool bShouldCompile);
	virtual void AppendCompileStateDebugInfo(FStringBuilderBase& OutDebugInfo) const; virtual bool CastsRayTracedShadows() const; virtual bool CheckMaterialUsage(const EMaterialUsage Usage);
	virtual bool CheckMaterialUsage_Concurrent(const EMaterialUsage Usage) const; virtual int32 CompilePropertyEx(FMaterialCompiler* Compiler, const FGuid& AttributeID); virtual uint32 ComputeAllStateCRC() const;
	virtual void DumpDebugInfo(FOutputDevice& OutputDevice) const; void EnsureIsComplete(); bool FindTextureStreamingDataIndexRange(FName TextureName, int32& LowerIndex, int32& HigherIndex) const;
	void GetAllDoubleVectorParameterInfo(TArray<FMaterialParameterInfo>& OutParameterInfo, TArray<FGuid>& OutParameterIds) const;
	void GetAllFontParameterInfo(TArray<FMaterialParameterInfo>& OutParameterInfo, TArray<FGuid>& OutParameterIds) const;
	void GetAllParameterCollectionParameterInfo(TArray<FMaterialParameterInfo>& OutParameterInfo, TArray<FGuid>& OutParameterIds) const;
	virtual void GetAllParameterInfoOfType(EMaterialParameterType Type, TArray<FMaterialParameterInfo>& OutParameterInfo, TArray<FGuid>& OutParameterIds) const;
	virtual void GetAllParametersOfType(EMaterialParameterType Type, TMap<FMaterialParameterInfo, FMaterialParameterMetadata>& OutParameters) const;
	void GetAllRuntimeVirtualTextureParameterInfo(TArray<FMaterialParameterInfo>& OutParameterInfo, TArray<FGuid>& OutParameterIds) const;
	void GetAllScalarParameterInfo(TArray<FMaterialParameterInfo>& OutParameterInfo, TArray<FGuid>& OutParameterIds) const;
	void GetAllSparseVolumeTextureParameterInfo(TArray<FMaterialParameterInfo>& OutParameterInfo, TArray<FGuid>& OutParameterIds) const;
	void GetAllStaticComponentMaskParameterInfo(TArray<FMaterialParameterInfo>& OutParameterInfo, TArray<FGuid>& OutParameterIds) const;
	void GetAllStaticSwitchParameterInfo(TArray<FMaterialParameterInfo>& OutParameterInfo, TArray<FGuid>& OutParameterIds) const;
	void GetAllTextureCollectionParameterInfo(TArray<FMaterialParameterInfo>& OutParameterInfo, TArray<FGuid>& OutParameterIds) const;
	void GetAllTextureParameterInfo(TArray<FMaterialParameterInfo>& OutParameterInfo, TArray<FGuid>& OutParameterIds) const;
	void GetAllVectorParameterInfo(TArray<FMaterialParameterInfo>& OutParameterInfo, TArray<FGuid>& OutParameterIds) const; UFUNCTION() UMaterial* GetBaseMaterial();
	virtual EBlendableLocation GetBlendableLocation(const UMaterial* Base) const; virtual int32 GetBlendablePriority(const UMaterial* Base) const; UFUNCTION() virtual EBlendMode GetBlendMode() const;
	virtual bool GetCastDynamicShadowAsMasked() const; virtual bool GetCastShadowAsMasked() const; virtual void GetDependencies(TSet<UMaterialInterface*>& Dependencies);
	virtual void GetDependentFunctions(TArray<class UMaterialFunctionInterface*>& DependentFunctions) const; virtual float GetDiffuseBoost() const; virtual float GetEmissiveBoost() const; virtual float GetExportResolutionScale() const;
	bool GetFontParameterDefaultValue(const FHashedMaterialParameterInfo& ParameterInfo, UFont*& OutFontValue, int32& OutFontPage) const;
	bool GetFontParameterValue(const FHashedMaterialParameterInfo& ParameterInfo, UFont*& OutFontValue, int32& OutFontPage, bool bOveriddenOnly = false) const;
	bool GetGroupName(const FHashedMaterialParameterInfo& ParameterInfo, FName& GroupName) const; virtual bool GetGroupSortPriority(const FString& InGroupName, int32& OutSortPriority) const; int32 GetHeight() const;
	const FGuid& GetLightingGuid() const; virtual void GetLightingGuidChain(bool bIncludeTextures, TArray<FGuid>& OutGuids) const; virtual UMaterial* GetMaterial(); virtual const UMaterial* GetMaterial() const;
	virtual void GetMaterialInheritanceChain(FMaterialInheritanceChain& OutChain) const; virtual float GetMaxWorldPositionOffsetDisplacement() const; UFUNCTION() UMaterialInterface* GetNaniteOverideMaterial() const;
	virtual UNeuralProfile* GetNeuralProfile_Internal() const; virtual float GetOpacityMaskClipValue() const; bool GetOverrideCastShadowAsMasked() const; bool GetOverrideDiffuseBoost() const; bool GetOverrideEmissiveBoost() const;
	bool GetOverrideExportResolutionScale() const; bool GetParameterCollectionParameterDefaultValue(const FHashedMaterialParameterInfo& ParameterInfo, UMaterialParameterCollection*& OutValue) const;
	virtual bool GetParameterCollectionParameterValue(const FHashedMaterialParameterInfo& ParameterInfo, UMaterialParameterCollection*& OutValue, bool bOveriddenOnly = false) const;
	bool GetParameterDefaultValue(EMaterialParameterType Type, const FMemoryImageMaterialParameterInfo& ParameterInfo, FMaterialParameterMetadata& OutValue) const;
	bool GetParameterDesc(const FHashedMaterialParameterInfo& ParameterInfo, FString& OutDesc) const;
	UFUNCTION() FMaterialParameterInfo GetParameterInfo(EMaterialParameterAssociation Association, FName ParameterName, UMaterialFunctionInterface* LayerFunction) const;
	bool GetParameterSortPriority(const FHashedMaterialParameterInfo& ParameterInfo, int32& OutSortPriority) const;
	virtual bool GetParameterValue(EMaterialParameterType Type, const FMemoryImageMaterialParameterInfo& ParameterInfo, FMaterialParameterMetadata& OutValue, EMaterialGetParameterValueFlags Flags = EMaterialGetParameterValueFlags::Default) const;
	UFUNCTION() virtual UPhysicalMaterial* GetPhysicalMaterial() const; UFUNCTION() virtual UPhysicalMaterial* GetPhysicalMaterialFromMap(int32 Index) const; UFUNCTION() virtual UPhysicalMaterialMask* GetPhysicalMaterialMask() const;
	TConstArrayView<TObjectPtr<UTextureCollection>> GetReferencedTextureCollections() const; TArrayView<const TObjectPtr<UObject>> GetReferencedTextures() const;
	virtual void GetReferencedTexturesAndOverrides(TSet<const UTexture*>& InOutTextures) const; virtual bool GetRefractionSettings(float& OutBiasValue) const;
	FMaterialRelevance GetRelevance(ERHIFeatureLevel::Type InFeatureLevel) const; FMaterialRelevance GetRelevance_Concurrent(ERHIFeatureLevel::Type InFeatureLevel) const; virtual FMaterialRenderProxy* GetRenderProxy() const;
	bool GetRuntimeVirtualTextureParameterDefaultValue(const FHashedMaterialParameterInfo& ParameterInfo, URuntimeVirtualTexture*& OutValue) const;
	bool GetRuntimeVirtualTextureParameterValue(const FHashedMaterialParameterInfo& ParameterInfo, URuntimeVirtualTexture*& OutValue, bool bOveriddenOnly = false) const;
	bool GetScalarParameterDefaultValue(const FHashedMaterialParameterInfo& ParameterInfo, float& OutValue) const;
	bool GetScalarParameterSliderMinMax(const FHashedMaterialParameterInfo& ParameterInfo, float& OutSliderMin, float& OutSliderMax) const;
	bool GetScalarParameterValue(const FHashedMaterialParameterInfo& ParameterInfo, float& OutValue, bool bOveriddenOnly = false) const;
	bool GetSparseVolumeTextureParameterDefaultValue(const FHashedMaterialParameterInfo& ParameterInfo, USparseVolumeTexture*& OutValue) const;
	bool GetSparseVolumeTextureParameterValue(const FHashedMaterialParameterInfo& ParameterInfo, USparseVolumeTexture*& OutValue, bool bOveriddenOnly = false) const;
	virtual USpecularProfile* GetSpecularProfile_Internal(uint32 Index) const; virtual USpecularProfile* GetSpecularProfileOverride_Internal() const;
	bool GetStaticComponentMaskParameterDefaultValue(const FHashedMaterialParameterInfo& ParameterInfo, bool& OutR, bool& OutG, bool& OutB, bool& OutA, FGuid& OutExpressionGuid) const;
	bool GetStaticComponentMaskParameterValue(const FHashedMaterialParameterInfo& ParameterInfo, bool& R, bool& G, bool& B, bool& A, FGuid& OutExpressionGuid, bool bOveriddenOnly) const;
	void GetStaticParameterValues(FStaticParameterSet& OutStaticParameters); bool GetStaticSwitchParameterDefaultValue(const FHashedMaterialParameterInfo& ParameterInfo, bool& OutValue, FGuid& OutExpressionGuid) const;
	bool GetStaticSwitchParameterValue(const FHashedMaterialParameterInfo& ParameterInfo, bool& OutValue, FGuid& OutExpressionGuid, bool bOveriddenOnly) const; virtual USubsurfaceProfile* GetSubsurfaceProfile_Internal() const;
	virtual USubsurfaceProfile* GetSubsurfaceProfileOverride_Internal() const; virtual USubsurfaceProfile* GetSubsurfaceProfileRoot_Internal(uint32 Index) const; virtual USubsurfaceProfile* GetSubsurfaceProfileRoot_Internal() const;
	bool GetTextureCollectionParameterDefaultValue(const FHashedMaterialParameterInfo& ParameterInfo, UTextureCollection*& OutValue) const;
	virtual bool GetTextureCollectionParameterValue(const FHashedMaterialParameterInfo& ParameterInfo, UTextureCollection*& OutValue, bool bOveriddenOnly = false) const;
	virtual float GetTextureDensity(FName TextureName, const FMeshUVChannelInfo& UVChannelData) const; bool GetTextureParameterDefaultValue(const FHashedMaterialParameterInfo& ParameterInfo, UTexture*& OutValue) const;
	virtual bool GetTextureParameterValue(const FHashedMaterialParameterInfo& ParameterInfo, UTexture*& OutValue, bool bOveriddenOnly = false) const; const TArray<FMaterialTextureInfo>& GetTextureStreamingData() const;
	TArray<FMaterialTextureInfo>& GetTextureStreamingData(); FName GetUserSceneTextureOutput(const UMaterial* Base) const; virtual bool GetUserSceneTextureOverride(FName& InOutValue) const;
	bool GetVectorParameterDefaultValue(const FHashedMaterialParameterInfo& ParameterInfo, FLinearColor& OutValue) const;
	bool GetVectorParameterValue(const FHashedMaterialParameterInfo& ParameterInfo, FLinearColor& OutValue, bool bOveriddenOnly = false) const; int32 GetWidth() const; virtual bool HasCustomizedUVs() const;
	virtual bool HasCustomPrimitiveData() const; virtual bool HasMeshPaintTexture() const; virtual bool HasPixelAnimation() const; virtual bool HasSubstrateRoughnessTracking() const; bool HasTextureStreamingData() const;
	virtual bool HasVertexInterpolator() const; virtual bool IsCompatibleWithLumenCardSharing() const; virtual bool IsCompiling() const; virtual bool IsComplete() const; virtual bool IsDeferredDecal() const;
	virtual bool IsDependent(UMaterialInterface* TestDependency); virtual bool IsDisplacementFadeEnabled() const; virtual bool IsDitheredLODTransition() const;
	bool IsDoubleVectorParameterUsedAsChannelMask(const FHashedMaterialParameterInfo& ParameterInfo, bool& OutValue) const; bool IsEditorOnlyDataValid() const; virtual bool IsMasked() const; virtual bool IsPostProcessMaterial() const;
	bool IsScalarParameterUsedAsAtlasPosition(const FHashedMaterialParameterInfo& ParameterInfo, bool& OutValue, TSoftObjectPtr<class UCurveLinearColor>& Curve, TSoftObjectPtr<class UCurveLinearColorAtlas>& Atlas) const;
	virtual bool IsShadingModelFromMaterialExpression() const; virtual bool IsTessellationEnabled() const; virtual bool IsThinSurface() const; virtual bool IsTranslucencyVelocityFromDepth() const;
	virtual bool IsTranslucencyWritingCustomDepth() const; virtual bool IsTranslucencyWritingFrontLayerTransparency() const; virtual bool IsTranslucencyWritingVelocity() const; virtual bool IsTwoSided() const;
	virtual bool IsUIMaterial() const; bool IsUsingNewHLSLGenerator() const; bool IsUsingNewTranslatorPrototype() const; bool IsUsingWorldPositionOffset_Concurrent(ERHIFeatureLevel::Type InFeatureLevel) const;
	bool IsVectorParameterUsedAsChannelMask(const FHashedMaterialParameterInfo& ParameterInfo, bool& OutValue) const; virtual bool IterateDependentFunctions(TFunctionRef<bool(UMaterialFunctionInterface*)> Predicate) const;
	virtual void LogMaterialsAndTextures(FOutputDevice& Ar, int32 Indent) const; virtual uint32 NumSpecularProfile_Internal() const; virtual uint32 NumSubsurfaceProfileRoot_Internal() const;
	virtual void OnAssignedAsOverride(const UObject* Owner); virtual void OnRemovedAsOverride(const UObject* Owner);
	virtual void OverrideTexture(const UTexture* InTextureToOverride, UTexture* OverrideTexture, ERHIFeatureLevel::Type InFeatureLevel); virtual void RecacheUniformExpressions(bool bRecreateUniformBuffer) const;
	void SetCastShadowAsMasked(bool InCastShadowAsMasked); void SetDiffuseBoost(float InDiffuseBoost); void SetEmissiveBoost(float InEmissiveBoost); void SetExportResolutionScale(float InExportResolutionScale);
	void SetFeatureLevelToCompile(ERHIFeatureLevel::Type FeatureLevel, bool bShouldCompile);
	UFUNCTION() virtual void SetForceMipLevelsToBeResident(bool OverrideForceMiplevelsToBeResident, bool bForceMiplevelsToBeResidentValue, float ForceDuration, int32 CinematicTextureGroups, bool bFastResponse); void SetLightingGuid();
	void SetMarkTextureAsEditorStreamingPool(bool bInMarkAsEditorStreamingPool); void SetOverrideCastShadowAsMasked(bool bInOverrideCastShadowAsMasked); void SetOverrideDiffuseBoost(bool bInOverrideDiffuseBoost);
	void SetOverrideEmissiveBoost(bool bInOverrideEmissiveBoost); void SetOverrideExportResolutionScale(bool bInOverrideExportResolutionScale); void SetShouldForcePlanePreview(const bool bInShouldForcePlanePreview);
	void SetTextureStreamingData(const TArray<FMaterialTextureInfo>& InTextureStreamingData); virtual bool ShouldAlwaysEvaluateWorldPositionOffset() const; virtual bool ShouldForcePlanePreview();
	void SortTextureStreamingData(bool bForceSort, bool bFinalSort); virtual bool UpdateLightmassTextureTracking(); bool UseAnyStreamingTexture() const; virtual bool WritesToRuntimeVirtualTexture() const;
	virtual void OverrideBlendableSettings(FSceneView& View, float Weight) const; virtual void AddAssetUserData(UAssetUserData* InUserData); virtual UAssetUserData* GetAssetUserDataOfClass(TSubclassOf<UAssetUserData> InUserDataClass);
	virtual void RemoveUserDataOfClass(TSubclassOf<UAssetUserData> InUserDataClass);
protected:
	bool bShouldForcePlanePreview; uint32 FeatureLevelsToForceCompile; FGuid LightingGuid;
	virtual const UClass* GetEditorOnlyDataClass() const; uint32 GetFeatureLevelsToCompileForRendering() const; void UpdateMaterialRenderProxy(FMaterialRenderProxy& Proxy);
};
