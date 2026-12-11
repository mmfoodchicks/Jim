#pragma once

#include "CoreMinimal.h"
#include "CoreGlobals.h"
#include "HAL/PlatformTime.h"
#include "Logging/LogMacros.h"
#include "Misc/OutputDeviceRedirector.h"

/**
 * Boot-phase timing that survives a force-close (2026-12-11: the editor
 * hung after Main Menu -> New Survival Game and had to be killed, so the
 * log never said which step it was stuck in).
 *
 *   FQRBootScope Boot(TEXT("SpawnStarterVillageAtStart"));
 *
 * logs "[QRBoot] begin <step>" and flushes the log file to disk BEFORE the
 * step runs, then "[QRBoot] <step> took N ms" (flushed again) when the
 * scope ends. After a kill, the last [QRBoot] line in
 * Saved/Logs/QuietRiftEnigma.log names the step that never finished.
 *
 * Boot only: one scope per big one-shot step. Never per tick.
 */
namespace QRBoot
{
	// Push buffered log lines to every output device, the log file included.
	inline void Flush()
	{
		if (GLog)
		{
			GLog->Flush();
		}
	}

	// A one-off "[QRBoot] ..." line, flushed to disk.
	inline void Mark(const FString& Message)
	{
		UE_LOG(LogTemp, Log, TEXT("[QRBoot] %s"), *Message);
		Flush();
	}
}

struct FQRBootScope
{
	explicit FQRBootScope(const FString& InStep)
		: Step(InStep)
		, StartSeconds(FPlatformTime::Seconds())
	{
		UE_LOG(LogTemp, Log, TEXT("[QRBoot] begin %s"), *Step);
		QRBoot::Flush();
	}

	~FQRBootScope()
	{
		UE_LOG(LogTemp, Log, TEXT("[QRBoot] %s took %.1f ms"), *Step,
			(FPlatformTime::Seconds() - StartSeconds) * 1000.0);
		QRBoot::Flush();
	}

	FQRBootScope(const FQRBootScope&) = delete;
	FQRBootScope& operator=(const FQRBootScope&) = delete;

private:
	FString Step;
	double  StartSeconds;
};
