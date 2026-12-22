#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "Layout/Margin.h"
#include "Widgets/Layout/SWrapBox.h"
#include "Components/PanelSlot.h"
class UWrapBoxSlot : public UPanelSlot
{
	UE_STUB_CLASS(UWrapBoxSlot, UPanelSlot)
	UWrapBoxSlot(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") bool bFillEmptySpace; UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") bool bForceNewLine; UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") float FillSpanWhenLessThan; UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") TEnumAsByte<EHorizontalAlignment> HorizontalAlignment;
	UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") FMargin Padding; UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") TEnumAsByte<EVerticalAlignment> VerticalAlignment;
	void BuildSlot(TSharedRef<SWrapBox> InWrapBox); bool DoesFillEmptySpace() const; bool DoesForceNewLine() const; float GetFillSpanWhenLessThan() const; EHorizontalAlignment GetHorizontalAlignment() const; FMargin GetPadding() const; EVerticalAlignment GetVerticalAlignment() const; UFUNCTION() void SetFillEmptySpace(bool InbFillEmptySpace); UFUNCTION() void SetFillSpanWhenLessThan(float InFillSpanWhenLessThan);
	UFUNCTION() void SetHorizontalAlignment(EHorizontalAlignment InHorizontalAlignment); UFUNCTION() void SetNewLine(bool InForceNewLine); UFUNCTION() void SetPadding(FMargin InPadding); UFUNCTION() void SetVerticalAlignment(EVerticalAlignment InVerticalAlignment); virtual void SynchronizeProperties() override; virtual void ReleaseSlateResources(bool bReleaseChildren) override;
private:
	SWrapBox::FSlot* Slot;
};
