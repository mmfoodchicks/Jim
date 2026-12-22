#pragma once
#include "CoreMinimal.h"
struct FColor;
struct FHapticFeedbackBuffer; struct FHapticFeedbackValues { float Frequency; float Amplitude; FHapticFeedbackBuffer* HapticBuffer; FHapticFeedbackValues(); FHapticFeedbackValues(const float InFrequency, const float InAmplitude); };
struct FForceFeedbackValues { float LeftLarge; float LeftSmall; float RightLarge; float RightSmall; FForceFeedbackValues(); };
class IInputInterface;
