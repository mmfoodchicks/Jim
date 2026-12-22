#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "Widgets/SWidget.h"
#include "Components/PanelWidget.h"
class SVerticalBox; class UVerticalBoxSlot;
class UVerticalBox : public UPanelWidget
{
	UE_STUB_CLASS(UVerticalBox, UPanelWidget)
	UVerticalBox(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	UFUNCTION() UVerticalBoxSlot* AddChildToVerticalBox(UWidget* Content);
#if WITH_EDITOR
	virtual const FText GetPaletteCategory() override;
#endif
protected:
	virtual UClass* GetSlotClass() const override; virtual void OnSlotAdded(UPanelSlot* Slot) override; virtual void OnSlotRemoved(UPanelSlot* Slot) override; virtual TSharedRef<SWidget> RebuildWidget() override; virtual void ReleaseSlateResources(bool bReleaseChildren) override; TSharedPtr<SVerticalBox> MyVerticalBox;
};
