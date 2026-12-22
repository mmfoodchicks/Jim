#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "UObject/Object.h"
#include "UObject/ScriptMacros.h"
#include "Input/NavigationReply.h"
#include "Types/SlateEnums.h"
class FNavigationMetaData; class UUserWidget; class UWidget; class UWidgetTree; enum class EWidgetNavigationRoutingPolicy : uint8;
DECLARE_DYNAMIC_DELEGATE_RetVal_OneParam(UWidget*, FCustomWidgetNavigationDelegate, EUINavigation, Navigation);
struct FWidgetNavigationData
{
	UE_STUB_STRUCT(FWidgetNavigationData)
	UPROPERTY() FCustomWidgetNavigationDelegate CustomDelegate; UPROPERTY() EUINavigationRule Rule; UPROPERTY() TWeakObjectPtr<UWidget> Widget; UPROPERTY() FName WidgetToFocus;
	void Resolve(UUserWidget* Outer, UWidgetTree* WidgetTree); void TryToRenameBinding(FName OldName, FName NewName);
};
// NavigationMethod (TInstancedStruct<FNavigationMethod>) is left out.
class UWidgetNavigation : public UObject
{
	UE_STUB_CLASS(UWidgetNavigation, UObject)
	UWidgetNavigation(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	UPROPERTY() FWidgetNavigationData Down; UPROPERTY() FWidgetNavigationData Left; UPROPERTY() FWidgetNavigationData Next; UPROPERTY() FWidgetNavigationData Previous; UPROPERTY() FWidgetNavigationData Right; UPROPERTY() EWidgetNavigationRoutingPolicy RoutingPolicy; UPROPERTY() FWidgetNavigationData Up;
	FWidgetNavigationData& GetNavigationData(EUINavigation Nav); EUINavigationRule GetNavigationRule(EUINavigation Nav); bool IsDefaultNavigation() const; virtual void ResolveRules(UUserWidget* Outer, UWidgetTree* WidgetTree); virtual void TryToRenameBinding(FName OldName, FName NewName); void UpdateMetaData(TSharedRef<FNavigationMetaData> MetaData);
};
