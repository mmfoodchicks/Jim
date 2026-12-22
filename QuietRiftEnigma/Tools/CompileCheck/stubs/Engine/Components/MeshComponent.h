#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "Components/PrimitiveComponent.h"
#include "LODStreamingCallback_Stub.h"
#include "RHIFeatureLevel.h"
class UMaterialInterface; class UMaterialInstanceDynamic; class UTexture; class IPrimitiveComponent; struct FMaterialRelevance; struct FMeshComponentPreGarbageCollect_Stub;
class UMeshComponent : public UPrimitiveComponent
{
	UE_STUB_CLASS(UMeshComponent, UPrimitiveComponent)
	UMeshComponent(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get()); virtual ~UMeshComponent();
	UPROPERTY() uint8 bEnableMaterialParameterCaching:1; UPROPERTY() TArray<TObjectPtr<class UMaterialInterface>> MaterialSlotsOverlayMaterial; UPROPERTY() TObjectPtr<class UMaterialInterface> OverlayMaterial;
	UPROPERTY() float OverlayMaterialMaxDrawDistance; UPROPERTY() TArray<TObjectPtr<class UMaterialInterface>> OverrideMaterials;
	void CleanUpMaterialSlotsOverlayMaterial(); void CleanUpOverrideMaterials(); void EmptyOverrideMaterials(); const TArray<TObjectPtr<UMaterialInterface>>& GetComponentMaterialSlotsOverlayMaterial() const;
	virtual void GetDefaultMaterialSlotsOverlayMaterial(TArray<TObjectPtr<UMaterialInterface>>& OutMaterialSlotOverlayMaterials) const; virtual FMaterialRelevance GetMaterialRelevance(ERHIFeatureLevel::Type InFeatureLevel) const;
	UFUNCTION() virtual TArray<class UMaterialInterface*> GetMaterials() const; void GetMaterialSlotsOverlayMaterial(TArray<TObjectPtr<class UMaterialInterface>>& OutMaterialSlotOverlayMaterials) const;
	virtual UTexture* GetMeshPaintTexture() const; virtual int32 GetMeshPaintTextureCoordinateIndex() const; virtual int32 GetNumOverrideMaterials() const; UFUNCTION() UMaterialInterface* GetOverlayMaterial() const;
	UFUNCTION() float GetOverlayMaterialMaxDrawDistance() const; float GetScalarParameterDefaultValue(const FName ParameterName); FColor GetWireframeColorForSceneProxy() const; bool HasOverrideMaterials();
	virtual void LogMaterialsAndTextures(FOutputDevice& Ar, int32 Indent) const; UFUNCTION() virtual bool PrestreamMeshLODs(float Seconds);
	UFUNCTION() virtual void PrestreamTextures(float Seconds, bool bPrioritizeCharacterTextures, int32 CinematicTextureGroups = 0);
	virtual void RegisterLODStreamingCallback(FLODStreamingCallback&& Callback, int32 LODIdx, float TimeoutSecs, bool bOnStreamIn);
	virtual void RegisterLODStreamingCallback(FLODStreamingCallback&& CallbackStreamingStart, FLODStreamingCallback&& CallbackStreamingDone, float TimeoutStartSecs, float TimeoutDoneSecs);
	UFUNCTION() void SetColorParameterValueOnMaterials(const FName ParameterName, const FLinearColor ParameterValue); void SetMarkTextureAsEditorStreamingPool(bool bInMarkAsEditorStreamingPool);
	virtual void SetMeshPaintTexture(UTexture* Texture); virtual void SetMeshPaintTextureOverride(UTexture* OverrideTexture); UFUNCTION() void SetOverlayMaterial(UMaterialInterface* NewOverlayMaterial);
	UFUNCTION() void SetOverlayMaterialMaxDrawDistance(float InMaxDrawDistance); UFUNCTION() void SetScalarParameterValueOnMaterials(const FName ParameterName, const float ParameterValue);
	virtual void SetTextureForceResidentFlag(bool bForceMiplevelsToBeResident); UFUNCTION() void SetVectorParameterValueOnMaterials(const FName ParameterName, const FVector ParameterValue);
	virtual bool UseNaniteOverrideMaterials() const; virtual UMaterialInterface* GetMaterial(int32 ElementIndex) const; virtual UMaterialInterface* GetMaterialByName(FName MaterialSlotName) const; virtual int32 GetNumMaterials() const;
	virtual void GetUsedMaterials(TArray<UMaterialInterface*>& OutMaterials, bool bGetDebugMaterials = false) const; virtual void SetMaterial(int32 ElementIndex, UMaterialInterface* Material);
	virtual void SetMaterialByName(FName MaterialSlotName, UMaterialInterface* Material);
protected:
	void CacheMaterialParameterNameIndices(); virtual UMaterialInterface* GetDefaultOverlayMaterial() const; virtual float GetDefaultOverlayMaterialMaxDrawDistance() const; void MarkCachedMaterialParameterNameIndicesDirty();
};
