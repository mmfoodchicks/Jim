#pragma once
#include "CoreMinimal.h"
struct FPlatformProcess { static void Sleep(float Seconds); static void SleepNoStats(float Seconds); static const TCHAR* UserName(bool bOnlyAlphaNumeric = true); static const TCHAR* ComputerName(); static FString GetCurrentWorkingDirectory(); static void LaunchURL(const TCHAR* URL, const TCHAR* Parms, FString* Error); static uint32 GetCurrentProcessId(); };
