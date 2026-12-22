#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "Misc/Guid.h"
#include "Engine/EngineTypes.h"
#include "Materials/MaterialInterface.h"
#include "MaterialDomain.h"
class ITargetPlatform; class UMaterialFunctionInterface; class UPhysicalMaterial; class USubsurfaceProfile; class UTexture; class UMaterialExpression; class UMaterialGraph; class UEdGraph; class UMaterialEditorOnlyData; class UMaterial; struct FMaterialInput_Stub;
class UMaterial : public UMaterialInterface
{
	UE_STUB_CLASS(UMaterial, UMaterialInterface)
	UMaterial(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get()); virtual ~UMaterial();
	UPROPERTY() uint8 AllowTranslucentCustomDepthWrites:1; UPROPERTY() uint8 bAllowDevelopmentShaderCompile:1; UPROPERTY() uint8 bAllowFrontLayerTranslucency:1; UPROPERTY() uint8 bAllowNegativeEmissiveColor:1;
	UPROPERTY() uint8 bAllowTranslucentLocalLightShadow:1; UPROPERTY() uint8 bAllowVariableRateShading:1; UPROPERTY() bool bAlwaysEvaluateWorldPositionOffset; UPROPERTY() uint8 bApplyCloudFogging:1;
	UPROPERTY() uint8 bAutomaticallySetUsageInEditor:1; UPROPERTY() uint8 bCanMaskedBeAssumedOpaque:1; UPROPERTY() uint8 bCastDynamicShadowAsMasked:1; UPROPERTY() uint8 bCastRayTracedShadows:1;
	UPROPERTY() uint8 bCompatibleWithLumenCardSharing:1; UPROPERTY() uint8 bComputeFogPerPixel:1; UPROPERTY() uint8 bContactShadows:1; UPROPERTY() uint8 bDisableDepthTest:1; UPROPERTY() uint8 bDisablePreExposureScale:1;
	UPROPERTY() uint8 bEnableDisplacementFade:1; UPROPERTY() uint8 bEnableExecWire:1; UPROPERTY() uint8 bEnableMobileSeparateTranslucency:1; UPROPERTY() uint8 bEnableNewHLSLGenerator:1; UPROPERTY() uint8 bEnableResponsiveAA:1;
	UPROPERTY() uint8 bEnableStencilTest:1; UPROPERTY() uint8 bEnableTessellation:1; UPROPERTY() uint8 bForceCompatibleWithLightFunctionAtlas:1; UPROPERTY() uint8 bForwardBlendsSkyLightCubemaps:1;
	UPROPERTY() uint32 bForwardRenderUsePreintegratedGFForSimpleIBL:1; UPROPERTY() uint8 bFullyRough:1; UPROPERTY() uint8 bGenerateSphericalParticleNormals:1; UPROPERTY() uint8 bHasPixelAnimation:1; UPROPERTY() uint8 bIsBlendable:1;
	UPROPERTY() uint8 bIsFunctionPreviewMaterial:1; UPROPERTY() uint8 bIsMaterialEditorStatsMaterial:1; UPROPERTY() uint8 bIsPreviewMaterial:1; UPROPERTY() uint8 bIsSky:1; UPROPERTY() uint8 bIsThinSurface:1;
	UPROPERTY() uint8 bIsTranslucencyVelocityFromDepth:1; UPROPERTY() TEnumAsByte<EBlendableLocation> BlendableLocation; UPROPERTY() uint8 BlendableOutputAlpha:1; UPROPERTY() int32 BlendablePriority;
	UPROPERTY() TEnumAsByte<EBlendMode> BlendMode; UPROPERTY() uint8 bNormalCurvatureToRoughness:1; UPROPERTY() uint8 bOutputTranslucentVelocity:1; UPROPERTY() uint8 bRelaxRuntimeVirtualTextureRestrictions:1;
	UPROPERTY() uint8 bRelaxRuntimeVirtualTextureRestrictionsForOldContent:1; UPROPERTY() uint8 bScreenSpaceReflections:1; UPROPERTY() uint8 bSubstrateRoughnessTracking:1; UPROPERTY() uint8 bTangentSpaceNormal:1;
	UPROPERTY() uint8 bUseAlphaToCoverage:1; UPROPERTY() uint8 bUsedAsSpecialEngineMaterial:1; UPROPERTY() uint8 bUsedWithBeamTrails:1; UPROPERTY() uint8 bUsedWithClothing:1; UPROPERTY() uint8 bUsedWithEditorCompositing:1;
	UPROPERTY() uint8 bUsedWithGeometryCache:1; UPROPERTY() uint8 bUsedWithGeometryCollections:1; UPROPERTY() uint32 bUsedWithHairStrands:1; UPROPERTY() uint32 bUsedWithHeterogeneousVolumes:1;
	UPROPERTY() uint8 bUsedWithInstancedStaticMeshes:1; UPROPERTY() uint32 bUsedWithLidarPointCloud:1; UPROPERTY() uint8 bUsedWithMeshParticles:1; UPROPERTY() uint8 bUsedWithMorphTargets:1; UPROPERTY() uint32 bUsedWithNanite:1;
	UPROPERTY() uint8 bUsedWithNeuralNetworks:1; UPROPERTY() uint8 bUsedWithNiagaraMeshParticles:1; UPROPERTY() uint8 bUsedWithNiagaraRibbons:1; UPROPERTY() uint8 bUsedWithNiagaraSprites:1; UPROPERTY() uint8 bUsedWithParticleSprites:1;
	UPROPERTY() uint8 bUsedWithSkeletalMesh:1; UPROPERTY() uint8 bUsedWithSplineMeshes:1; UPROPERTY() uint8 bUsedWithStaticLighting:1; UPROPERTY() uint32 bUsedWithStaticMesh:1; UPROPERTY() uint32 bUsedWithVirtualHeightfieldMesh:1;
	UPROPERTY() uint32 bUsedWithVolumetricCloud:1; UPROPERTY() uint8 bUsedWithVoxels:1; UPROPERTY() uint32 bUsedWithWater:1; UPROPERTY() uint8 bUseEmissiveForDynamicAreaLighting:1; UPROPERTY() uint8 bUseHQForwardReflections:1;
	UPROPERTY() uint8 bUseLightmapDirectionality:1; UPROPERTY() uint8 bUseMaterialAttributes:1; UPROPERTY() uint8 bUsePlanarForwardReflections:1; UPROPERTY() uint8 bUsesDistortion:1; UPROPERTY() uint8 bUseTranslucencyVertexFog:1;
	UPROPERTY() uint8 bWriteOnlyAlpha:1; UPROPERTY() uint8 DitheredLODTransition:1; UPROPERTY() uint8 DitherOpacityMask:1; TMap<FName, TArray<UMaterialExpression*>> EditorParameters; UPROPERTY() int32 EditorPitch;
	UPROPERTY() int32 EditorX; UPROPERTY() int32 EditorY; UPROPERTY() int32 EditorYaw; UPROPERTY() TEnumAsByte<EMaterialDomain> MaterialDomain; TObjectPtr<class UMaterialGraph> MaterialGraph;
	UPROPERTY() float MaxWorldPositionOffsetDisplacement; UPROPERTY() int8 NeuralProfileId; UPROPERTY() int32 NumCustomizedUVs; UPROPERTY() float OpacityMaskClipValue;
	UPROPERTY() TObjectPtr<class UPhysicalMaterial> PhysicalMaterialMap; UPROPERTY() TObjectPtr<class UPhysicalMaterial> PhysMaterial; UPROPERTY() TObjectPtr<class UPhysicalMaterialMask> PhysMaterialMask;
	UPROPERTY() uint16 PreshaderGap; UPROPERTY() float RefractionDepthBias; UPROPERTY() TEnumAsByte<ERefractionMode> RefractionMethod; UPROPERTY() TArray<TObjectPtr<class UPhysicalMaterial>> RenderTracePhysicalMaterialOutputs;
	UPROPERTY() FName ResolutionRelativeToInput; UPROPERTY() FGuid StateId; UPROPERTY() uint8 StencilRefValue; UPROPERTY() float TranslucencyDirectionalLightingIntensity;
	UPROPERTY() TEnumAsByte<ETranslucencyLightingMode> TranslucencyLightingMode; UPROPERTY() float TranslucentBackscatteringExponent; UPROPERTY() float TranslucentDirectionalLightShadowQuality;
	UPROPERTY() float TranslucentLocalLightShadowQuality; UPROPERTY() FLinearColor TranslucentMultipleScatteringExtinction; UPROPERTY() float TranslucentSelfShadowDensityScale; UPROPERTY() float TranslucentSelfShadowSecondDensityScale;
	UPROPERTY() float TranslucentSelfShadowSecondOpacity; UPROPERTY() float TranslucentShadowDensityScale; UPROPERTY() float TranslucentShadowStartOffset; UPROPERTY() uint8 TwoSided:1; UPROPERTY() uint32 UsageFlagWarnings;
	UPROPERTY() FName UserSceneTexture; UPROPERTY() FIntPoint UserTextureDivisor; UPROPERTY() uint8 Wireframe:1; UPROPERTY() UE_DEPRECATED(5.0, "bIsMasked_DEPRECATED") uint8 bIsMasked_DEPRECATED:1;
	UE_DEPRECATED(5.0, "bRootNodeOverridesDefaultDistortion_DEPRECATED") uint8 bRootNodeOverridesDefaultDistortion_DEPRECATED:1; UPROPERTY() UE_DEPRECATED(5.0, "bUsedWithUI_DEPRECATED") uint8 bUsedWithUI_DEPRECATED:1;
	UPROPERTY() UE_DEPRECATED(5.0, "bUseFullPrecision_DEPRECATED") uint8 bUseFullPrecision_DEPRECATED:1; UPROPERTY() UE_DEPRECATED(5.0, "RefractionMode_DEPRECATED") TEnumAsByte<ERefractionMode> RefractionMode_DEPRECATED;
	static void AddReferencedObjects(UObject* InThis, FReferenceCollector& Collector); static void AllMaterialsCacheResourceShadersForRendering(bool bUpdateProgressDialog, bool bCacheAllRemainingShaders);
	static void DeclareConstructClasses(TArray<FTopLevelAssetPath>& OutConstructClasses, const UClass* SpecificSubclass); static bool FixFeatureLevelNodesForSM6(TArray<UMaterialExpression*> const& InExpressions);
	static void ForceNoCompilationInPostLoad(bool bForceNoCompilation); static EBlendMode GetBlendModeFromString(const TCHAR* InBlendModeStr); static const TCHAR* GetBlendModeString(EBlendMode InBlendMode);
	static UMaterial* GetDefaultMaterial(EMaterialDomain Domain); static UMaterialFunctionInterface* GetExpressionFunctionPointer(const UMaterialExpression* Expression);
	static bool GetExpressionParameterName(const UMaterialExpression* Expression, FName& OutName); static EMaterialShadingModel GetMaterialShadingModelFromString(const TCHAR* InMaterialShadingModelStr);
	static const TCHAR* GetMaterialShadingModelString(EMaterialShadingModel InMaterialShadingModel); static bool IsDynamicParameter(const UMaterialExpression* Expression); static bool IsParameter(const UMaterialExpression* Expression);
	static void NotifyCompilationFinished(UMaterialInterface* Material);
	virtual bool AddExpressionParameter(UMaterialExpression* Expression, TMap<FName, TArray<UMaterialExpression*>>& ParameterTypeMap); virtual FMaterialResource* AllocateResource();
	bool AttemptInsertNewGroupName(const FString& InNewName); virtual void BuildEditorParameterList(); virtual void CancelOutstandingCompilation(); bool CheckInValidStateForCompilation(FMaterialCompiler* Compiler) const;
	void FinishCacheUniformExpressions(); void GetAllExpressionsForCustomInterpolators(TArray<class UMaterialExpression*>& OutExpressions) const; TConstArrayView<TObjectPtr<UMaterialExpression>> GetExpressions() const;
	uint32 GetMaterialDecalResponse() const; TArrayView<const TObjectPtr<UPhysicalMaterial>> GetRenderTracePhysicalMaterialOutputs() const; void GetShaderTags(TArray<FName>& OutShaderTags) const;
	bool GetUsageByFlag(const EMaterialUsage Usage) const; FString GetUsageName(const EMaterialUsage Usage) const; bool HasAmbientOcclusionConnected() const; bool HasAnisotropyConnected() const;
	bool HasAnyExpressionsInMaterialAndFunctionsOfType() const; bool HasBaseColorConnected() const; bool HasDisplacementConnected() const; virtual bool HasDuplicateDynamicParameters(const UMaterialExpression* Expression);
	virtual bool HasDuplicateParameters(const UMaterialExpression* Expression); bool HasEmissiveColorConnected() const; bool HasFlippedCoordinates(); bool HasMetallicConnected() const; bool HasNormalConnected() const;
	bool HasPixelDepthOffsetConnected() const; bool HasRoughnessConnected() const; bool HasSpecularConnected() const; bool HasSubstrateFrontMaterialConnected() const; bool HasSurfaceThicknessConnected() const;
	bool HasVertexPositionOffsetConnected() const; bool IsCompilingOrHadCompileError(ERHIFeatureLevel::Type InFeatureLevel); bool IsDefaultMaterial() const; bool IsMobileSeparateTranslucencyEnabled() const;
	bool IsPostProcessMaterialOutputingAlpha() const; bool IsTextureForceRecompileCacheRessource(UTexture* Texture); bool IsUsageFlagDirty(EMaterialUsage Usage);
	bool NeedsSetMaterialUsage_Concurrent(bool& bOutHasUsage, const EMaterialUsage Usage) const; virtual void PropagateExpressionParameterChanges(const FName& ParameterName, const FMaterialParameterMetadata& Meta);
	virtual void PropagateExpressionParameterChanges(const UMaterialExpression* Parameter); void RebuildShadingModelField(); void ReleaseResources(); virtual bool RemoveExpressionParameter(UMaterialExpression* Expression);
	void SaveShaderStableKeys(const ITargetPlatform* TP); bool SetFontParameterValueEditorOnly(FName ParameterName, UFont* InFontValue, int32 InFontPage);
	bool SetMaterialUsage(bool& bNeedsRecompile, const EMaterialUsage Usage, UMaterialInterface* MaterialInstance); bool SetParameterValueEditorOnly(const FName& ParameterName, const FMaterialParameterMetadata& Meta);
	void SetRenderTracePhysicalMaterialOutputs(TArrayView<TObjectPtr<UPhysicalMaterial>> PhysicalMaterials); bool SetRuntimeVirtualTextureParameterValueEditorOnly(FName ParameterName, URuntimeVirtualTexture* InValue);
	bool SetScalarParameterValueEditorOnly(FName ParameterName, float InValue); void SetShadingModel(EMaterialShadingModel NewModel);
	bool SetSparseVolumeTextureParameterValueEditorOnly(FName ParameterName, USparseVolumeTexture* InValue);
	bool SetStaticComponentMaskParameterValueEditorOnly(FName ParameterName, bool R, bool G, bool B, bool A, FGuid OutExpressionGuid);
	bool SetStaticSwitchParameterValueEditorOnly(FName ParameterName, bool OutValue, FGuid OutExpressionGuid); bool SetTextureCollectionParameterValueEditorOnly(FName ParameterName, UTextureCollection* InValue);
	bool SetTextureParameterValueEditorOnly(FName ParameterName, UTexture* InValue); bool SetVectorParameterValueEditorOnly(FName ParameterName, FLinearColor InValue); void StartCacheUniformExpressions();
	bool SupportsShadingModelOverride() const; void UpdateCachedExpressionData(); virtual void UpdateExpressionDynamicParameters(const UMaterialExpression* Expression);
	virtual void UpdateExpressionParameterName(UMaterialExpression* Expression); void UpdateMaterialShaderCacheAndTextureReferences(); void UpdateTransientExpressionData(); bool UserRequestsConvertMaterialToSubstrateMaterial() const;
	virtual void AppendCompileStateDebugInfo(FStringBuilderBase& OutDebugInfo) const; virtual bool CastsRayTracedShadows() const; virtual bool CheckMaterialUsage(const EMaterialUsage Usage);
	virtual bool CheckMaterialUsage_Concurrent(const EMaterialUsage Usage) const; virtual int32 CompilePropertyEx(FMaterialCompiler* Compiler, const FGuid& AttributeID); virtual uint32 ComputeAllStateCRC() const;
	virtual void DumpDebugInfo(FOutputDevice& OutputDevice) const; virtual EBlendableLocation GetBlendableLocation(const UMaterial* Base) const; virtual int32 GetBlendablePriority(const UMaterial* Base) const;
	virtual EBlendMode GetBlendMode() const; virtual bool GetCastDynamicShadowAsMasked() const; virtual void GetDependencies(TSet<UMaterialInterface*>& Dependencies);
	virtual void GetDependentFunctions(TArray<class UMaterialFunctionInterface*>& DependentFunctions) const; virtual UMaterialEditorOnlyData* GetEditorOnlyData(); virtual const UMaterialEditorOnlyData* GetEditorOnlyData() const;
	virtual const UClass* GetEditorOnlyDataClass() const; virtual bool GetGroupSortPriority(const FString& InGroupName, int32& OutSortPriority) const;
	virtual void GetLightingGuidChain(bool bIncludeTextures, TArray<FGuid>& OutGuids) const; virtual const UMaterial* GetMaterial() const; virtual UMaterial* GetMaterial();
	virtual void GetMaterialInheritanceChain(FMaterialInheritanceChain& OutChain) const; virtual float GetMaxWorldPositionOffsetDisplacement() const; virtual UNeuralProfile* GetNeuralProfile_Internal() const;
	virtual float GetOpacityMaskClipValue() const;
	virtual bool GetParameterValue(EMaterialParameterType Type, const FMemoryImageMaterialParameterInfo& ParameterInfo, FMaterialParameterMetadata& OutValue, EMaterialGetParameterValueFlags Flags = EMaterialGetParameterValueFlags::Default) const;
	virtual UPhysicalMaterial* GetPhysicalMaterial() const; virtual UPhysicalMaterial* GetPhysicalMaterialFromMap(int32 Index) const; virtual UPhysicalMaterialMask* GetPhysicalMaterialMask() const;
	virtual bool GetRefractionSettings(float& OutBiasValue) const; virtual FMaterialRenderProxy* GetRenderProxy() const; virtual USpecularProfile* GetSpecularProfile_Internal(uint32 Index) const;
	virtual USubsurfaceProfile* GetSubsurfaceProfile_Internal() const; virtual USubsurfaceProfile* GetSubsurfaceProfileOverride_Internal() const; virtual USubsurfaceProfile* GetSubsurfaceProfileRoot_Internal() const;
	virtual USubsurfaceProfile* GetSubsurfaceProfileRoot_Internal(uint32 Index) const; virtual bool HasCustomizedUVs() const; virtual bool HasCustomPrimitiveData() const; virtual bool HasMeshPaintTexture() const;
	virtual bool HasPixelAnimation() const; virtual bool HasSubstrateRoughnessTracking() const; virtual bool HasVertexInterpolator() const; virtual bool IsCompatibleWithLumenCardSharing() const; virtual bool IsCompiling() const;
	virtual bool IsComplete() const; virtual bool IsDeferredDecal() const; virtual bool IsDisplacementFadeEnabled() const; virtual bool IsDitheredLODTransition() const; virtual bool IsMasked() const;
	virtual bool IsPostProcessMaterial() const; virtual bool IsShadingModelFromMaterialExpression() const; virtual bool IsTessellationEnabled() const; virtual bool IsThinSurface() const;
	virtual bool IsTranslucencyVelocityFromDepth() const; virtual bool IsTranslucencyWritingCustomDepth() const; virtual bool IsTranslucencyWritingFrontLayerTransparency() const; virtual bool IsTranslucencyWritingVelocity() const;
	virtual bool IsTwoSided() const; virtual bool IsUIMaterial() const; virtual bool IterateDependentFunctions(TFunctionRef<bool(UMaterialFunctionInterface*)> Predicate) const;
	virtual void LogMaterialsAndTextures(FOutputDevice& Ar, int32 Indent) const; virtual uint32 NumSpecularProfile_Internal() const; virtual uint32 NumSubsurfaceProfileRoot_Internal() const;
	virtual void OverrideTexture(const UTexture* InTextureToOverride, UTexture* OverrideTexture, ERHIFeatureLevel::Type InFeatureLevel); virtual void RecacheUniformExpressions(bool bRecreateUniformBuffer) const;
	virtual bool ShouldAlwaysEvaluateWorldPositionOffset() const; virtual bool ShouldForcePlanePreview(); virtual bool UpdateLightmassTextureTracking(); virtual bool WritesToRuntimeVirtualTexture() const;
protected:
	bool bCachingUniformExpressions; TArray<FMaterialResource> LoadedMaterialResources; TArray<FMaterialResource*> MaterialResources; TArray<FGuid> ReferencedTextureGuids; FThreadSafeBool ReleasedByRT;
	UPROPERTY() TEnumAsByte<EMaterialShadingModel> ShadingModel; UPROPERTY() FString UsedShadingModels;
	void RecursiveUpdateRealtimePreview(UMaterialExpression* InExpression, TArray<UMaterialExpression*>& InOutExpressionsToProcess);
};
