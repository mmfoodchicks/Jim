#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "Layout/Margin.h"
#include "Widgets/SBoxPanel.h"
#include "Components/PanelSlot.h"
#include "Components/SlateWrapperTypes.h"
class UHorizontalBoxSlot : public UPanelSlot
{
	UE_STUB_CLASS(UHorizontalBoxSlot, UPanelSlot)
	UHorizontalBoxSlot(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") TEnumAsByte<EHorizontalAlignment> HorizontalAlignment; UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") FMargin Padding; UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") FSlateChildSize Size; UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") TEnumAsByte<EVerticalAlignment> VerticalAlignment;
	void BuildSlot(TSharedRef<SHorizontalBox> HorizontalBox); EHorizontalAlignment GetHorizontalAlignment() const; FMargin GetPadding() const; FSlateChildSize GetSize() const; EVerticalAlignment GetVerticalAlignment() const; UFUNCTION() void SetHorizontalAlignment(EHorizontalAlignment InHorizontalAlignment); UFUNCTION() void SetPadding(FMargin InPadding); UFUNCTION() void SetSize(FSlateChildSize InSize);
	UFUNCTION() void SetVerticalAlignment(EVerticalAlignment InVerticalAlignment); virtual void SynchronizeProperties() override; virtual void ReleaseSlateResources(bool bReleaseChildren) override;
#if WITH_EDITOR
	virtual bool NudgeByDesigner(const FVector2D& NudgeDirection, const TOptional<int32>& GridSnapSize) override; virtual void SynchronizeFromTemplate(const UPanelSlot* const TemplateSlot) override;
#endif
private:
	SHorizontalBox::FSlot* Slot;
};
