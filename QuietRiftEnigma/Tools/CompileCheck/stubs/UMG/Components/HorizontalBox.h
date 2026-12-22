#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "Widgets/SWidget.h"
#include "Components/PanelWidget.h"
class SHorizontalBox; class UHorizontalBoxSlot;
class UHorizontalBox : public UPanelWidget
{
	UE_STUB_CLASS(UHorizontalBox, UPanelWidget)
	UHorizontalBox(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	UFUNCTION() UHorizontalBoxSlot* AddChildToHorizontalBox(UWidget* Content); virtual void ReleaseSlateResources(bool bReleaseChildren) override;
#if WITH_EDITOR
	virtual const FText GetPaletteCategory() override;
#endif
protected:
	virtual UClass* GetSlotClass() const override; virtual void OnSlotAdded(UPanelSlot* Slot) override; virtual void OnSlotRemoved(UPanelSlot* Slot) override; virtual TSharedRef<SWidget> RebuildWidget() override; TSharedPtr<SHorizontalBox> MyHorizontalBox;
};
