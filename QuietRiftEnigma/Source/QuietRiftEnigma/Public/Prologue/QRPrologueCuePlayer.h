#pragma once
#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "TimerManager.h"
#include "Prologue/QRPrologueTypes.h"
#include "QRPrologueCuePlayer.generated.h"

class UAudioComponent;
class UDataTable;
class USoundBase;

USTRUCT()
struct FQRLiveCue
{
	GENERATED_BODY()
	UPROPERTY() TObjectPtr<UAudioComponent> Audio;
	FName CueId;
	EQRCueBus Bus = EQRCueBus::SFX;
	float BaseVolume = 1.f;
	bool bLoop = false;
	bool bDucker = false;
};

// Plays DT_PrologueCues rows: picks the take, keeps the bus rules and hands
// the line to the subsystem as a subtitle. A row with no sound still takes
// its time, so the prologue paces the same with or without audio.
// Owned by UQRPrologueSubsystem; nothing else should make one.
UCLASS()
class QUIETRIFTENIGMA_API UQRPrologueCuePlayer : public UObject
{
	GENERATED_BODY()
public:
	void Start(UWorld* InWorld);
	void Shutdown();

	// Seconds the cue takes; 0 = unknown cue. A PA cue asked for while another
	// PA cue is speaking waits its turn and still returns its length.
	float Play(FName CueId, AActor* Source);
	void StopBus(EQRCueBus Bus, float FadeSeconds);
	void StopCue(FName CueId, float FadeSeconds);
	void StopAll(float FadeSeconds);
	void SetBusLowPass(EQRCueBus Bus, float CutoffHz);
	bool IsVoicePlaying() const;
	bool HasCue(FName CueId) const;

private:
	static constexpr int32 BusCount = 7;

	UPROPERTY() TObjectPtr<UDataTable> Cues;
	UPROPERTY() TArray<FQRLiveCue> Live;
	TWeakObjectPtr<UWorld> PlayWorld;
	FTimerHandle UpkeepTimer;

	struct FWaitingCue { FName CueId; TWeakObjectPtr<AActor> Source; };
	TArray<FWaitingCue> PaQueue;

	double BusyUntil[BusCount] = {};
	float LowPassHz[BusCount] = {};
	double DuckUntil = 0.0;
	float DuckLevel = 1.f;
	TSet<FName> WarnedCues;

	const FQRPrologueCueRow* FindRow(FName CueId) const;
	USoundBase* PickSound(const FQRPrologueCueRow& Row) const;
	float StartNow(FName CueId, const FQRPrologueCueRow& Row, AActor* Source);
	void Upkeep();
	double Now() const;
	static bool IsVoiceBus(EQRCueBus Bus);
	static void ApplyLowPass(UAudioComponent* Audio, float CutoffHz);
};
