#pragma once
#include "CoreMinimal.h"
// The engine has FExec in Core/Public/Misc/Exec.h.
class FExec { public: virtual ~FExec(); virtual bool Exec(class UWorld* InWorld, const TCHAR* Cmd, FOutputDevice& Ar); protected: virtual bool Exec_Runtime(class UWorld* InWorld, const TCHAR* Cmd, FOutputDevice& Ar); virtual bool Exec_Dev(class UWorld* InWorld, const TCHAR* Cmd, FOutputDevice& Ar); virtual bool Exec_Editor(class UWorld* InWorld, const TCHAR* Cmd, FOutputDevice& Ar); };
