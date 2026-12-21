#pragma once
#include "CoreMinimal.h"
struct FPlatformTime { static double Seconds(); static uint32 Cycles(); static uint64 Cycles64(); static float ToMilliseconds(const uint32 Cycles); static double ToMilliseconds64(const uint64 Cycles); static double ToSeconds64(const uint64 Cycles); static float ToSeconds(const uint32 Cycles); static double GetSecondsPerCycle(); };
