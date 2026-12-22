#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "Layout/Margin.h"
#include "Components/PanelSlot.h"
class SBorder; class UBorder;
class UBorderSlot : public UPanelSlot
{
	friend UBorder;
	UE_STUB_CLASS(UBorderSlot, UPanelSlot)
	UBorderSlot(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	void BuildSlot(TSharedRef<SBorder> InBorder); EHorizontalAlignment GetHorizontalAlignment() const; FMargin GetPadding() const; EVerticalAlignment GetVerticalAlignment() const; UFUNCTION() void SetHorizontalAlignment(EHorizontalAlignment InHorizontalAlignment); UFUNCTION() void SetPadding(FMargin InPadding); UFUNCTION() void SetVerticalAlignment(EVerticalAlignment InVerticalAlignment);
	virtual void SynchronizeProperties() override; virtual void ReleaseSlateResources(bool bReleaseChildren) override;
#if WITH_EDITOR
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
#endif
protected:
	UPROPERTY() FMargin Padding; UPROPERTY() TEnumAsByte<EHorizontalAlignment> HorizontalAlignment; UPROPERTY() TEnumAsByte<EVerticalAlignment> VerticalAlignment;
private:
	TWeakPtr<SBorder> Border;
};
