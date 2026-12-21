#pragma once
#include "CoreMinimal.h"
namespace ENamedThreads { enum Type : int32 { UnusedAnchor = -1, RHIThread, GameThread, ActualRenderingThread = GameThread + 1, AnyThread = 0xff, AnyHiPriThreadNormalTask = 0x1ff, AnyBackgroundThreadNormalTask = 0x2ff, AnyNormalThreadNormalTask = 0x3ff, AnyBackgroundHiPriTask = 0x4ff }; }
