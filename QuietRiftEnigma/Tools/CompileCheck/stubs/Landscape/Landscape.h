#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "LandscapeProxy.h"
class ALandscapeBlueprintBrushBase; class ULandscapeEditLayerBase; class UTextureRenderTarget;
namespace UE::Landscape::EditLayers { class IEditLayerRendererProvider { public: virtual ~IEditLayerRendererProvider() {} }; } // its pure functions are not modelled
struct FLandscapeLayer : public UE::Landscape::EditLayers::IEditLayerRendererProvider
{
	UE_STUB_STRUCT(FLandscapeLayer)
	FLandscapeLayer(); virtual ~FLandscapeLayer();
	UPROPERTY() TObjectPtr<ULandscapeEditLayerBase> EditLayer;
};
class ALandscape : public ALandscapeProxy, public UE::Landscape::EditLayers::IEditLayerRendererProvider
{
	UE_STUB_CLASS(ALandscape, ALandscapeProxy)
	ALandscape(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	UFUNCTION() bool RenderHeightmap(FTransform InWorldTransform, FBox2D InExtents, UTextureRenderTarget2D* OutRenderTarget); UFUNCTION() bool RenderWeightmap(FTransform InWorldTransform, FBox2D InExtents, FName InWeightmapLayerName, UTextureRenderTarget2D* OutRenderTarget);
	UFUNCTION() bool RenderWeightmaps(FTransform InWorldTransform, FBox2D InExtents, const TArray<FName>& InWeightmapLayerNames, UTextureRenderTarget* OutRenderTarget); virtual ALandscape* GetLandscapeActor() override; virtual const ALandscape* GetLandscapeActor() const override; virtual bool HasLayersContent() const override; virtual void PostLoad() override;
	static void CalcComponentIndicesNoOverlap(const int32 X1, const int32 Y1, const int32 X2, const int32 Y2, const int32 ComponentSizeQuads, int32& ComponentIndexX1, int32& ComponentIndexY1, int32& ComponentIndexX2, int32& ComponentIndexY2);
	static void CalcComponentIndicesOverlap(const int32 X1, const int32 Y1, const int32 X2, const int32 Y2, const int32 ComponentSizeQuads, int32& ComponentIndexX1, int32& ComponentIndexY1, int32& ComponentIndexX2, int32& ComponentIndexY2);
#if WITH_EDITOR
	UPROPERTY() bool bAreNewLandscapeActorsSpatiallyLoaded; bool bIncludeGridSizeInNameForLandscapeActors; void CreateDefaultLayer(); UFUNCTION() void ForceLayersFullUpdate(); FBox GetCompleteBounds() const; ULandscapeEditLayerBase* GetEditLayer(const FName& InLayerName) const; ULandscapeEditLayerBase* GetEditLayer(const FGuid& InLayerGuid) const; ULandscapeEditLayerBase* GetEditLayer(int32 InLayerIndex) const;
	uint8 GetLayerCount() const; int32 GetLayerIndex(FName InLayerName) const; int32 GetLayerIndex(const FGuid& InLayerGuid) const; FBox GetLoadedBounds() const; UFUNCTION() TArray<FName> GetTargetLayerNames(bool bInIncludeVisibilityLayer = false) const; bool HasAllComponent() const; virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override; virtual void PostEditImport() override;
	virtual void PostEditMove(bool bFinished) override;
#endif
};
