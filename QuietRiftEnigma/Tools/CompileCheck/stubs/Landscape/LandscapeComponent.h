#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "Components/PrimitiveComponent.h"
class ALandscape; class ALandscapeProxy; class UHierarchicalInstancedStaticMeshComponent; class ULandscapeComponent; class ULandscapeHeightfieldCollisionComponent; class ULandscapeInfo; class ULandscapeLayerInfoObject; class ULandscapeSplinesComponent; class UMaterialInterface; class UPhysicalMaterial; class URuntimeVirtualTexture; class USplineComponent; class UTexture; class UTextureRenderTarget2D; class UMaterialInstance; class UMaterialInstanceConstant; class UMaterialInstanceDynamic; class UTexture2D;
// Only the members a level tool is likely to touch are declared; the page lists many more.
class ULandscapeComponent : public UPrimitiveComponent
{
	UE_STUB_CLASS(ULandscapeComponent, UPrimitiveComponent)
	ULandscapeComponent(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	FBox CachedLocalBox; UPROPERTY() int32 CollisionMipLevel; int32 ComponentSizeQuads; UPROPERTY() int32 ForcedLOD; FVector4 HeightmapScaleBias; UPROPERTY() int32 LODBias; FGuid MapBuildDataId; UPROPERTY() TArray<TObjectPtr<UMaterialInstanceConstant>> MaterialInstances; UPROPERTY() TArray<TObjectPtr<UMaterialInstanceDynamic>> MaterialInstancesDynamic; int32 NumSubsections;
	UPROPERTY() TObjectPtr<UMaterialInterface> OverrideHoleMaterial; UPROPERTY() TObjectPtr<UMaterialInterface> OverrideMaterial; UPROPERTY() int32 SectionBaseX; UPROPERTY() int32 SectionBaseY; UPROPERTY() int32 SimpleCollisionMipLevel; UPROPERTY() float StaticLightingResolution; int32 SubsectionSizeQuads; FVector4 WeightmapScaleBias; float WeightmapSubsectionOffset;
	virtual FBoxSphereBounds CalcBounds(const FTransform& LocalToWorld) const override; void GetComponentExtent(int32& MinX, int32& MinY, int32& MaxX, int32& MaxY) const; FIntRect GetComponentExtent() const; FIntPoint GetComponentKey() const; UTexture2D* GetHeightmap(const FGuid& InLayerGuid) const; UTexture2D* GetHeightmap(bool InReturnEditingHeightmap) const; ALandscape* GetLandscapeActor() const;
	UMaterialInterface* GetLandscapeHoleMaterial() const; ULandscapeInfo* GetLandscapeInfo() const; UMaterialInterface* GetLandscapeMaterial(int8 InLODIndex) const; ALandscapeProxy* GetLandscapeProxy() const; virtual UMaterialInterface* GetMaterial(int32 ElementIndex) const override; UMaterialInstance* GetMaterialInstance(int32 InIndex, bool InDynamic) const;
	UFUNCTION() UMaterialInstanceDynamic* GetMaterialInstanceDynamic(int32 InIndex) const; virtual int32 GetNumMaterials() const override; FIntPoint GetSectionBase() const; virtual void GetUsedMaterials(TArray<UMaterialInterface*>& OutMaterials, bool bGetDebugMaterials) const; const TArray<UTexture2D*>& GetWeightmapTextures(bool InReturnEditingWeightmap) const;
	TArray<TObjectPtr<UTexture2D>>& GetWeightmapTextures(const FGuid& InLayerGuid); const TArray<UTexture2D*>& GetWeightmapTextures(const FGuid& InLayerGuid) const; TArray<TObjectPtr<UTexture2D>>& GetWeightmapTextures(bool InReturnEditingWeightmap); virtual void PostLoad() override; virtual void Serialize(FArchive& Ar) override; UFUNCTION() void SetForcedLOD(int32 InForcedLOD);
	UFUNCTION() void SetLODBias(int32 InLODBias); virtual void SetMaterial(int32 ElementIndex, UMaterialInterface* Material) override; void SetSectionBase(FIntPoint InSectionBase); bool UpdateCachedBounds(bool bInApproximateBounds);
#if WITH_EDITOR
	UFUNCTION() float EditorGetPaintLayerWeightAtLocation(const FVector& InLocation, ULandscapeLayerInfoObject* PaintLayer); UFUNCTION() float EditorGetPaintLayerWeightByNameAtLocation(const FVector& InLocation, const FName InPaintLayerName); void RequestHeightmapUpdate(bool bUpdateAll = false, bool bUpdateCollision = true, bool bInUserTriggered = false);
	void RequestWeightmapUpdate(bool bUpdateAll = false, bool bUpdateCollision = true, bool bInUserTriggered = false);
#endif
private:
	UPROPERTY() TObjectPtr<UTexture2D> HeightmapTexture; UPROPERTY() TArray<TObjectPtr<UTexture2D>> WeightmapTextures;
};
