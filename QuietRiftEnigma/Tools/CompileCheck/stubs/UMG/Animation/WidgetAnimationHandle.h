#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
class UUMGSequencePlayer; struct FWidgetAnimationState;
struct FWidgetAnimationHandle
{
	UE_STUB_STRUCT(FWidgetAnimationHandle)
	FWidgetAnimationHandle(); FWidgetAnimationHandle(TSharedPtr<FWidgetAnimationState> InState);
	FWidgetAnimationState* GetAnimationState() const; UUMGSequencePlayer* GetSequencePlayer() const; FName GetUserTag() const; bool IsValid() const; TSharedPtr<FWidgetAnimationState> PinAnimationState() const; void SetUserTag(FName InUserTag); operator UUMGSequencePlayer*() const;
private:
	TWeakPtr<FWidgetAnimationState> WeakState;
};
