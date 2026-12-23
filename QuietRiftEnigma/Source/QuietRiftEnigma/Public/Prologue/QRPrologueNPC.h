#pragma once

#include "CoreMinimal.h"
#include "QRNPCActor.h"
#include "QRInteractable.h"
#include "Prologue/QRPrologueTypes.h"
#include "QRPrologueNPC.generated.h"

class UDataTable;
class UQRPrologueSubsystem;

/**
 * One of the people on the ship. DT_ProloguePassengers says who, the nodes of
 * DT_PrologueDialogue say what. They speak in subtitles (or a recorded line,
 * when there is one) while the player stands or walks: F begins, F again goes
 * on to the next line, walking off ends it, and coming back takes it up where
 * it stopped. Nothing on the ship can hurt them.
 *
 * The director asks for a scene with the beat PRO_Say_<Node>; whoever owns the
 * node says it and reports <Node>_L<n> as each line starts and <Node>_End.
 */
UCLASS()
class QUIETRIFTENIGMA_API AQRPrologueNPC : public AQRNPCActor, public IQRInteractable
{
	GENERATED_BODY()

public:
	AQRPrologueNPC();

	// Row of DT_ProloguePassengers, e.g. CRW_UMEH.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Prologue")
	FName PassengerId;

	virtual void Tick(float DeltaSeconds) override;

	virtual bool CanInteract_Implementation(AQRCharacter* By) const override;
	virtual FText GetInteractPrompt_Implementation(AQRCharacter* By) const override;
	virtual void Interact_Implementation(AQRCharacter* By) override;

	bool IsTalking() const { return !Node.IsNone(); }

	// For a scene that places them itself: no turning, no talk, no moving about.
	void HoldStill(bool bHold);
	void StandAt(const FVector& Feet, float Yaw);

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual FQRNPCAppearance MakeDefaultAppearance() const override;
	virtual EQRNPCUniform ComputeUniform() const override;

private:
	const FQRPassengerRow* Row() const;
	void Say(FName NodeId, int32 FromLine, bool bForTheScene);
	void NextLine();
	void Hush();
	bool IsSeen(const FVector& Point) const;
	void TickPlace(float DeltaSeconds);
	bool FindCradleSpot(FVector& OutFeet) const;

	UFUNCTION() void HandleState(EQRPrologueState OldState, EQRPrologueState NewState);
	UFUNCTION() void HandleBeat(FName BeatId);

	UPROPERTY() TObjectPtr<UDataTable> Passengers;
	UPROPERTY() TObjectPtr<UDataTable> Lines;
	UPROPERTY() TObjectPtr<UQRPrologueSubsystem> Hub;

	FString SpokenName;              // as the lines write it: "Umeh"
	FName Node, FirstNodeOfTalk;     // what is being said
	int32 LineIndex = 0;             // the next line of it
	float LineLeft = 0.f;
	bool bScene = false;             // the director asked: goes on wherever the player walks
	FName BrokenOffAt;               // where the player walked off
	int32 BrokenOffLine = 0;
	bool bSaidFirst = false;
	float OpensIn = -1.f;            // AutoTalkOnState, unless the director asks before
	float HomeYaw = 0.f;
	bool bToCradle = false, bToHide = false, bHeld = false;
};
