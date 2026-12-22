#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "UObject/WeakObjectPtr.h"
class UUserWidget; class UWidget; class UWidgetTree;
struct FWidgetChild
{
	UE_STUB_STRUCT(FWidgetChild)
	FWidgetChild(); FWidgetChild(const UUserWidget* Outer, FName InChildName);
	FName GetFName() const; UWidget* GetWidget() const; UWidget* Resolve(const UWidgetTree* WidgetTree);
private:
	UPROPERTY() FName WidgetName; UPROPERTY() TWeakObjectPtr<UWidget> WidgetPtr;
};
