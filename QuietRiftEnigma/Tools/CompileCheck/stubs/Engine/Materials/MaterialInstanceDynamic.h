#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "UObject/ScriptMacros.h"
#include "Materials/MaterialInstance.h"
class UTexture; class UTextureCollection; class URuntimeVirtualTexture; class USparseVolumeTexture; class UFont; class UMaterialInstanceDynamic;
class UMaterialInstanceDynamic : public UMaterialInstance
{
	UE_STUB_CLASS(UMaterialInstanceDynamic, UMaterialInstance)
	UMaterialInstanceDynamic(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	TMap<FName, TArray<FName>> RenamedTextures;
	static UMaterialInstanceDynamic* Create(UMaterialInterface* ParentMaterial, UObject* InOuter, FName Name = NAME_None);
	void ClearParameterValues(); UFUNCTION() void CopyInterpParameters(UMaterialInstance* Source); void CopyMaterialUniformParameters(UMaterialInterface* Source);
	UFUNCTION() void CopyParameterOverrides(UMaterialInstance* MaterialInstance); void CopyScalarAndVectorParameters(const UMaterialInterface& SourceMaterialToCopyFrom, ERHIFeatureLevel::Type InFeatureLevel);
	UFUNCTION() bool InitializeScalarParameterAndGetIndex(const FName& ParameterName, float Value, int32& OutParameterIndex);
	bool InitializeVectorParameterAndGetIndex(const FName& ParameterName, const FLinearColor& Value, int32& OutParameterIndex); UFUNCTION() void K2_CopyMaterialInstanceParameters(UMaterialInterface* Source, bool bQuickParametersOnly);
	UFUNCTION() float K2_GetScalarParameterValue(FName ParameterName); UFUNCTION() float K2_GetScalarParameterValueByInfo(const FMaterialParameterInfo& ParameterInfo);
	UFUNCTION() UTextureCollection* K2_GetTextureCollectionParameterValue(FName ParameterName); UFUNCTION() UTextureCollection* K2_GetTextureCollectionParameterValueByInfo(const FMaterialParameterInfo& ParameterInfo);
	UFUNCTION() UTexture* K2_GetTextureParameterValue(FName ParameterName); UFUNCTION() UTexture* K2_GetTextureParameterValueByInfo(const FMaterialParameterInfo& ParameterInfo);
	UFUNCTION() FLinearColor K2_GetVectorParameterValue(FName ParameterName); UFUNCTION() FLinearColor K2_GetVectorParameterValueByInfo(const FMaterialParameterInfo& ParameterInfo);
	UFUNCTION() void K2_InterpolateMaterialInstanceParams(UMaterialInstance* SourceA, UMaterialInstance* SourceB, float Alpha); UFUNCTION() void SetDoubleVectorParameterValue(FName ParameterName, FVector4 Value);
	void SetFontParameterValue(const FMaterialParameterInfo& ParameterInfo, UFont* FontValue, int32 FontPage); void SetNaniteOverride(UMaterialInterface* InMaterial);
	UFUNCTION() void SetRuntimeVirtualTextureParameterValue(FName ParameterName, URuntimeVirtualTexture* Value);
	UFUNCTION() void SetRuntimeVirtualTextureParameterValueByInfo(const FMaterialParameterInfo& ParameterInfo, URuntimeVirtualTexture* Value); UFUNCTION() bool SetScalarParameterByIndex(int32 ParameterIndex, float Value);
	UFUNCTION() void SetScalarParameterValue(FName ParameterName, float Value); UFUNCTION() void SetScalarParameterValueByInfo(const FMaterialParameterInfo& ParameterInfo, float Value);
	UFUNCTION() void SetSparseVolumeTextureParameterValue(FName ParameterName, USparseVolumeTexture* Value); UFUNCTION() void SetTextureCollectionParameterValue(FName ParameterName, UTextureCollection* Value);
	UFUNCTION() void SetTextureCollectionParameterValueByInfo(const FMaterialParameterInfo& ParameterInfo, UTextureCollection* Value); UFUNCTION() void SetTextureParameterValue(FName ParameterName, UTexture* Value);
	UFUNCTION() void SetTextureParameterValueByInfo(const FMaterialParameterInfo& ParameterInfo, UTexture* Value); bool SetVectorParameterByIndex(int32 ParameterIndex, const FLinearColor& Value);
	UFUNCTION() void SetVectorParameterValue(FName ParameterName, FLinearColor Value); void SetVectorParameterValue(FName ParameterName, const FVector& Value); void SetVectorParameterValue(FName ParameterName, const FVector4& Value);
	void SetVectorParameterValueByInfo(const FMaterialParameterInfo& ParameterInfo, const FVector& Value); UFUNCTION() void SetVectorParameterValueByInfo(const FMaterialParameterInfo& ParameterInfo, FLinearColor Value);
	void SetVectorParameterValueByInfo(const FMaterialParameterInfo& ParameterInfo, const FVector4& Value); virtual bool HasOverridenBaseProperties() const; virtual void UpdateCachedData(); virtual EBlendMode GetBlendMode() const;
	virtual bool GetCastDynamicShadowAsMasked() const; virtual float GetMaxWorldPositionOffsetDisplacement() const; virtual float GetOpacityMaskClipValue() const;
	virtual float GetTextureDensity(FName TextureName, const FMeshUVChannelInfo& UVChannelData) const; virtual bool HasPixelAnimation() const; virtual bool IsDisplacementFadeEnabled() const;
	virtual bool IsDitheredLODTransition() const; virtual bool IsMasked() const; virtual bool IsShadingModelFromMaterialExpression() const; virtual bool IsThinSurface() const; virtual bool IsTranslucencyWritingVelocity() const;
	virtual bool IsTwoSided() const;
protected:
	void InitializeMID(UMaterialInterface* ParentMaterial);
};
