#pragma once
#include "CoreMinimal.h"
class FApp { public: static const TCHAR* GetProjectName(); static FGuid GetSessionId(); static bool CanEverRender(); static bool CanEverRenderAudio(); static bool IsUnattended(); static double GetCurrentTime(); static double GetDeltaTime(); static double GetLastTime(); static bool HasFocus(); static bool IsGame(); static const TCHAR* GetBuildVersion(); static float GetVolumeMultiplier(); static float GetUnfocusedVolumeMultiplier(); static void SetUnfocusedVolumeMultiplier(float InVolumeMultiplier); static bool UseFixedTimeStep(); };
