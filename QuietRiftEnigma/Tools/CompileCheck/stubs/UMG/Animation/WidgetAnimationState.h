#pragma once
#include "CoreMinimal.h"
#include "Animation/WidgetAnimationHandle.h"
#include "Blueprint/UMGSequencePlayMode.h"
class UUserWidget; class UWidgetAnimation;
struct FWidgetAnimationState; DECLARE_MULTICAST_DELEGATE_OneParam(FOnWidgetAnimationEvent, FWidgetAnimationState&);
// Only the calls a widget would make; playback internals are left out.
struct FWidgetAnimationState : public TSharedFromThis<FWidgetAnimationState> { FWidgetAnimationState(); const UWidgetAnimation* GetAnimation() const; FWidgetAnimationHandle GetAnimationHandle(); FName GetUserTag() const; UUserWidget* GetUserWidget() const; bool IsPlayingForward() const; bool IsStopping() const; bool IsValid() const; void Pause(); void Reverse(); void SetCurrentTime(float InTime); void SetNumLoopsToPlay(int32 InNumLoopsToPlay); void SetPlaybackSpeed(float PlaybackSpeed); void SetUserTag(FName InUserTag); void Stop(); };
