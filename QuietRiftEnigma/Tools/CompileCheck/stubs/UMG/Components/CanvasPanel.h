#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "Layout/Geometry.h"
#include "Widgets/SWidget.h"
#include "Widgets/Layout/SConstraintCanvas.h"
#include "Components/PanelWidget.h"
class UCanvasPanelSlot;
class UCanvasPanel : public UPanelWidget
{
	UE_STUB_CLASS(UCanvasPanel, UPanelWidget)
	UCanvasPanel(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	UFUNCTION() UCanvasPanelSlot* AddChildToCanvas(UWidget* Content); TSharedPtr<class SConstraintCanvas> GetCanvasWidget() const; bool GetGeometryForSlot(int32 SlotIndex, FGeometry& ArrangedGeometry) const; bool GetGeometryForSlot(UCanvasPanelSlot* Slot, FGeometry& ArrangedGeometry) const; virtual void ReleaseSlateResources(bool bReleaseChildren) override;
#if WITH_EDITOR
	virtual bool LockToPanelOnDrag() const override; virtual const FText GetPaletteCategory() override;
#endif
protected:
	virtual UClass* GetSlotClass() const override; virtual void OnSlotAdded(UPanelSlot* Slot) override; virtual void OnSlotRemoved(UPanelSlot* Slot) override; virtual TSharedRef<SWidget> RebuildWidget() override; TSharedPtr<SConstraintCanvas> MyCanvas;
};
