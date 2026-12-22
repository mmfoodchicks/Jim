#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "UObject/Object.h"
#include "Templates/SubclassOf.h"
#include "Components/Widget.h"
#include "Components/NamedSlotInterface.h"
#include "Blueprint/UserWidget.h"
class UPanelWidget;
class UWidgetTree : public UObject, public INamedSlotInterface
{
	UE_STUB_CLASS(UWidgetTree, UObject)
	UWidgetTree(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	UPROPERTY() TMap<FName, TObjectPtr<UWidget>> NamedSlotBindings; UPROPERTY() TObjectPtr<UWidget> RootWidget;
	template<typename WidgetT> WidgetT* ConstructWidget(TSubclassOf<WidgetT> WidgetClass = WidgetT::StaticClass(), FName WidgetName = NAME_None) { static_assert(TIsDerivedFrom<WidgetT, UWidget>::IsDerived, "WidgetTree::ConstructWidget can only create UWidget objects."); return nullptr; }
	UWidget* FindWidget(const FName& Name) const; UWidget* FindWidget(TSharedRef<SWidget> InWidget) const; template<typename WidgetT> WidgetT* FindWidget(const FName& Name) const { return Cast<WidgetT>(FindWidget(Name)); } void ForEachWidget(TFunctionRef<void(UWidget*)> Predicate) const; void ForEachWidgetAndDescendants(TFunctionRef<void(UWidget*)> Predicate) const;
	void ForEachWidgetUntil(TFunctionRef<bool(UWidget*)> Predicate) const; void GetAllWidgets(TArray<UWidget*>& Widgets) const; virtual UWorld* GetWorld() const override; bool RemoveWidget(UWidget* Widget); virtual void PostLoad() override; virtual void PreSave(FObjectPreSaveContext ObjectSaveContext) override; virtual UWidget* GetContentForSlot(FName SlotName) const override;
	virtual void GetSlotNames(TArray<FName>& SlotNames) const override; virtual void SetContentForSlot(FName SlotName, UWidget* Content) override; static int32 FindChildIndex(const UPanelWidget* ParentWidget, const UWidget* ChildWidget); static UWidget* FindWidgetChild(UPanelWidget* ParentWidget, FName ChildWidgetName, int32& OutChildIndex); static UPanelWidget* FindWidgetParent(UWidget* Widget, int32& OutChildIndex);
	static bool ForEachWidgetAndChildrenUntil(UWidget* Widget, TFunctionRef<bool(UWidget*)> Predicate); static void ForWidgetAndChildren(UWidget* Widget, TFunctionRef<void(UWidget*)> Predicate); static void GetChildWidgets(UWidget* Parent, TArray<UWidget*>& Widgets); static bool TryMoveWidgetToNewTree(UWidget* Widget, UWidgetTree* DestinationTree);
};
