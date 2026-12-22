#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "Widgets/SWidget.h"
#include "Widgets/Layout/SBox.h"
#include "Components/ContentWidget.h"
class SBox;
class USizeBox : public UContentWidget
{
	UE_STUB_CLASS(USizeBox, UContentWidget)
	USizeBox(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	UPROPERTY() uint8 bOverride_HeightOverride:1; UPROPERTY() uint8 bOverride_MaxAspectRatio:1; UPROPERTY() uint8 bOverride_MaxDesiredHeight:1; UPROPERTY() uint8 bOverride_MaxDesiredWidth:1; UPROPERTY() uint8 bOverride_MinAspectRatio:1; UPROPERTY() uint8 bOverride_MinDesiredHeight:1; UPROPERTY() uint8 bOverride_MinDesiredWidth:1; UPROPERTY() uint8 bOverride_WidthOverride:1;
	UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") float HeightOverride; UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") float MaxAspectRatio; UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") float MaxDesiredHeight; UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") float MaxDesiredWidth; UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") float MinAspectRatio;
	UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") float MinDesiredHeight; UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") float MinDesiredWidth; UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") float WidthOverride;
	UFUNCTION() void ClearHeightOverride(); UFUNCTION() void ClearMaxAspectRatio(); UFUNCTION() void ClearMaxDesiredHeight(); UFUNCTION() void ClearMaxDesiredWidth(); UFUNCTION() void ClearMinAspectRatio(); UFUNCTION() void ClearMinDesiredHeight(); UFUNCTION() void ClearMinDesiredWidth(); UFUNCTION() void ClearWidthOverride(); float GetHeightOverride() const; float GetMaxAspectRatio() const;
	float GetMaxDesiredHeight() const; float GetMaxDesiredWidth() const; float GetMinAspectRatio() const; float GetMinDesiredHeight() const; float GetMinDesiredWidth() const; float GetWidthOverride() const; bool IsHeightOverride() const; bool IsMaxAspectRatioOverride() const; bool IsMaxDesiredHeightOverride() const; bool IsMaxDesiredWidthOverride() const; bool IsMinAspectRatioOverride() const;
	bool IsMinDesiredHeightOverride() const; bool IsMinDesiredWidthOverride() const; bool IsWidthOverride() const; UFUNCTION() void SetHeightOverride(float InHeightOverride); UFUNCTION() void SetMaxAspectRatio(float InMaxAspectRatio); UFUNCTION() void SetMaxDesiredHeight(float InMaxDesiredHeight); UFUNCTION() void SetMaxDesiredWidth(float InMaxDesiredWidth); UFUNCTION() void SetMinAspectRatio(float InMinAspectRatio);
	UFUNCTION() void SetMinDesiredHeight(float InMinDesiredHeight); UFUNCTION() void SetMinDesiredWidth(float InMinDesiredWidth); UFUNCTION() void SetWidthOverride(float InWidthOverride); virtual void SynchronizeProperties() override; virtual void ReleaseSlateResources(bool bReleaseChildren) override;
#if WITH_EDITOR
	virtual const FText GetPaletteCategory() override;
#endif
protected:
	virtual UClass* GetSlotClass() const override; virtual void OnSlotAdded(UPanelSlot* Slot) override; virtual void OnSlotRemoved(UPanelSlot* Slot) override; virtual TSharedRef<SWidget> RebuildWidget() override; TSharedPtr<SBox> MySizeBox;
};
