#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "UObject/Interface.h"
class UWidget; enum class EWidgetDesignFlags : uint8;
class UNamedSlotInterface : public UInterface { UE_STUB_CLASS(UNamedSlotInterface, UInterface) UNamedSlotInterface(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get()); };
class INamedSlotInterface
{
	UE_STUB_INTERFACE(NamedSlotInterface) virtual void GetSlotNames(TArray<FName>& SlotNames) const = 0; virtual UWidget* GetContentForSlot(FName SlotName) const = 0; virtual void SetContentForSlot(FName SlotName, UWidget* Content) = 0; bool ContainsContent(UWidget* Content) const; FName FindSlotForContent(UWidget* Content) const; void ReleaseNamedSlotSlateResources(bool bReleaseChildren);
#if WITH_EDITOR
	void SetNamedSlotDesignerFlags(EWidgetDesignFlags NewFlags);
#endif
};
