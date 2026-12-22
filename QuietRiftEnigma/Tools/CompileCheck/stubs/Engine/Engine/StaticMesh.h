#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "UObject/Object.h"
#include "UObject/ScriptMacros.h"
#include "Misc/Guid.h"
#include "Engine/EngineTypes.h"
#include "Interfaces/Interface_AssetUserData.h"
#include "Interfaces/Interface_CollisionDataProvider.h"
#include "Interfaces/Interface_AsyncCompilation.h"
#include "RenderCommandFence.h"
#include "SceneTypes.h"
#include "PerPlatformProperties.h"
#include "PerQualityLevelProperties.h"
#include "MeshUVChannelInfo.h"
#include "MeshReductionSettings.h"
#include "Engine/StaticMeshSourceData.h"
#include "Engine/StreamableRenderAsset.h"
#include "StubAssetTypes.h"
// forward declarations: found by compiling alone
struct FStaticMeshSourceModel;
class IConsoleVariable; class UNavCollisionBase; class ITargetPlatform; class FVTableHelper;
class UAssetUserData; class UBodySetup; class UMaterialInterface; class UNavCollisionBase; class UPackage; class UStaticMeshComponent; class UStaticMeshDescription; class UStaticMeshSocket; class UStaticMesh; class FStaticMeshRenderData; class FSpeedTreeWind; class UAssetImportData; class UThumbnailInfo; class UFoliageType_InstancedStaticMesh; class FStaticMeshCompilingManager; class FStaticMeshAsyncBuildTask;
struct FMeshDescription; struct FStaticMeshLODResources; struct FStaticMeshSectionAreaWeightedTriangleSampler; struct FAnalyticsEventAttribute; struct FStaticMeshDescriptionBulkData;
enum EImportStaticMeshVersion : int { BeforeImportStaticMeshVersionWasAdded, RemoveStaticMeshSkinxxWorkflow, StaticMeshVersionPlusOne, LastVersion = StaticMeshVersionPlusOne - 1 };
struct FStaticMeshOptimizationSettings
{
	UE_STUB_STRUCT(FStaticMeshOptimizationSettings)
	FStaticMeshOptimizationSettings();
};
struct FMeshSectionInfo
{
	UE_STUB_STRUCT(FMeshSectionInfo)
	FMeshSectionInfo(); FMeshSectionInfo(int32 InMaterialIndex);
	UPROPERTY() bool bAffectDistanceFieldLighting; UPROPERTY() bool bCastShadow; UPROPERTY() bool bEnableCollision; UPROPERTY() bool bForceOpaque; UPROPERTY() bool bVisibleInRayTracing; UPROPERTY() int32 MaterialIndex;
};
struct FMeshSectionInfoMap
{
	UE_STUB_STRUCT(FMeshSectionInfoMap)
	UPROPERTY() TMap<uint32, FMeshSectionInfo> Map;
	bool AnySectionHasCollision(int32 LodIndex) const; void Clear(); void CopyFrom(const FMeshSectionInfoMap& Other); FMeshSectionInfo Get(int32 LODIndex, int32 SectionIndex) const; int32 GetSectionNumber(int32 LODIndex) const;
	bool IsValidSection(int32 LODIndex, int32 SectionIndex) const; void Remove(int32 LODIndex, int32 SectionIndex); void Serialize(FArchive& Ar); void Set(int32 LODIndex, int32 SectionIndex, FMeshSectionInfo Info);
};
struct FAssetEditorOrbitCameraPosition { UE_STUB_STRUCT(FAssetEditorOrbitCameraPosition) FAssetEditorOrbitCameraPosition(); UPROPERTY() bool bIsSet; UPROPERTY() FVector CamOrbitPoint; UPROPERTY() FVector CamOrbitZoom; UPROPERTY() FRotator CamOrbitRotation; };
struct FMaterialRemapIndex { UE_STUB_STRUCT(FMaterialRemapIndex) FMaterialRemapIndex(); FMaterialRemapIndex(uint32 VersionKey, TArray<int32>& RemapArray); UPROPERTY() uint32 ImportVersionKey; UPROPERTY() TArray<int32> MaterialRemap; };
struct FStaticMaterial
{
	UE_STUB_STRUCT(FStaticMaterial)
	FStaticMaterial();
#if WITH_EDITORONLY_DATA
	FStaticMaterial(class UMaterialInterface* InMaterialInterface, FName InMaterialSlotName = NAME_None, FName InImportedMaterialSlotName = NAME_None, UMaterialInterface* InOverlayMaterialInterface = nullptr);
#else
	FStaticMaterial(class UMaterialInterface* InMaterialInterface, FName InMaterialSlotName = NAME_None, FName InImportedMaterialSlotName = NAME_None, UMaterialInterface* InOverlayMaterialInterface = nullptr);
#endif
	friend FArchive& operator<<(FArchive& Ar, FStaticMaterial& Elem); friend bool operator==(const FStaticMaterial& LHS, const FStaticMaterial& RHS); friend bool operator==(const FStaticMaterial& LHS, const UMaterialInterface& RHS); friend bool operator==(const UMaterialInterface& LHS, const FStaticMaterial& RHS);
	UPROPERTY() TObjectPtr<class UMaterialInterface> MaterialInterface; UPROPERTY() FName MaterialSlotName; UPROPERTY() FName ImportedMaterialSlotName; UPROPERTY() FMeshUVChannelInfo UVChannelData; UPROPERTY() TObjectPtr<class UMaterialInterface> OverlayMaterialInterface;
};
class UStaticMesh : public UStreamableRenderAsset, public IInterface_CollisionDataProvider, public IInterface_AssetUserData, public IInterface_AsyncCompilation
{
	UE_STUB_CLASS(UStaticMesh, UStreamableRenderAsset)
	UStaticMesh(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get()); virtual ~UStaticMesh();
	DECLARE_MULTICAST_DELEGATE_OneParam(FOnPreMeshBuild, UStaticMesh*); DECLARE_MULTICAST_DELEGATE_OneParam(FOnPostMeshBuild, UStaticMesh*); DECLARE_EVENT_OneParam(UStaticMesh, FOnExtendedBoundsChanged, const FBoxSphereBounds&); DECLARE_EVENT(UStaticMesh, FOnMeshChanged);
	struct FBuildMeshDescriptionsLODParams { FBuildMeshDescriptionsLODParams(); bool bUseHighPrecisionTangentBasis; bool bUseFullPrecisionUVs; bool bUseBackwardsCompatibleF16TruncUVs; };
	struct FBuildMeshDescriptionsParams { FBuildMeshDescriptionsParams(); bool bMarkPackageDirty; bool bUseHashAsGuid; bool bBuildSimpleCollision; bool bCommitMeshDescription; bool bFastBuild; bool bAllowCpuAccess; TArray<FBuildMeshDescriptionsLODParams> PerLODOverrides; };
	struct FBuildParameters { FBuildParameters(); FBuildParameters(bool bInSilent); bool bInSilent; TArray<FText>* OutErrors; bool bInEnforceLightmapRestrictions; bool bInRebuildUVChannelData; };
	struct FCommitMeshDescriptionParams { bool bMarkPackageDirty; bool bUseHashAsGuid; };
	UPROPERTY() TObjectPtr<class UAssetImportData> AssetImportData; TUniquePtr<FStaticMeshAsyncBuildTask> AsyncTask; UPROPERTY() uint8 bAllowCPUAccess:1; UPROPERTY() uint8 bAutoComputeLODScreenSize:1;
	UPROPERTY() bool bCustomizedCollision; UPROPERTY() uint8 bDoFastBuild:1; UPROPERTY() uint8 bGenerateMeshDistanceField:1; UPROPERTY() uint8 bHasNavigationData:1; uint8 bRequiresLODDistanceConversion:1;
	uint8 bRequiresLODScreenSizeConversion:1; UPROPERTY() uint8 bSupportGpuUniformlyDistributedSampling:1; UPROPERTY() uint8 bSupportPhysicalMaterialMasks:1; UPROPERTY() uint8 bSupportRayTracing:1;
	UPROPERTY() uint8 bSupportUniformlyDistributedSampling:1; FGuid BuildCacheAutomationTestGuid; UPROPERTY() TObjectPtr<class UStaticMesh> ComplexCollisionMesh; UPROPERTY() float DistanceFieldSelfShadowBias;
	UPROPERTY() FAssetEditorOrbitCameraPosition EditorCameraPosition; UPROPERTY() FBoxSphereBounds ExtendedBounds; UPROPERTY() int32 ImportVersion; UPROPERTY() int32 LightMapCoordinateIndex; UPROPERTY() int32 LightMapResolution;
	UPROPERTY() int32 LODForCollision; UPROPERTY() FName LODGroup; UPROPERTY() TArray<FMaterialRemapIndex> MaterialRemapIndexPerImportVersion; UPROPERTY() int32 MeshPaintTextureCoordinateIndex;
	UPROPERTY() int32 MeshPaintTextureResolution; UPROPERTY() FPerPlatformInt MinLOD; UPROPERTY() FPerQualityLevelInt MinQualityLevelLOD; UPROPERTY() FVector NegativeBoundsExtension; UPROPERTY() FPerPlatformInt NumStreamedLODs;
	FOnExtendedBoundsChanged OnExtendedBoundsChanged; FOnMeshChanged OnMeshChanged; UPROPERTY() FVector PositiveBoundsExtension; FRenderCommandFence ReleaseResourcesFence;
	UPROPERTY() TArray<TObjectPtr<class UStaticMeshSocket>> Sockets; TSharedPtr<class FSpeedTreeWind> SpeedTreeWind; UPROPERTY() TObjectPtr<class UThumbnailInfo> ThumbnailInfo;
	UPROPERTY() UE_DEPRECATED(5.0, "bStripComplexCollisionForConsole_DEPRECATED") uint8 bStripComplexCollisionForConsole_DEPRECATED:1;
	UPROPERTY() UE_DEPRECATED(5.0, "EditableMesh_DEPRECATED") TObjectPtr<class UObject> EditableMesh_DEPRECATED; UPROPERTY() UE_DEPRECATED(5.0, "Materials_DEPRECATED") TArray<TObjectPtr<UMaterialInterface>> Materials_DEPRECATED;
	UPROPERTY() UE_DEPRECATED(5.0, "SourceFilePath_DEPRECATED") FString SourceFilePath_DEPRECATED; UPROPERTY() UE_DEPRECATED(5.0, "SourceFileTimestamp_DEPRECATED") FString SourceFileTimestamp_DEPRECATED;
	static void BatchBuild(const TArray<UStaticMesh*>& InStaticMeshes, bool bInSilent = true, TFunction<bool(UStaticMesh*)> InProgressCallback = nullptr, TArray<FText>* OutErrors = nullptr);
	static void BatchBuild(const TArray<UStaticMesh*>& InStaticMeshes, const FBuildParameters& BuildParameters, TFunction<bool(UStaticMesh*)> InProgressCallback = nullptr); static void CancelAllPendingStreamingActions();
	static void CheckLightMapUVs(UStaticMesh* InStaticMesh, TArray<FString>& InOutAssetsWithMissingUVSets, TArray<FString>& InOutAssetsWithBadUVSets, TArray<FString>& InOutAssetsWithValidUVSets, bool bInVerbose);
	static float ComputeLODScreenSize(int32 LODIndex, float PreviousLODScreenSize); UFUNCTION() static UStaticMeshDescription* CreateStaticMeshDescription(UObject* Outer);
	static void DeclareConstructClasses(TArray<FTopLevelAssetPath>& OutConstructClasses, const UClass* SpecificSubclass); static FName GetAssetImportDataMemberName(); static FName GetAutoComputeLODScreenSizeMemberName();
	static FName GetBodySetupName(); static FName GetLightMapCoordinateIndexName(); static FName GetLightMapResolutionName(); static FName GetLODGroupMemberName(); static void GetLODGroups(TArray<FName>& OutLODGroups);
	static void GetLODGroupsDisplayNames(TArray<FText>& OutLODGroupsDisplayNames); static FName GetLODPathName(const UStaticMesh* Mesh, int32 LODIndex); static FName GetNaniteSettingsMemberName();
	static FName GetNegativeBoundsExtensionName(); static FStaticMeshRenderData& GetPlatformStaticMeshRenderData(UStaticMesh* Mesh, const ITargetPlatform* Platform); static FName GetPositiveBoundsExtensionName();
	static FName GetQualityLevelMinLODMemberName(); static FName GetRayTracingProxySettingsMemberName(); static FName GetSectionInfoMapName(); static FName GetStaticMaterialsName(); static FName GetSupportRayTracingMemberName();
	static FName GetThumbnailInfoMemberName(); static void OnLodStrippingQualityLevelChanged(IConsoleVariable* Variable); static void RegisterMeshAttributes(FMeshDescription& MeshDescription);
	static void RemoveUnusedMaterialSlots(UStaticMesh* StaticMesh);
	UFUNCTION() FName AddMaterial(UMaterialInterface* Material); void AddMaterialRemapIndex(const FMaterialRemapIndex& Index); UFUNCTION() void AddSocket(UStaticMeshSocket* Socket); FStaticMeshSourceModel& AddSourceModel();
	bool AddUVChannel(int32 LODIndex); bool AreRenderingResourcesInitialized() const; void BroadcastNavCollisionChange(); void Build(const FBuildParameters& BuildParameters);
	void Build(bool bInSilent = true, TArray<FText>* OutErrors = nullptr); void BuildFromMeshDescription(const FMeshDescription& MeshDescription, FStaticMeshLODResources& LODResources);
	bool BuildFromMeshDescriptions(const TArray<const FMeshDescription*>& MeshDescriptions, const FBuildMeshDescriptionsParams& Params = FBuildMeshDescriptionsParams());
	UFUNCTION() void BuildFromStaticMeshDescriptions(const TArray<UStaticMeshDescription*>& StaticMeshDescriptions, bool bBuildSimpleCollision = false, bool bFastBuild = true); void CacheDerivedData(); void CalculateExtendedBounds();
	bool CanLODsShareStaticLighting() const; bool CanMeshPaintTextureColors() const; void ClearCachedNaniteAssemblyReferences(); void ClearHiResMeshDescription(); void ClearMeshDescription(int32 LodIndex); void ClearMeshDescriptions();
	bool CloneHiResMeshDescription(FMeshDescription& OutMeshDescription) const; bool CloneMeshDescription(int32 LodIndex, FMeshDescription& OutMeshDescription) const;
	void CommitHiResMeshDescription(const FCommitMeshDescriptionParams& Params); void CommitMeshDescription(int32 LodIndex, const FCommitMeshDescriptionParams& Params); void CreateBodySetup();
	FMeshDescription* CreateHiResMeshDescription(FMeshDescription MeshDescription); FMeshDescription* CreateHiResMeshDescription(); FMeshDescription* CreateMeshDescription(int32 LodIndex, FMeshDescription MeshDescription);
	FMeshDescription* CreateMeshDescription(int32 LodIndex); void CreateNavCollision(const bool bIsUpdate = false); void EnforceLightmapRestrictions(bool bUseRenderData);
	void ExportStaticMeshLOD(const FStaticMeshLODResources& InLODResources, FMeshDescription& OutMeshDescription) const; UFUNCTION() UStaticMeshSocket* FindSocket(FName InSocketName) const; void GenerateLodsInPackage();
	class UAssetImportData* GetAssetImportData() const; bool GetAutoComputeLODScreenSize() const; UBodySetup* GetBodySetup() const; UFUNCTION() FBox GetBoundingBox() const; UFUNCTION() FBoxSphereBounds GetBounds() const;
	int64 GetBuildRequiredMemoryEstimate() const; const TArray<TObjectPtr<UStaticMesh>>& GetCachedNaniteAssemblyReferences() const; bool GetCustomizedCollision() const; int32 GetDefaultMinLOD() const;
	const FAssetEditorOrbitCameraPosition& GetEditorCameraPosition() const; bool GetEnableLODStreaming(const ITargetPlatform* TargetPlatform) const; const FBoxSphereBounds& GetExtendedBounds() const;
	FMeshDescription* GetHiResMeshDescription() const; FStaticMeshSourceModel& GetHiResSourceModel(); const FStaticMeshSourceModel& GetHiResSourceModel() const; int32 GetImportVersion() const; bool GetLegacyTangentScaling() const;
	const FGuid& GetLightingGuid() const; int32 GetLightMapCoordinateIndex() const; int32 GetLightMapResolution() const; float GetLightmapUVDensity() const; int32 GetLightmapUVVersion() const;
	const FStaticMeshLODResources& GetLODForExport(int32 LODIndex) const; FName GetLODGroup() const; UFUNCTION() UMaterialInterface* GetMaterial(int32 MaterialIndex) const;
	FBox GetMaterialBox(int32 MaterialIndex, const FTransform& Transform) const; UFUNCTION() int32 GetMaterialIndex(FName MaterialSlotName) const;
	int32 GetMaterialIndexFromImportedMaterialSlotName(FName ImportedMaterialSlotName) const; const TArray<FMaterialRemapIndex>& GetMaterialRemapIndexPerImportVersion() const; FMeshDescription* GetMeshDescription(int32 LodIndex) const;
	UFUNCTION() int32 GetMinimumLODForPlatform(const FName& PlatformName) const; UFUNCTION() void GetMinimumLODForPlatforms(TMap<FName, int32>& PlatformMinimumLODs) const;
	UFUNCTION() int32 GetMinimumLODForQualityLevel(const FName& QualityLevel) const; UFUNCTION() void GetMinimumLODForQualityLevels(TMap<FName, int32>& QualityLevelMinimumLODs) const; const FPerPlatformInt& GetMinLOD() const;
	UFUNCTION() void GetMinLODForQualityLevels(TMap<EPerQualityLevels, int32>& QualityLevelMinimumLODs, int32& Default) const; int32 GetMinLODIdx(bool bForceLowestLODIdx = false) const; UNavCollisionBase* GetNavCollision() const;
	FBox GetNavigationBounds(const FTransform& LocalToWorld) const; const FVector& GetNegativeBoundsExtension() const; UFUNCTION() int32 GetNumLODs() const; int32 GetNumNaniteTriangles() const; int32 GetNumNaniteVertices() const;
	UFUNCTION() int32 GetNumSections(int32 InLOD) const; int32 GetNumSectionsWithCollision() const; int32 GetNumSourceModels() const; int32 GetNumTexCoords(int32 LODIndex) const; UFUNCTION() int32 GetNumTriangles(int32 LODIndex) const;
	int32 GetNumUVChannels(int32 LODIndex) const; UFUNCTION() int32 GetNumVertices(int32 LODIndex) const; FOnExtendedBoundsChanged& GetOnExtendedBoundsChanged(); FOnMeshChanged& GetOnMeshChanged();
	FMeshSectionInfoMap& GetOriginalSectionInfoMap(); const FMeshSectionInfoMap& GetOriginalSectionInfoMap() const; const FVector& GetPositiveBoundsExtension() const; const FPerQualityLevelInt& GetQualityLevelMinLOD() const;
	FMeshReductionSettings GetReductionSettings(int32 LODIndex) const; const FStaticMeshRenderData* GetRenderData() const; FStaticMeshRenderData* GetRenderData(); bool GetRequiresLODDistanceConversion() const;
	bool GetRequiresLODScreenSizeConversion() const; FMeshSectionInfoMap& GetSectionInfoMap(); const FMeshSectionInfoMap& GetSectionInfoMap() const;
	UFUNCTION() TArray<UStaticMeshSocket*> GetSocketsByTag(const FString& InSocketTag) const; FStaticMeshSourceModel& GetSourceModel(int32 Index); const FStaticMeshSourceModel& GetSourceModel(int32 Index) const;
	const TArray<FStaticMeshSourceModel>& GetSourceModels() const; UFUNCTION() const TArray<FStaticMaterial>& GetStaticMaterials() const; TArray<FStaticMaterial>& GetStaticMaterials();
	UFUNCTION() UStaticMeshDescription* GetStaticMeshDescription(int32 LODIndex); UThumbnailInfo* GetThumbnailInfo() const;
	void GetUsedMaterials(TArray<UMaterialInterface*>& OutMaterials, TFunctionRef<UMaterialInterface*(int32)> OverrideMaterial) const; const FMeshUVChannelInfo* GetUVChannelData(int32 MaterialIndex) const;
	void GetVertexColorData(TMap<FVector3f, FColor>& VertexColorData); bool HasAnyDependenciesCompiling() const; bool HasCachedNaniteAssemblyReferences() const; bool HasValidNaniteData() const;
	bool HasValidRenderData(bool bCheckLODForVerts = true, int32 LODIndex = INDEX_NONE) const; virtual void InitResources(); bool InsertUVChannel(int32 LODIndex, int32 UVChannelIndex); bool IsAsyncTaskComplete() const;
	bool IsBuiltAtRuntime() const; bool IsHiResMeshDescriptionValid() const; UFUNCTION() bool IsLODScreenSizeAutoComputed() const; bool IsMeshDescriptionValid(int32 LodIndex) const; bool IsMinLodQualityLevelEnable() const;
	bool IsNaniteAssembly() const; bool IsNaniteEnabled() const; bool IsNaniteForceEnabled() const; bool IsNaniteLandscape() const; bool IsNavigationRelevant() const; bool IsReductionActive(int32 LODIndex) const;
	bool IsSourceModelValid(int32 Index) const; bool LoadHiResMeshDescription(FMeshDescription& OutMeshDescription) const; void MarkAsNotHavingNavigationData(); bool ModifyAllMeshDescriptions(bool bAlwaysMarkDirty = true);
	bool ModifyHiResMeshDescription(bool bAlwaysMarkDirty = true); bool ModifyMeshDescription(int32 LodIndex, bool bAlwaysMarkDirty = true); FStaticMeshSourceModel&& MoveHiResSourceModel();
	TArray<FStaticMeshSourceModel>&& MoveSourceModels(); void NotifyNaniteSettingsChanged(); void NotifyRayTracingProxySettingsChanged(); FOnPostMeshBuild& OnPostMeshBuild(); FOnPreMeshBuild& OnPreMeshBuild();
	void PrepareDerivedDataForActiveTargetPlatforms(); void RecacheNaniteAssemblyReferences(bool bWaitForAsyncCompile = true); void RecreateNavCollision(); virtual void ReleaseResources();
	UFUNCTION() void RemoveSocket(UStaticMeshSocket* Socket); void RemoveSourceModel(int32 Index); bool RemoveUVChannel(int32 LODIndex, int32 UVChannelIndex); void RemoveVertexColors(); void RequestUpdateCachedRenderState() const;
	void SetAssetImportData(UAssetImportData* InAssetImportData); void SetAutoComputeLODScreenSize(bool bShouldCompute); void SetBodySetup(UBodySetup* InBodySetup); void SetCustomizedCollision(bool bInCustomizedCollision);
	bool SetCustomLOD(const UStaticMesh* SourceStaticMesh, int32 LodIndex, const FString& SourceDataFilename); void SetEditorCameraPosition(const FAssetEditorOrbitCameraPosition& Position);
	void SetExtendedBounds(const FBoxSphereBounds& InExtendedBounds); void SetHiResSourceModel(FStaticMeshSourceModel&& SourceModel); void SetImportVersion(int32 Version); void SetIsBuiltAtRuntime(bool InIsBuiltAtRuntime);
	void SetLegacyTangentScaling(bool bInUseLegacyTangentScaling); void SetLightingGuid(const FGuid& InLightingGuid); void SetLightMapCoordinateIndex(int32 InLightMapCoordinateIndex);
	void SetLightMapResolution(int32 InLightMapResolution); void SetLightmapUVDensity(float InLightmapUVDensity); void SetLODGroup(FName NewGroup, bool bRebuildImmediately = true, bool bAllowModify = true);
	void SetLODGroup_Unsafe(FName InLODGroup); UFUNCTION() void SetMaterial(int32 MaterialIndex, UMaterialInterface* NewMaterial); UFUNCTION() void SetMinimumLODForPlatform(const FName& PlatformName, int32 InMinLOD);
	UFUNCTION() void SetMinimumLODForPlatforms(const TMap<FName, int32>& PlatformMinimumLODs); void SetMinLOD(FPerPlatformInt InMinLOD);
	UFUNCTION() void SetMinLODForQualityLevels(const TMap<EPerQualityLevels, int32>& QualityLevelMinimumLODs, int32 Default); void SetMinLODIdx(int32 InMinLOD); void SetNavCollision(UNavCollisionBase*);
	void SetNegativeBoundsExtension(FVector InNegativeBoundsExtension); UFUNCTION() void SetNumSourceModels(int32 Num); void SetPositiveBoundsExtension(FVector InPositiveBoundsExtension);
	void SetQualityLevelMinLOD(FPerQualityLevelInt InMinLOD); void SetRenderData(TUniquePtr<class FStaticMeshRenderData>&& InRenderData); void SetRequiresLODDistanceConversion(bool bRequiresConversion);
	void SetRequiresLODScreenSizeConversion(bool bRequiresConversion); void SetSourceModels(TArray<FStaticMeshSourceModel>&& SourceModels); UFUNCTION() void SetStaticMaterials(const TArray<FStaticMaterial>& InStaticMaterials);
	void SetThumbnailInfo(UThumbnailInfo* InThumbnailInfo); void SetVertexColorData(const TMap<FVector3f, FColor>& VertexColorData); bool TryCancelAsyncTasks(); void UpdateUVChannelData(bool bRebuildAll);
	virtual int32 CalcCumulativeLODSize(int32 NumLODs) const; virtual bool DoesMipDataExist(const int32 MipIndex) const; virtual EStreamableRenderAssetType GetRenderAssetType() const;
	virtual bool HasPendingRenderResourceInitialization() const; virtual bool StreamIn(int32 NewMipCount, bool bHighPrio); virtual bool StreamOut(int32 NewMipCount); virtual bool ContainsPhysicsTriMeshData(bool InUseAllTriData) const;
	virtual void GetMeshId(FString& OutMeshId); virtual bool GetPhysicsTriMeshData(FTriMeshCollisionData* CollisionData, bool InUseAllTriData);
	virtual bool GetTriMeshSizeEstimates(FTriMeshCollisionDataEstimates& OutTriMeshEstimates, bool bInUseAllTriData) const; virtual bool PollAsyncPhysicsTriMeshData(bool InUseAllTriData) const; virtual bool WantsNegXTriMesh();
	virtual void AddAssetUserData(UAssetUserData* InUserData); virtual const TArray<UAssetUserData*>* GetAssetUserDataArray() const; virtual UAssetUserData* GetAssetUserDataOfClass(TSubclassOf<UAssetUserData> InUserDataClass);
	virtual void RemoveUserDataOfClass(TSubclassOf<UAssetUserData> InUserDataClass); virtual bool IsCompiling() const;
protected:
	UPROPERTY() TArray<TObjectPtr<UStaticMesh>> AssemblyReferenceCache; bool bCleanUpRedundantMaterialPostLoad; bool bIsInPostEditChange; UPROPERTY() TObjectPtr<class UBodySetup> BodySetup; UPROPERTY() uint8 bUseLegacyTangentScaling:1;
	TOptional<FBoxSphereBounds> CachedMeshDescriptionBounds; FGuid LightingGuid; float LightmapUVDensity; int32 LightmapUVVersion; FCriticalSection MaterialsInfoCriticalSection; UPROPERTY() TObjectPtr<UNavCollisionBase> NavCollision;
	FMeshSectionInfoMap OriginalSectionInfoMap; FOnPostMeshBuild PostMeshBuild; FOnPreMeshBuild PreMeshBuild; TUniquePtr<class FStaticMeshRenderData> RenderData; FMeshSectionInfoMap SectionInfoMap;
	UPROPERTY() TArray<FStaticMeshSourceModel> SourceModels; UPROPERTY() TArray<FStaticMaterial> StaticMaterials;
};
