#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "Widgets/SWidget.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Components/ContentWidget.h"
class SScaleBox;
class UScaleBox : public UContentWidget
{
	UE_STUB_CLASS(UScaleBox, UContentWidget)
	UScaleBox(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") bool IgnoreInheritedScale; UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") TEnumAsByte<EStretch::Type> Stretch; UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") TEnumAsByte<EStretchDirection::Type> StretchDirection; UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") float UserSpecifiedScale;
	EStretch::Type GetStretch() const; EStretchDirection::Type GetStretchDirection() const; float GetUserSpecifiedScale() const; bool IsIgnoreInheritedScale() const; UFUNCTION() void SetIgnoreInheritedScale(bool bInIgnoreInheritedScale); UFUNCTION() void SetStretch(EStretch::Type InStretch); UFUNCTION() void SetStretchDirection(EStretchDirection::Type InStretchDirection);
	UFUNCTION() void SetUserSpecifiedScale(float InUserSpecifiedScale); virtual void SynchronizeProperties() override; virtual void ReleaseSlateResources(bool bReleaseChildren) override; virtual void Serialize(FArchive& Ar) override;
#if WITH_EDITOR
	virtual const FText GetPaletteCategory() override; virtual void OnDesignerChanged(const FDesignerChangedEventArgs& EventArgs) override; virtual bool CanEditChange(const FProperty* InProperty) const override;
#endif
protected:
	virtual UClass* GetSlotClass() const override; virtual void OnSlotAdded(UPanelSlot* Slot) override; virtual void OnSlotRemoved(UPanelSlot* Slot) override; virtual TSharedRef<SWidget> RebuildWidget() override; TSharedPtr<SScaleBox> MyScaleBox;
};
