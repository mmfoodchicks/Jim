#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "Styling/SlateBrush.h"
#include "Widgets/SWidget.h"
#include "Components/ContentWidget.h"
class SBorder; class UMaterialInstanceDynamic; class UMaterialInterface; class USlateBrushAsset; class UTexture2D;
class UBorder : public UContentWidget
{
	UE_STUB_CLASS(UBorder, UContentWidget)
	UBorder(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	UPROPERTY() FSlateBrush Background; UPROPERTY() FGetSlateBrush BackgroundDelegate; UPROPERTY() bool bFlipForRightToLeftFlowDirection; UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") FLinearColor BrushColor; UPROPERTY() FGetLinearColor BrushColorDelegate; UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") uint8 bShowEffectWhenDisabled:1;
	UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") FLinearColor ContentColorAndOpacity; UPROPERTY() FGetLinearColor ContentColorAndOpacityDelegate; UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") FVector2D DesiredSizeScale; UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") TEnumAsByte<EHorizontalAlignment> HorizontalAlignment; UPROPERTY() FOnPointerEvent OnMouseButtonDownEvent;
	UPROPERTY() FOnPointerEvent OnMouseButtonUpEvent; UPROPERTY() FOnPointerEvent OnMouseDoubleClickEvent; UPROPERTY() FOnPointerEvent OnMouseMoveEvent; UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") FMargin Padding; UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") TEnumAsByte<EVerticalAlignment> VerticalAlignment;
	FLinearColor GetBrushColor() const; FLinearColor GetContentColorAndOpacity() const; FVector2D GetDesiredSizeScale() const; UFUNCTION() UMaterialInstanceDynamic* GetDynamicMaterial(); EHorizontalAlignment GetHorizontalAlignment() const; FMargin GetPadding() const; bool GetShowEffectWhenDisabled() const; EVerticalAlignment GetVerticalAlignment() const; UFUNCTION() void SetBrush(const FSlateBrush& InBrush);
	UFUNCTION() void SetBrushColor(FLinearColor InBrushColor); UFUNCTION() void SetBrushFromAsset(USlateBrushAsset* Asset); UFUNCTION() void SetBrushFromMaterial(UMaterialInterface* Material); UFUNCTION() void SetBrushFromTexture(UTexture2D* Texture); UFUNCTION() void SetContentColorAndOpacity(FLinearColor InContentColorAndOpacity); UFUNCTION() void SetDesiredSizeScale(FVector2D InScale);
	UFUNCTION() void SetHorizontalAlignment(EHorizontalAlignment InHorizontalAlignment); UFUNCTION() void SetPadding(FMargin InPadding); UFUNCTION() void SetShowEffectWhenDisabled(bool bInShowEffectWhenDisabled); UFUNCTION() void SetVerticalAlignment(EVerticalAlignment InVerticalAlignment); virtual void SynchronizeProperties() override; virtual void ReleaseSlateResources(bool bReleaseChildren) override;
	virtual void PostLoad() override;
#if WITH_EDITOR
	virtual const FText GetPaletteCategory() override; virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
#endif
protected:
	const FSlateBrush* ConvertImage(TAttribute<FSlateBrush> InImageAsset) const; FReply HandleMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& MouseEvent); FReply HandleMouseButtonUp(const FGeometry& Geometry, const FPointerEvent& MouseEvent); FReply HandleMouseDoubleClick(const FGeometry& Geometry, const FPointerEvent& MouseEvent);
	FReply HandleMouseMove(const FGeometry& Geometry, const FPointerEvent& MouseEvent); virtual UClass* GetSlotClass() const override; virtual void OnSlotAdded(UPanelSlot* Slot) override; virtual void OnSlotRemoved(UPanelSlot* Slot) override; virtual TSharedRef<SWidget> RebuildWidget() override; TSharedPtr<SBorder> MyBorder;
#if WITH_EDITOR
	FLinearColor K2_Gate_ContentColorAndOpacity();
#endif
};
