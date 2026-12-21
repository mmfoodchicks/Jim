#pragma once
#include "CoreMinimal.h"
class FConfigCacheIni; class FOutputDeviceRedirector;
extern FConfigCacheIni* GConfig; extern bool GIsClient; extern bool GIsServer; extern bool GIsPlayInEditorWorld; extern int32 GPlayInEditorID; extern bool GIsRequestingExit_Stub; extern bool GIsGameThreadIdInitialized; extern FString GEngineIni; extern FString GEditorIni; extern FString GInputIni; extern FString GGameIni; extern FString GGameUserSettingsIni; extern FString GScalabilityIni; extern double GStartTime; extern uint64 GFrameCounter; extern uint32 GFrameNumber; extern bool GIsReconstructingBlueprintInstances; extern bool GIsAutomationTesting; extern bool PRIVATE_GIsRunningCommandlet_Stub;
extern bool GIsEditor; extern bool GIsSilent;
bool IsInGameThread(); bool IsInRenderingThread(); bool IsRunningCommandlet(); bool IsRunningGame(); bool IsRunningDedicatedServer(); bool IsRunningClientOnly(); bool IsEngineExitRequested(); bool IsAsyncLoading(); bool IsGarbageCollecting(); void RequestEngineExit(const TCHAR* Reason);
#define GLog GetGlobalLogSingleton()
FOutputDeviceRedirector* GetGlobalLogSingleton();
