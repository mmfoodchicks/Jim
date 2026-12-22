#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "QRSaveTypes.h"
#include "QRStoryRules.h"
#include "QRStoryDirector.generated.h"

struct FQRStoryBoard;
class AQRGameMode;
class AQRCharacter;
class UQRCraftingComponent;

/**
 * The main questline, MQ_000 to MQ_029. The rules and the words are in
 * QRStoryRules.h (engine-free, tested by Tools/Tests/story_rules.cpp);
 * this only reads the world into numbers, pays what a mission pays and
 * tells the players.
 *
 * Host only. It sits on the game mode, is made by UQRMissionDirector on
 * first use and is looked at on that director's 1 Hz beat. It reads state
 * that already exists; the only events it listens for are the two the
 * world keeps no record of: something finished at a Camp Workbench, and
 * a player reaching a landmark (which it writes into the journal's Places).
 *
 * Which missions are finished lives in AQRGameMode::CompletedMissionIds,
 * as for every other mission, so it is saved even without the story
 * record; FQRStorySaveData adds the days, the remembered lines, the
 * council's choice and the outcome record.
 */
UCLASS()
class QUIETRIFTENIGMA_API UQRStoryDirector : public UActorComponent
{
	GENERATED_BODY()

public:
	UQRStoryDirector();

	UPROPERTY() FQRStorySaveData Record;

	// One look at the world: at most one mission completes.
	void Look();

	// Fill the replicated board from the last look.
	void Publish(FQRStoryBoard& Out) const;

	// The Last Council. Course is a QRStory::Ending. Returns the sentence
	// to show the player who asked.
	FString Commit(uint8 Course, bool& bOutDone);

	// A save was applied: forget what was read from the old world.
	void Loaded();

	// The current mission's index in QRStory::Table, -1 when none.
	int32 CurrentMission() const { return Mission; }

	// The council chose the escape and its night is not over: the craft is
	// being fuelled, and raiders see it (AQREscapeCraft::DrawsRaids).
	bool IsFuelling() const;

	// ── The trail to the capital (QRObscuraTrail.cpp) ─────────────
	// Somebody has stood before it and knows what it is.
	bool HasFoundCapital() const;
	// The colony has asked around enough for the capital to hear of it: its
	// posts keep one guard more (AQRCapitalOutpost).
	static bool CapitalIsWary(const UObject* Near);
	// The journal's page, read off the board on every machine. No title: no page.
	static FString TrailTitle(const FQRStoryBoard& Board);
	static FString TrailText(const FQRStoryBoard& Board);
	void GiveLeads(int32 Many);

private:
	QRStory::Facts Seen{};
	int32 Mission=-1;
	int32 ReadyLooks=0;
	QRStory::Mask LastFinished=0;
	bool bPlaceKnown=false;
	FVector Place=FVector::ZeroVector;
	// The beacon as last seen, and when its silence was last spoken of.
	bool bBeaconStands=false, bBeaconOnAir=false;
	double SilenceSaidAt=-1000.;
	// A finished escape craft stands. Whether ship parts drew raiders at the
	// last look (-1: not looked since a load), and when that was last said.
	bool bCraftReady=false;
	int8 RaidersDrawn=-1;
	double DrawnSaidAt=-1000.;
	double LoadedAt=-1000.;
	// Places in the journal by name, for the guests, and how many are sent.
	TArray<FString> PlaceNames;
	static constexpr int32 PlacesSent=200;

	// How wide the search area on the maps is now, 0 = none.
	int32 TrailM=0;
	int32 FollowTrail(AQRGameMode& Mode, const TArray<AQRCharacter*>& Players, const TArray<int32>& Now);

	AQRGameMode* Game() const;
	QRStory::Mask FinishedMask(const AQRGameMode& Mode) const;
	QRStory::Mask SkippedMask() const;
	void ReadFacts(AQRGameMode& Mode, const TArray<AQRCharacter*>& Players);
	void RecordPlaces(const TArray<AQRCharacter*>& Players);
	void NoteSignal(const AQRGameMode& Mode, bool bOnAir, float Sent);
	void NoteShipParts(const AQRGameMode& Mode);
	// The night after the council: true once a dawn has counted.
	bool JudgeDawn(const AQRGameMode& Mode);
	void Finish(AQRGameMode& Mode, int32 Index, bool bQuietly);
	void WriteReport(AQRGameMode& Mode);

	UFUNCTION()
	void HandleWorkbenchCraft(FName RecipeId, const TArray<FName>& OutputItemIds);

	TSet<TWeakObjectPtr<UQRCraftingComponent>> Heard;
};
