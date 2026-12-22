#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "Components/PanelWidget.h"
class UContentWidget : public UPanelWidget
{
	UE_STUB_CLASS(UContentWidget, UPanelWidget)
	UContentWidget(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	UFUNCTION() UWidget* GetContent() const; UFUNCTION() UPanelSlot* GetContentSlot() const; UFUNCTION() UPanelSlot* SetContent(UWidget* Content);
protected:
	virtual UClass* GetSlotClass() const override;
};
