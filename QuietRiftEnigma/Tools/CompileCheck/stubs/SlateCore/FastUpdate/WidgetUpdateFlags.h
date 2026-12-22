#pragma once
#include "CoreMinimal.h"
enum class EWidgetUpdateFlags : uint8 { None = 0, NeedsTick = 1 << 2, NeedsActiveTimerUpdate = 1 << 3, NeedsRepaint = 1 << 4, NeedsVolatilePaint = 1 << 6, NeedsVolatilePrepass = 1 << 7, AnyUpdate = 0xff }; ENUM_CLASS_FLAGS(EWidgetUpdateFlags)
