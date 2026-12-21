#pragma once
#include "CoreMinimal.h"
class FOutputDeviceRedirector final : public FOutputDevice { public: static FOutputDeviceRedirector* Get(); void AddOutputDevice(FOutputDevice* OutputDevice); void RemoveOutputDevice(FOutputDevice* OutputDevice); void FlushThreadedLogs(int32 Options = 0); void PanicFlushThreadedLogs(); virtual void Serialize(const TCHAR* Data, ELogVerbosity::Type Verbosity, const FName& Category) override; virtual void Flush() override; virtual void TearDown() override; };
