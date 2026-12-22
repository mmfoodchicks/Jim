#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "Misc/Guid.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceBasePropertyOverrides.h"
class ITargetPlatform; class UPhysicalMaterial; class URuntimeVirtualTexture; class USparseVolumeTexture; class UTexture; class UFont; class FMaterialInstanceResource; class UMaterialInstance; struct FScalarParameterAtlasInstanceData_Stub; struct FMaterialInstanceCachedData;
struct FScalarParameterValue { UE_STUB_STRUCT(FScalarParameterValue) typedef float ValueType; FScalarParameterValue(); UPROPERTY() FMaterialParameterInfo ParameterInfo; UPROPERTY() float ParameterValue; UPROPERTY() FGuid ExpressionGUID; bool operator==(const FScalarParameterValue& Other) const; bool operator!=(const FScalarParameterValue& Other) const; };
struct FVectorParameterValue { UE_STUB_STRUCT(FVectorParameterValue) typedef FLinearColor ValueType; FVectorParameterValue(); explicit FVectorParameterValue(const FMaterialParameterInfo& InParameterInfo, const FLinearColor& InValue = FLinearColor(ForceInit)); UPROPERTY() FMaterialParameterInfo ParameterInfo; UPROPERTY() FLinearColor ParameterValue; UPROPERTY() FGuid ExpressionGUID; bool operator==(const FVectorParameterValue& Other) const; bool operator!=(const FVectorParameterValue& Other) const; };
struct FTextureParameterValue { UE_STUB_STRUCT(FTextureParameterValue) typedef const UTexture* ValueType; FTextureParameterValue(); explicit FTextureParameterValue(const FMaterialParameterInfo& InParameterInfo, UTexture* InValue = nullptr); UPROPERTY() FMaterialParameterInfo ParameterInfo; UPROPERTY() TObjectPtr<class UTexture> ParameterValue; UPROPERTY() FGuid ExpressionGUID; bool operator==(const FTextureParameterValue& Other) const; bool operator!=(const FTextureParameterValue& Other) const; };
class UMaterialInstance : public UMaterialInterface
{
	UE_STUB_CLASS(UMaterialInstance, UMaterialInterface)
	UMaterialInstance(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get()); virtual ~UMaterialInstance();
	UPROPERTY() FMaterialInstanceBasePropertyOverrides BasePropertyOverrides; uint8 bCastDynamicShadowAsMasked:1; uint8 bCompatibleWithLumenCardSharing:1; bool bDisallowStaticParameterPermutations; uint8 bEnableDisplacementFade:1;
	uint8 bEnableTessellation:1; uint8 bHasPixelAnimation:1; UPROPERTY() uint8 bHasStaticPermutationResource:1; uint8 bIsShadingModelFromMaterialExpression:1; uint8 bIsThinSurface:1;
	UPROPERTY() TEnumAsByte<EBlendableLocation> BlendableLocationOverride; UPROPERTY() int32 BlendablePriorityOverride; TEnumAsByte<EBlendMode> BlendMode; uint8 bOutputTranslucentVelocity:1;
	UPROPERTY() uint8 bOverrideBlendableLocation:1; UPROPERTY() uint8 bOverrideBlendablePriority:1; UPROPERTY() uint8 bOverrideSpecularProfile:1; UPROPERTY() uint8 bOverrideSubsurfaceProfile:1; uint8 DitheredLODTransition:1;
	TArray<TSoftObjectPtr<UObject>> EnumerationObjects; float MaxWorldPositionOffsetDisplacement; float OpacityMaskClipValue; UPROPERTY() TObjectPtr<class UMaterialInterface> Parent;
	UPROPERTY() TObjectPtr<class UPhysicalMaterial> PhysicalMaterialMap; UPROPERTY() TObjectPtr<class UPhysicalMaterial> PhysMaterial; bool ReentrantFlag[2]; FMaterialInstanceResource* Resource;
	UPROPERTY() TArray<struct FScalarParameterValue> ScalarParameterValues; TObjectPtr<class USpecularProfile> SpecularProfileOverride; UPROPERTY() TArray<struct FTextureParameterValue> TextureParameterValues; uint8 TwoSided:1;
	UPROPERTY() TArray<struct FVectorParameterValue> VectorParameterValues; UPROPERTY() UE_DEPRECATED(5.0, "bOverrideBaseProperties_DEPRECATED") bool bOverrideBaseProperties_DEPRECATED;
	static void AddReferencedObjects(UObject* InThis, FReferenceCollector& Collector); static void AllMaterialsCacheResourceShadersForRendering(bool bUpdateProgressDialog, bool bCacheAllRemainingShaders);
	static void DeclareConstructClasses(TArray<FTopLevelAssetPath>& OutConstructClasses, const UClass* SpecificSubclass);
	virtual FMaterialResource* AllocatePermutationResource(); void BeginAllowCachingStaticParameterValues(); void EndAllowCachingStaticParameterValues(); bool Equivalent(const UMaterialInstance* CompareTo) const;
	void FinishCacheUniformExpressions() const; FString GetBasePropertyOverrideString() const; const FMaterialInstanceCachedData& GetCachedInstanceData() const; TSoftObjectPtr<UObject> GetEnumerationObject(int32 Index) const;
	bool GetParameterOverrideValue(EMaterialParameterType Type, const FMemoryImageMaterialParameterInfo& ParameterInfo, FMaterialParameterMetadata& OutValue) const; bool GetReentrantFlag(bool bIsInGameThread) const;
	FStaticParameterSet GetStaticParameters() const; virtual bool HasOverridenBaseProperties() const; bool HasStaticParameters() const; bool IsChildOf(const UMaterialInterface* Material) const; virtual bool IsRedundant() const;
	bool IsStaticPermutationAllowedForCandidateParent(UMaterialInterface* CandidateParent) const; void RemoveLayerParameterIndex(int32 Index); void SaveShaderStableKeys(const ITargetPlatform* TP);
	bool SetMaterialLayers(const FMaterialLayersFunctions& LayersValue); void SetReentrantFlag(const bool bValue, bool bIsInGameThread);
	void SetStaticSwitchParameterValueEditorOnly(const FMaterialParameterInfo& ParameterInfo, bool Value); void StartCacheUniformExpressions() const; void SwapLayerParameterIndices(int32 OriginalIndex, int32 NewIndex);
	virtual void UpdateCachedData(); void UpdateOverridableBaseProperties(); void ValidateStaticPermutationAllowed(); void ValidateTextureOverrides(ERHIFeatureLevel::Type InFeatureLevel) const;
	virtual void AppendCompileStateDebugInfo(FStringBuilderBase& OutDebugInfo) const; virtual bool CastsRayTracedShadows() const; virtual bool CheckMaterialUsage(const EMaterialUsage Usage);
	virtual bool CheckMaterialUsage_Concurrent(const EMaterialUsage Usage) const; virtual int32 CompilePropertyEx(FMaterialCompiler* Compiler, const FGuid& AttributeID); virtual void DumpDebugInfo(FOutputDevice& OutputDevice) const;
	virtual void GetAllParametersOfType(EMaterialParameterType Type, TMap<FMaterialParameterInfo, FMaterialParameterMetadata>& OutParameters) const; virtual EBlendableLocation GetBlendableLocation(const UMaterial* Base) const;
	virtual int32 GetBlendablePriority(const UMaterial* Base) const; virtual EBlendMode GetBlendMode() const; virtual bool GetCastDynamicShadowAsMasked() const; virtual bool GetCastShadowAsMasked() const;
	virtual void GetDependencies(TSet<UMaterialInterface*>& Dependencies); virtual void GetDependentFunctions(TArray<class UMaterialFunctionInterface*>& DependentFunctions) const; virtual float GetDiffuseBoost() const;
	virtual const UClass* GetEditorOnlyDataClass() const; virtual float GetEmissiveBoost() const; virtual float GetExportResolutionScale() const;
	virtual bool GetGroupSortPriority(const FString& InGroupName, int32& OutSortPriority) const; virtual void GetLightingGuidChain(bool bIncludeTextures, TArray<FGuid>& OutGuids) const; virtual UMaterial* GetMaterial();
	virtual const UMaterial* GetMaterial() const; virtual void GetMaterialInheritanceChain(FMaterialInheritanceChain& OutChain) const; virtual float GetMaxWorldPositionOffsetDisplacement() const;
	virtual float GetOpacityMaskClipValue() const;
	virtual bool GetParameterValue(EMaterialParameterType Type, const FMemoryImageMaterialParameterInfo& ParameterInfo, FMaterialParameterMetadata& OutValue, EMaterialGetParameterValueFlags Flags = EMaterialGetParameterValueFlags::Default) const;
	virtual UPhysicalMaterial* GetPhysicalMaterial() const; virtual UPhysicalMaterial* GetPhysicalMaterialFromMap(int32 Index) const; virtual UPhysicalMaterialMask* GetPhysicalMaterialMask() const;
	virtual void GetReferencedTexturesAndOverrides(TSet<const UTexture*>& InOutTextures) const; virtual bool GetRefractionSettings(float& OutBiasValue) const; virtual FMaterialRenderProxy* GetRenderProxy() const;
	virtual USpecularProfile* GetSpecularProfile_Internal(uint32 Index) const; virtual USpecularProfile* GetSpecularProfileOverride_Internal() const; virtual USubsurfaceProfile* GetSubsurfaceProfile_Internal() const;
	virtual USubsurfaceProfile* GetSubsurfaceProfileOverride_Internal() const; virtual USubsurfaceProfile* GetSubsurfaceProfileRoot_Internal() const; virtual USubsurfaceProfile* GetSubsurfaceProfileRoot_Internal(uint32 Index) const;
	virtual bool GetTextureCollectionParameterValue(const FHashedMaterialParameterInfo& ParameterInfo, UTextureCollection*& OutValue, bool bOveriddenOnly) const;
	virtual float GetTextureDensity(FName TextureName, const FMeshUVChannelInfo& UVChannelData) const;
	virtual bool GetTextureParameterValue(const FHashedMaterialParameterInfo& ParameterInfo, UTexture*& OutValue, bool bOveriddenOnly) const; virtual bool GetUserSceneTextureOverride(FName& InOutName) const;
	virtual bool HasCustomizedUVs() const; virtual bool HasCustomPrimitiveData() const; virtual bool HasMeshPaintTexture() const; virtual bool HasPixelAnimation() const; virtual bool HasSubstrateRoughnessTracking() const;
	virtual bool HasVertexInterpolator() const; virtual bool IsCompatibleWithLumenCardSharing() const; virtual bool IsCompiling() const; virtual bool IsComplete() const; virtual bool IsDeferredDecal() const;
	virtual bool IsDependent(UMaterialInterface* TestDependency); virtual bool IsDisplacementFadeEnabled() const; virtual bool IsDitheredLODTransition() const; virtual bool IsMasked() const; virtual bool IsPostProcessMaterial() const;
	virtual bool IsShadingModelFromMaterialExpression() const; virtual bool IsTessellationEnabled() const; virtual bool IsThinSurface() const; virtual bool IsTranslucencyVelocityFromDepth() const;
	virtual bool IsTranslucencyWritingVelocity() const; virtual bool IsTwoSided() const; virtual bool IsUIMaterial() const; virtual bool IterateDependentFunctions(TFunctionRef<bool(UMaterialFunctionInterface*)> Predicate) const;
	virtual void LogMaterialsAndTextures(FOutputDevice& Ar, int32 Indent) const; virtual uint32 NumSpecularProfile_Internal() const; virtual uint32 NumSubsurfaceProfileRoot_Internal() const;
	virtual void OverrideTexture(const UTexture* InTextureToOverride, UTexture* OverrideTexture, ERHIFeatureLevel::Type InFeatureLevel); virtual void RecacheUniformExpressions(bool bRecreateUniformBuffer) const;
	virtual bool ShouldAlwaysEvaluateWorldPositionOffset() const; virtual bool UpdateLightmassTextureTracking(); virtual bool WritesToRuntimeVirtualTexture() const;
protected:
	bool bCachingUniformExpressions; bool bResourceCreated; TArray<FMaterialResource> LoadedMaterialResources; TArray<FGuid> ReferencedTextureGuids; TArray<FMaterialResource*> StaticPermutationMaterialResources;
	void CopyMaterialInstanceParameters(UMaterialInterface* Source); void CopyMaterialUniformParametersInternal(UMaterialInterface* Source);
	void GetTextureCollectionExpressionValues(const FMaterialResource* MaterialResource, TArray<UTextureCollection*>& OutTextureCollections) const;
	void GetTextureExpressionValues(const FMaterialResource* MaterialResource, TArray<UTexture*>& OutTextures, TArray<TArray<int32>>* OutIndices, bool bIncludeTextureCollections) const; void InitResources();
	void PropagateDataToMaterialProxy(); void ReserveParameterValuesInternal(EMaterialParameterType Type, int32 Capacity);
	void SetFontParameterValueInternal(const FMaterialParameterInfo& ParameterInfo, UFont* FontValue, int32 FontPage);
	void SetParameterCollectionParameterValueInternal(const FMaterialParameterInfo& ParameterInfo, UMaterialParameterCollection* Value); bool SetParentInternal(UMaterialInterface* NewParent, bool RecacheShaders);
	void SetRuntimeVirtualTextureParameterValueInternal(const FMaterialParameterInfo& ParameterInfo, URuntimeVirtualTexture* Value); bool SetScalarParameterByIndexInternal(int32 ParameterIndex, float Value);
	void SetSparseVolumeTextureParameterValueInternal(const FMaterialParameterInfo& ParameterInfo, USparseVolumeTexture* Value);
	void SetTextureCollectionParameterValueInternal(const FMaterialParameterInfo& ParameterInfo, UTextureCollection* Value); void SetTextureParameterValueInternal(const FMaterialParameterInfo& ParameterInfo, UTexture* Value);
	bool SetVectorParameterByIndexInternal(int32 ParameterIndex, FLinearColor Value); void SetVectorParameterValueInternal(const FMaterialParameterInfo& ParameterInfo, FLinearColor Value); void UpdateParameterNames();
	bool UpdateParameters();
};
