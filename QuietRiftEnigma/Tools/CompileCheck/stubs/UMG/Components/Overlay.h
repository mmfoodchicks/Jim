#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "Widgets/SWidget.h"
#include "Components/PanelWidget.h"
class SOverlay; class UOverlaySlot;
class UOverlay : public UPanelWidget
{
	UE_STUB_CLASS(UOverlay, UPanelWidget)
	UOverlay(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	UFUNCTION() UOverlaySlot* AddChildToOverlay(UWidget* Content); UFUNCTION() bool ReplaceOverlayChildAt(int32 Index, UWidget* Content); virtual void ReleaseSlateResources(bool bReleaseChildren) override;
#if WITH_EDITOR
	virtual const FText GetPaletteCategory() override;
#endif
protected:
	virtual UClass* GetSlotClass() const override; virtual void OnSlotAdded(UPanelSlot* Slot) override; virtual void OnSlotRemoved(UPanelSlot* Slot) override; virtual TSharedRef<SWidget> RebuildWidget() override; TSharedPtr<SOverlay> MyOverlay;
};
