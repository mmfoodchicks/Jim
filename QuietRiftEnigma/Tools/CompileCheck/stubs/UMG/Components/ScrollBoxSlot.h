#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "Layout/Margin.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Components/PanelSlot.h"
#include "Components/SlateWrapperTypes.h"
class UScrollBoxSlot : public UPanelSlot
{
	UE_STUB_CLASS(UScrollBoxSlot, UPanelSlot)
	UScrollBoxSlot(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	UPROPERTY() TEnumAsByte<EHorizontalAlignment> HorizontalAlignment; UPROPERTY() FMargin Padding; UPROPERTY() TEnumAsByte<EVerticalAlignment> VerticalAlignment;
	void BuildSlot(TSharedRef<SScrollBox> ScrollBox); EHorizontalAlignment GetHorizontalAlignment() const; FMargin GetPadding() const; FSlateChildSize GetSize() const; EVerticalAlignment GetVerticalAlignment() const; UFUNCTION() void SetHorizontalAlignment(EHorizontalAlignment InHorizontalAlignment); UFUNCTION() void SetPadding(FMargin InPadding); void SetSize(FSlateChildSize InSize);
	UFUNCTION() void SetVerticalAlignment(EVerticalAlignment InVerticalAlignment); virtual void SynchronizeProperties() override; virtual void ReleaseSlateResources(bool bReleaseChildren) override;
private:
	UPROPERTY() FSlateChildSize Size; SScrollBox::FSlot* Slot;
};
