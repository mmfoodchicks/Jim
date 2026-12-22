#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "Layout/Margin.h"
#include "Components/PanelSlot.h"
class SBox;
class USizeBoxSlot : public UPanelSlot
{
	UE_STUB_CLASS(USizeBoxSlot, UPanelSlot)
	USizeBoxSlot(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") TEnumAsByte<EHorizontalAlignment> HorizontalAlignment; UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") FMargin Padding; UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") TEnumAsByte<EVerticalAlignment> VerticalAlignment;
	void BuildSlot(TSharedRef<SBox> InSizeBox); EHorizontalAlignment GetHorizontalAlignment() const; FMargin GetPadding() const; EVerticalAlignment GetVerticalAlignment() const; UFUNCTION() void SetHorizontalAlignment(EHorizontalAlignment InHorizontalAlignment); UFUNCTION() void SetPadding(FMargin InPadding); UFUNCTION() void SetVerticalAlignment(EVerticalAlignment InVerticalAlignment);
	virtual void SynchronizeProperties() override; virtual void ReleaseSlateResources(bool bReleaseChildren) override;
private:
	TWeakPtr<SBox> SizeBox;
};
