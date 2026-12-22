#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "Styling/SlateColor.h"
#include "Styling/SlateBrush.h"
#include "Widgets/SWidget.h"
#include "Widgets/Images/SImage.h"
#include "Components/Widget.h"
#include "Engine/StreamableManager.h"
class ISlateTextureAtlasInterface; class SImage; class UMaterialInstanceDynamic; class UMaterialInterface; class USlateBrushAsset; class UTexture2D; class UTexture2DDynamic; struct FStreamableHandle;
class UImage : public UWidget
{
	UE_STUB_CLASS(UImage, UWidget)
	UImage(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") bool bFlipForRightToLeftFlowDirection; UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") FSlateBrush Brush; UPROPERTY() FGetSlateBrush BrushDelegate; UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") FLinearColor ColorAndOpacity; UPROPERTY() FGetLinearColor ColorAndOpacityDelegate; UPROPERTY() FOnPointerEvent OnMouseButtonDownEvent;
	const FSlateBrush& GetBrush() const; const FLinearColor& GetColorAndOpacity() const; UFUNCTION() UMaterialInstanceDynamic* GetDynamicMaterial(); UFUNCTION() virtual void SetBrush(const FSlateBrush& InBrush); UFUNCTION() virtual void SetBrushFromAsset(USlateBrushAsset* Asset); UFUNCTION() virtual void SetBrushFromAtlasInterface(TScriptInterface<ISlateTextureAtlasInterface> AtlasRegion, bool bMatchSize = false);
	UFUNCTION() virtual void SetBrushFromMaterial(UMaterialInterface* Material); UFUNCTION() virtual void SetBrushFromSoftMaterial(TSoftObjectPtr<UMaterialInterface> SoftMaterial); UFUNCTION() virtual void SetBrushFromSoftTexture(TSoftObjectPtr<UTexture2D> SoftTexture, bool bMatchSize = false); UFUNCTION() virtual void SetBrushFromTexture(UTexture2D* Texture, bool bMatchSize = false);
	UFUNCTION() virtual void SetBrushFromTextureDynamic(UTexture2DDynamic* Texture, bool bMatchSize = false); UFUNCTION() void SetBrushResourceObject(UObject* ResourceObject); UE_DEPRECATED(5.0, "Use SetDesiredSizeOverride instead.") void SetBrushSize(FVector2D DesiredSize); UFUNCTION() void SetBrushTintColor(FSlateColor TintColor); UFUNCTION() void SetColorAndOpacity(FLinearColor InColorAndOpacity);
	UFUNCTION() void SetDesiredSizeOverride(FVector2D DesiredSize); void SetFlipForRightToLeftFlowDirection(bool InbFlipForRightToLeftFlowDirection); UFUNCTION() void SetOpacity(float InOpacity); bool ShouldFlipForRightToLeftFlowDirection() const; virtual void SynchronizeProperties() override; virtual void ReleaseSlateResources(bool bReleaseChildren) override;
#if WITH_EDITOR
	virtual const FText GetPaletteCategory() override;
#endif
protected:
	virtual void CancelImageStreaming(); const FSlateBrush* ConvertImage(TAttribute<FSlateBrush> InImageAsset) const; FReply HandleMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& MouseEvent); virtual void OnImageStreamingComplete(TSoftObjectPtr<UObject> LoadedSoftObject); virtual void OnImageStreamingStarted(TSoftObjectPtr<UObject> SoftObject);
	void RequestAsyncLoad(TSoftObjectPtr<UObject> SoftObject, TFunction<void()>&& Callback); virtual void RequestAsyncLoad(TSoftObjectPtr<UObject> SoftObject, FStreamableDelegate DelegateToCall); virtual TSharedPtr<SWidget> GetAccessibleWidget() const override; virtual TSharedRef<SWidget> RebuildWidget() override; TSharedPtr<SImage> MyImage; TSharedPtr<FStreamableHandle> StreamingHandle;
	FSoftObjectPath StreamingObjectPath;
#if WITH_EDITOR
	FSlateColor K2_Gate_ColorAndOpacity();
#endif
};
