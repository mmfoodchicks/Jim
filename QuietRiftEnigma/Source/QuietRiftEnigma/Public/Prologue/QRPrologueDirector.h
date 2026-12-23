#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Prologue/QRPrologueTypes.h"
#include "Prologue/QRPrologueRules.h"
#include "QRPrologueDirector.generated.h"

class UQRPrologueSubsystem;
class UDataTable;
class AQRCharacter;
class APlayerController;

// Runs the ship prologue from title card to the surface (PROLOGUE_DESIGN.md 9).
// Spawned by AQRPrologueGameMode; nothing is placed in the map.
//
// Every part another track supplies has a stand-in here, so the prologue
// reaches the surface with only this class, the tables and a floor:
//   no NPC answers "PRO_Say_<Node>"  -> the node is shown as subtitles
//   no actor tagged PRO_Station      -> the assessment passes itself
//   no AQRCryoPodActor               -> the cradle is "walk up and press Interact"
//   no cradle or cinematic actor     -> the beat table is played as sound and text
// and every wait has a time limit that ends at the surface.
UCLASS(NotPlaceable)
class QUIETRIFTENIGMA_API AQRPrologueDirector : public AActor
{
	GENERATED_BODY()
public:
	AQRPrologueDirector();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	void JumpToState(EQRPrologueState Target);    // dev: QRPro_Jump
	void PassAllStations();
	// bWithBridge: black, the fall's last seven seconds of sound, then travel.
	void BeginHandoff(bool bWithBridge);

private:
	UFUNCTION() void HandleStationEvent(FName StationId, EQRStationEvent Event);
	UFUNCTION() void HandleBeat(FName BeatId);
	UFUNCTION() void HandleSequenceFinished(EQRPrologueSequence Sequence);
	UFUNCTION() void HandleSkip(EQRPrologueSkip What);

	UPROPERTY() TObjectPtr<UQRPrologueSubsystem> Hub;
	UPROPERTY() TObjectPtr<UDataTable> BeatTable;
	UPROPERTY() TObjectPtr<UDataTable> StationTable;
	UPROPERTY() TObjectPtr<UDataTable> DialogueTable;

	// ── State ────────────────────────────────────────────────────
	float StateSeconds = 0.f;
	EQRPrologueState Furthest = EQRPrologueState::None;
	void EnterState(EQRPrologueState NewState);
	void TickTitleCard();
	void TickMedBay(float DeltaSeconds);
	void TickShipOpen(float DeltaSeconds);
	void TickPostAssessment();
	void TickSequence(float DeltaSeconds);
	void TickHandoff(float DeltaSeconds);

	// ── Speech: ask an NPC, narrate if nobody answers ────────────
	FName PendingSayNode;
	float PendingSaySeconds = 0.f;
	FName NarrateNode;
	int32 NarrateLine = 0;
	float NarrateLeft = 0.f;
	void RequestSay(FName NodeId);
	void StartNarration(FName NodeId);
	void TickSpeech(float DeltaSeconds);

	// Cues played one after another (Reyes's briefing).
	TArray<FName> CueChain;
	float CueChainLeft = 0.f;
	void TickCueChain(float DeltaSeconds);

	// ── Med bay ──────────────────────────────────────────────────
	bool bBleedGiven = false;
	bool bWaitingForBandage = false;
	float BandageSeconds = 0.f;
	void GiveBleedLesson();

	// ── Assessment ───────────────────────────────────────────────
	TArray<FName> StationIds;                 // in Order
	TArray<FText> StationNames;
	QRPrologueRules::FStationPlan Plan;
	QRPrologueRules::FPaScheduler Announcer;
	bool bStationsInMap = false;
	bool bWellBriefed = false;
	bool bSelfPassQueued = false;
	void RefreshObjective();

	// ── After the assessment ─────────────────────────────────────
	QRPrologueRules::FPostReminders Reminders;
	bool bRealCradle = false;
	TWeakObjectPtr<AActor> StandInCradle;
	bool bCradlePromptUp = false;

	// ── Pod and fall ─────────────────────────────────────────────
	struct FBeat { FName Id; FQRPrologueBeatRow Row; };
	TArray<FBeat> SequenceBeats;              // the running sequence's rows, by time
	QRPrologueRules::FTimelineCursor BeatCursor;
	QRPrologueRules::FHoldSkip HoldSkip;
	EQRPrologueSequence RunningSequence = EQRPrologueSequence::Pod;
	float SequenceSeconds = 0.f;
	float SequenceLength = 0.f;
	bool bSequenceRunning = false;
	bool bOwnRunner = false;                  // false: another actor plays the beats, this class only watches the clock
	bool bSkipToBridge = false;
	bool bNothingToShow = false;   // the tables are not seeded: straight to the surface, not "seen"
	void StartSequence(EQRPrologueSequence Sequence, float FromSeconds, bool bForceOwnRunner);
	void RunBeat(FName BeatId, const FQRPrologueBeatRow& Row);
	void FinishSequence();

	// ── Handoff ──────────────────────────────────────────────────
	bool bHandoffBridge = false;
	bool bTravelStarted = false;
	float TravelSeconds = 0.f;

	// Where the player first stood: the way back after a fall or a death.
	FVector SafeSpot = FVector::ZeroVector;
	FRotator SafeFacing = FRotator::ZeroRotator;
	bool bSafeSpotSet = false;
	void Travel();
	void OpenSurfaceDirectly();

	// ── Helpers ──────────────────────────────────────────────────
	float FadeAlpha = 0.f;
	void FadeTo(float Alpha, float Seconds, FLinearColor Tint = FLinearColor::Black);
	APlayerController* LocalPC() const;
	AQRCharacter* PlayerCharacter() const;
	AActor* FindTagged(FName ActorTag) const;
	bool AnyActorOfClassNamed(const TCHAR* ClassName) const;
	bool IsActionDown(FName ActionName, const FKey& FallbackKey, const FKey& FallbackPad) const;
};
