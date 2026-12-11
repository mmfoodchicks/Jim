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


/**
 * A boot step that spans many frames (the loading-screen world build runs
 * each stage under a per-frame time budget, so an RAII scope can't wrap
 * it). Same log contract as FQRBootScope:
 *
 *   "[QRBoot] begin stage <Name>"                        (Begin, flushed)
 *   "[QRBoot] stage <Name> took N ms work over F frame(s), W s wall"
 *                                                        (End, flushed)
 *
 * AddFrame(WorkSeconds) once per frame the stage did work. Not a per-tick
 * log: it only logs at Begin and End.
 */
struct FQRBootStage
{
	void Begin(const FString& InStage)
	{
		if (bActive) End(TEXT("(superseded)"));
		Stage         = InStage;
		StartSeconds  = FPlatformTime::Seconds();
		WorkSeconds   = 0.0;
		Frames        = 0;
		bActive       = true;
		UE_LOG(LogTemp, Log, TEXT("[QRBoot] begin stage %s"), *Stage);
		QRBoot::Flush();
	}

	void AddFrame(double InWorkSeconds)
	{
		if (!bActive) return;
		WorkSeconds += InWorkSeconds;
		++Frames;
	}

	void End(const FString& Note = FString())
	{
		if (!bActive) return;
		bActive = false;
		UE_LOG(LogTemp, Log, TEXT("[QRBoot] stage %s took %.1f ms work over %d frame(s), %.2f s wall%s%s"),
			*Stage, WorkSeconds * 1000.0, Frames, FPlatformTime::Seconds() - StartSeconds,
			Note.IsEmpty() ? TEXT("") : TEXT(" -- "), *Note);
		QRBoot::Flush();
	}

	bool   IsActive() const { return bActive; }
	double GetElapsedSeconds() const { return bActive ? FPlatformTime::Seconds() - StartSeconds : 0.0; }
	const FString& GetStage() const { return Stage; }

private:
	FString Stage;
	double  StartSeconds = 0.0;
	double  WorkSeconds  = 0.0;
	int32   Frames       = 0;
	bool    bActive      = false;
};
