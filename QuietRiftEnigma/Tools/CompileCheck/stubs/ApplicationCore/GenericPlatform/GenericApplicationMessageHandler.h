#pragma once
#include "CoreMinimal.h"
namespace EMouseButtons { enum Type { Left = 0, Middle, Right, Thumb01, Thumb02, Invalid }; }
enum class EGestureEvent : uint8 { None, Scroll, Magnify, Swipe, Rotate, LongPress, Count };
enum class EWindowActivation : uint8 { Activate, ActivateByMouse, Deactivate };
