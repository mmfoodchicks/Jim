#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
enum class ESoundWaveLoadingBehavior : uint8 { Inherited = 0, RetainOnLoad = 1, PrimeOnLoad = 2, LoadOnDemand = 3, ForceInline = 4, Uninitialized = 0xff };
