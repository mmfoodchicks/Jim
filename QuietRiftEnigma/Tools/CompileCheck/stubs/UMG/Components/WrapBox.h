#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "Types/SlateEnums.h"
#include "Widgets/SWidget.h"
#include "Components/PanelWidget.h"
class SWrapBox; class UWrapBoxSlot;
class UWrapBox : public UPanelWidget
{
	UE_STUB_CLASS(UWrapBox, UPanelWidget)
	UWrapBox(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") bool bExplicitWrapSize; UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") TEnumAsByte<EHorizontalAlignment> HorizontalAlignment; UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") FVector2D InnerSlotPadding; UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") TEnumAsByte<EOrientation> Orientation;
	UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") float WrapSize;
	UFUNCTION() UWrapBoxSlot* AddChildToWrapBox(UWidget* Content); EHorizontalAlignment GetHorizontalAlignment() const; FVector2D GetInnerSlotPadding() const; EOrientation GetOrientation() const; float GetWrapSize() const; void SetExplicitWrapSize(bool bInExplicitWrapSize); UFUNCTION() void SetHorizontalAlignment(EHorizontalAlignment InHorizontalAlignment); UFUNCTION() void SetInnerSlotPadding(FVector2D InPadding);
	void SetOrientation(EOrientation InOrientation); void SetWrapSize(float InWrapSize); bool UseExplicitWrapSize();
#if WITH_EDITOR
	virtual const FText GetPaletteCategory() override;
#endif
protected:
	virtual UClass* GetSlotClass() const override; virtual void OnSlotAdded(UPanelSlot* Slot) override; virtual void OnSlotRemoved(UPanelSlot* Slot) override; virtual TSharedRef<SWidget> RebuildWidget() override; virtual void SynchronizeProperties() override; virtual void ReleaseSlateResources(bool bReleaseChildren) override; TSharedPtr<SWrapBox> MyWrapBox;
};
