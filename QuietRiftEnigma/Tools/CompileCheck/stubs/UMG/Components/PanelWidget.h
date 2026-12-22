#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "Components/PanelSlot.h"
#include "Components/Widget.h"
class UPanelWidget : public UWidget
{
	UE_STUB_CLASS(UPanelWidget, UWidget)
	UPanelWidget(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	UFUNCTION() UPanelSlot* AddChild(UWidget* Content); bool CanAddMoreChildren() const; bool CanHaveMultipleChildren() const; UFUNCTION() virtual void ClearChildren(); UFUNCTION() TArray<UWidget*> GetAllChildren() const; UFUNCTION() UWidget* GetChildAt(int32 Index) const; UFUNCTION() int32 GetChildIndex(const UWidget* Content) const; UFUNCTION() int32 GetChildrenCount() const; virtual UClass* GetSlotClass() const;
	const TArray<UPanelSlot*>& GetSlots() const; UFUNCTION() bool HasAnyChildren() const; UFUNCTION() bool HasChild(UWidget* Content) const; UFUNCTION() bool RemoveChild(UWidget* Content); UFUNCTION() bool RemoveChildAt(int32 Index); bool ReplaceChildAt(int32 Index, UWidget* Content); void ShiftChild(int32 Index, UWidget* Child); virtual void ReleaseSlateResources(bool bReleaseChildren) override;
	virtual void PostLoad() override;
#if WITH_EDITOR
	UPanelSlot* InsertChildAt(int32 Index, UWidget* Content); UPanelSlot* InsertChildAt(int32 Index, UWidget* Content, UPanelSlot* SlotTemplate); UPanelSlot* AddChild(UWidget* Content, UPanelSlot* SlotTemplate); virtual bool LockToPanelOnDrag() const; virtual bool ReplaceChild(UWidget* CurrentChild, UWidget* NewChild); virtual void ConnectEditorData() override;
	virtual void SetDesignerFlags(EWidgetDesignFlags NewFlags) override;
#endif
protected:
	virtual void OnSlotAdded(UPanelSlot* InSlot); virtual void OnSlotRemoved(UPanelSlot* InSlot); UPROPERTY() TArray<TObjectPtr<UPanelSlot>> Slots; bool bCanHaveMultipleChildren;
#if WITH_EDITOR
	virtual TSharedRef<SWidget> RebuildDesignWidget(TSharedRef<SWidget> Content) override;
#endif
};
