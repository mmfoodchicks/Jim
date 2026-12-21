#pragma once
#include "CoreMinimal.h"
struct FCommandLine { static const TCHAR* Get(); static bool IsInitialized(); };
struct FParse { static bool Param(const TCHAR* Stream, const TCHAR* Param); static bool Value(const TCHAR* Stream, const TCHAR* Match, FString& Value, bool bShouldStopOnSeparator = true); static bool Value(const TCHAR* Stream, const TCHAR* Match, int32& Value); static bool Value(const TCHAR* Stream, const TCHAR* Match, float& Value); static bool Command(const TCHAR** Stream, const TCHAR* Match, bool bParseMightTriggerExecution = true); static FString Token(const TCHAR*& Str, bool UseEscape); };
