#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Prologue/QRAssessmentRules.h"
#include "Prologue/QRPrologueRules.h"
#include "Prologue/QRPrologueTypes.h"
#include "QRAssessmentStation.generated.h"

class AQRAssessmentTarget;
class AQRCharacter;
class AQRStrikePad;
class UBoxComponent;
class UQRPrologueSubsystem;

/**
 * One of the fourteen stations of the readiness assessment in the Well. The
 * row of DT_PrologueAssessment with its id says what is asked, the boxes say
 * where: the ship's map script puts them. It asks for its line and its key
 * prompt when the player stands in it and it is the first one open there,
 * watches for the one thing it teaches, and reports to the director. What
 * counts as done is in QRAssessmentRules.h.
 */
UCLASS()
class QUIETRIFTENIGMA_API AQRAssessmentStation : public AActor
{
	GENERATED_BODY()

public:
	AQRAssessmentStation();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Prologue")
	FName StationId;

	// Places, not things: nothing collides with them.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Prologue") TObjectPtr<UBoxComponent> ZoneBox;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Prologue") TObjectPtr<UBoxComponent> StartBox;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Prologue") TObjectPtr<UBoxComponent> FinishBox;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Prologue") TObjectPtr<UBoxComponent> FailBox;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Prologue") TObjectPtr<UBoxComponent> CoverBox;

	virtual void Tick(float DeltaSeconds) override;

	// Everything before it that has to be done is done.
	bool IsOpen() const;
	bool IsDone() const { return bDone; }

	// Matos is waiting for the last signature.
	static bool WaitsForSignOff(const UWorld* World);
	// The station a locker, rack or axe box belongs to: the one that asks for it and has it in its zone.
	static const AQRAssessmentStation* ForLocker(const AActor* Locker);

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	const FQRAssessmentStationRow* Row() const;
	AQRCharacter* Player() const;
	static bool Holds(const UBoxComponent* Box, const FVector& Point);
	bool IsMyTurn();
	void Begin(AQRCharacter& Who);
	void StandDown();
	void Pass();
	void Listen(AQRCharacter& Who);
	bool Check(AQRCharacter& Who, float DeltaSeconds);   // true = done
	void Help(float DeltaSeconds);
	void Prompt(const FString& Progress = FString());

	bool CheckLamps(const AQRCharacter& Who, float DeltaSeconds);
	bool CheckPlacards(const AQRCharacter& Who, float DeltaSeconds);
	bool CheckRange(AQRCharacter& Who, float DeltaSeconds);
	bool CheckScreen(bool bOpenNow);
	void ShineLamp(int32 Index, const FLinearColor& Tone, float Strength);

	void HandleTarget(AQRAssessmentTarget* Target);
	void HandlePad(AQRStrikePad* Pad);
	UFUNCTION() void HandleVault();
	UFUNCTION() void HandleReload();
	UFUNCTION() void HandleInteract(AActor* Target);
	UFUNCTION() void HandleStation(FName Which, EQRStationEvent Event);

	UPROPERTY() TObjectPtr<UDataTable> Table;
	UPROPERTY() TObjectPtr<UQRPrologueSubsystem> Hub;
	TWeakObjectPtr<AQRCharacter> Heard;                 // whose signals are bound
	TArray<TWeakObjectPtr<AQRAssessmentStation>> All;   // of this map, in order
	TArray<TWeakObjectPtr<AActor>> Marks;               // lamps or placards, in order

	QRPrologueRules::FStationPlan Plan;                 // the same as the director's
	TArray<FName> PlanIds;

	bool bInside = false, bActive = false, bDone = false;
	bool bIntroSaid = false;
	float QuietFor = 0.f, IntroEnds = 0.f, PromptBackIn = -1.f;
	QRAssessment::FHelp Clock;

	QRAssessment::FSprint Sprint;
	QRAssessment::FGap Gap;
	QRAssessment::FRange Range;
	QRAssessment::FHold Look;
	float ShortFor = 0.f;
	int32 MarksDone = 0;                                // lamps: how many; placards: one bit each
	int32 Blows = 0;
	bool bVaulted = false, bEntered = false, bSigned = false;
	bool bWasOpen = false;                              // a screen that has to be closed again
	bool bAte = false, bDrank = false;
	float LastHunger = -1.f;
	int32 LastWater = -1;
	int32 LastFood = 0;                                 // pieces in the pack
};
