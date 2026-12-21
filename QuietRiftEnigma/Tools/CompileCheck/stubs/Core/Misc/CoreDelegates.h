#pragma once
#include "CoreMinimal.h"
struct FCoreDelegates { static FSimpleMulticastDelegate OnPreExit; static FSimpleMulticastDelegate OnEnginePreExit; static FSimpleMulticastDelegate OnBeginFrame; static FSimpleMulticastDelegate OnEndFrame; static FSimpleMulticastDelegate OnPostEngineInit; static FSimpleMulticastDelegate OnFEngineLoopInitComplete; };
