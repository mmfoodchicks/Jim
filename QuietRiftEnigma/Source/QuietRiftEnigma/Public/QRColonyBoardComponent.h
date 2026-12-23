#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "QRCampLife.h"
#include "QRDefenceRules.h"
#include "QRFoodLore.h"
#include "QRPenDirector.h"
#include "QRPowerNote.h"
#include "QRRouteNote.h"
#include "QRSaveTypes.h"
#include "QRTypes.h"
#include "QRColonyBoardComponent.generated.h"

class AQRCharacter;
class AQRFactionCamp;
class AQRNPCActor;
class UQRParleyWidget;

// One mission as every player reads it. The server resolves the words,
// so a guest never needs the game mode or the mission tables.
USTRUCT()
struct FQRBoardLine
{
	GENERATED_BODY()

	UPROPERTY() FName Id;
	UPROPERTY() FString Title;
	UPROPERTY() FString Detail;
	UPROPERTY() int32 Done=0;
	UPROPERTY() int32 Target=0;
	UPROPERTY() int32 HoursLeft=0;
	UPROPERTY() bool bCanAbandon=false;
	UPROPERTY() bool bSideQuest=false;   // Detail says what to do; Target 0 = waits for an answer
	UPROPERTY() bool bHasLocation=false;
	UPROPERTY() FVector Location=FVector::ZeroVector;
};

// What one department's desk is asking for right now.
USTRUCT()
struct FQRDeskNote
{
	GENERATED_BODY()

	UPROPERTY() EQRNPCRole Desk=EQRNPCRole::Unassigned;
	UPROPERTY() FString Note;
};

// A side quest that waits for an answer, as every player reads it. Written on
// the host (UQRMissionQuests), names, prices and all.
USTRUCT()
struct FQRQuestNote
{
	GENERATED_BODY()

	UPROPERTY() FName Id;
	// Who or what gets the answer: a person of the camp, somebody at the
	// fence, a thing out there.
	UPROPERTY() TObjectPtr<AActor> Holder;
	UPROPERTY() FString Title;
	UPROPERTY() FString Words;
	UPROPERTY() TArray<FString> Ways;
	UPROPERTY() TArray<FString> Prices;    // what it costs, or why it is shut
	UPROPERTY() uint8 Shut=0;              // bit per way
	UPROPERTY() int32 HoursLeft=0;         // 0 = it can wait
};

// The last undertaking of the Root Cause ending, as the journal shows it. The
// host writes the sentences: who is where and what is missing is known there.
USTRUCT()
struct FQRRootRow
{
	GENERATED_BODY()
	UPROPERTY() FString Name;              // "The Still Choir"
	UPROPERTY() FString Words;             // how it stands
	UPROPERTY() uint8 Number=0;            // for an order that names it (UQRStoryDirector::OrderOf)
	UPROPERTY() uint8 Orders=0;            // 1 = somebody can be sent there, 2 = called home
};
USTRUCT()
struct FQRRootBoard
{
	GENERATED_BODY()
	UPROPERTY() uint8 Stage=0;             // QRRoot::EStage
	UPROPERTY() uint8 Way=0;               // QRRoot::EWay
	UPROPERTY() uint8 Ready=0;             // sites with everything in place
	UPROPERTY() uint8 Need=0;
	UPROPERTY() FString Status;            // where it stands and what is next
	UPROPERTY() FString Wait;              // why it cannot begin although the sites are ready
	UPROPERTY() TArray<FString> Shut;      // by way: why it cannot be chosen, empty = it can
	UPROPERTY() TArray<FQRRootRow> Sites;  // those the colony knows
};

// The main story as every player reads it. The words are in
// QRStoryRules.h, which host and guest both have; only numbers travel.
USTRUCT()
struct FQRStoryBoard
{
	GENERATED_BODY()

	// Index into QRStory::Table. -1 = no story (creative) or story over.
	UPROPERTY() int8 Mission=-1;
	// One per objective line of Mission: the reading, and what is asked.
	UPROPERTY() TArray<int32> Have;
	UPROPERTY() TArray<int32> Want;
	// Lines already met (bit per line).
	UPROPERTY() int32 LineBits=0;
	// The same for the ways to the council while they are open (Ways: one bit
	// each), so the journal shows them all: QRStory::MaxLines places each, in order.
	UPROPERTY() uint8 Ways=0;
	UPROPERTY() TArray<int32> WayHave;
	UPROPERTY() TArray<int32> WayWant;
	UPROPERTY() int32 WayBits=0;
	// Missions finished (bit per mission) and the day of each (0 = unknown).
	UPROPERTY() int64 Finished=0;
	UPROPERTY() TArray<int32> DoneDays;
	// Where the hint points, when the player would know (a survivor calling).
	UPROPERTY() bool bHasPlace=false;
	UPROPERTY() FVector Place=FVector::ZeroVector;
	// QRStory::Ending the council chose, and the outcome record.
	UPROPERTY() uint8 Ending=0;
	UPROPERTY() TArray<FString> Report;
	// The names under Places in the journal, sorted. The journal itself is
	// kept on the host's machine, so a guest reads them here.
	UPROPERTY() TArray<FString> Places;
	// The trail to the capital (UQRStoryDirector::TrailText): leads by kind,
	// what is known of the place, the day it was found, and how wide the
	// search area on the maps is.
	UPROPERTY() TArray<int32> Trail;
	UPROPERTY() uint8 Obscura=0;
	UPROPERTY() int32 ObscuraDay=0;
	UPROPERTY() int32 TrailM=0;
	UPROPERTY() FQRRootBoard Root;
	UPROPERTY() bool bOn=false;
};

// People who mean to leave together, the camps of those who did, and what is
// left of a colony that ended. The host writes the sentences (UQRLegacyDirector).
USTRUCT()
struct FQRLegacyBoard
{
	GENERATED_BODY()
	UPROPERTY() FString Trouble;           // who, when and over what; empty = nobody
	UPROPERTY() TArray<FString> Ways;      // what would keep them, the surest first
	UPROPERTY() TArray<FString> Camps;     // one line a camp: where, how they stand to us, what would bring them home
	UPROPERTY() TArray<FString> Page;      // the journal page; empty = no colony ended here
	UPROPERTY() int32 EndDay=0;
	UPROPERTY() bool bOver=false;          // and nobody lives here now

	bool operator==(const FQRLegacyBoard& Other) const
	{
		return Trouble==Other.Trouble && Ways==Other.Ways && Camps==Other.Camps && Page==Other.Page &&
			EndDay==Other.EndDay && bOver==Other.bOver;
	}
};

// A note somebody found and read: the row of QRPaperRules.h, and where it lay.
USTRUCT()
struct FQRPaperNote
{
	GENERATED_BODY()

	UPROPERTY() FName Id;
	UPROPERTY() FString Where;
};

/**
 * The colony's public record, on the game state so it reaches guests.
 * Written by the mission director once a second on the server; the
 * mission tracker and the settlement panel only read it.
 */
UCLASS()
class QUIETRIFTENIGMA_API UQRColonyBoardComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UQRColonyBoardComponent();

	UPROPERTY(Replicated) TArray<FQRBoardLine> Lines;
	UPROPERTY(Replicated) TArray<FQRDeskNote> Desks;
	// A stalled crew's lead says what would get them moving. Empty when none.
	UPROPERTY(Replicated) FString CrewRequest;
	// The standing "study something" goal is still open.
	UPROPERTY(Replicated) bool bSurveyOpen=false;
	// The first steps of a new camp (QRStarterSteps.h); 0 = done or not asked.
	UPROPERTY(Replicated) uint8 FirstSteps=0;
	// The main questline (UQRStoryDirector).
	UPROPERTY(Replicated) FQRStoryBoard Story;
	// People who break away, and a colony that ended (UQRLegacyDirector).
	UPROPERTY(Replicated) FQRLegacyBoard Legacy;
	// What people know about eating the wild things here (UQRFoodLore).
	UPROPERTY(Replicated) TArray<FQRFoodNote> Foods;
	// What the raids cost, newest first (UQRDefenceDirector writes it).
	UPROPERTY(Replicated) TArray<FQRRaidReport> Raids;
	// The pens and the animals people keep (UQRPenDirector).
	UPROPERTY(Replicated) TArray<FQRPenNote> Pens;
	UPROPERTY(Replicated) TArray<FQRAnimalNote> Animals;
	// How the crew lives: food, water, health, homes (UQRCampLife).
	UPROPERTY(Replicated) TArray<FQRCampLine> Camp;
	// How bold the hunters around the camp are, and why (UQRPredatorDirector).
	UPROPERTY(Replicated) FString Hunters;
	// What the player wants kept in stock, by QRStock::Good (QRStockRules.h).
	UPROPERTY(Replicated) TArray<int32> Wishes;
	// Somebody wants to sleep and who is waited for; empty when nobody does (UQRNightDirector).
	UPROPERTY(Replicated) FString Night;

	// Side quests that wait for an answer (UQRMissionQuests, UQRMissionSheetWidget).
	UPROPERTY(Replicated) TArray<FQRQuestNote> Quests;
	// Notes and logs that were found and read, in the order of QRPaperRules.h (UQRPaperDirector).
	UPROPERTY(Replicated) TArray<FQRPaperNote> Papers;
	// Every grid: what it makes, needs and lacks (UQRPowerGridSubsystem, UQRPowerSheetWidget).
	UPROPERTY(Replicated) TArray<FQRGridNote> Grids;

	// Rounds between depots, and the depots one could go to (UQRRouteDirector).
	UPROPERTY(Replicated) TArray<FQRRouteNote> Routes;
	UPROPERTY(Replicated) TArray<FQRStoreNote> Stores;

	static UQRColonyBoardComponent* Get(const UObject* WorldContext);
	FString DeskNote(EQRNPCRole Desk) const;

	// Shots, blows on a wall and the alarm, for people no player controls:
	// every machine plays them (QRDefenceDirector.cpp).
	static void Noise(const UObject* WorldContext, const FVector& At, QRDefence::Sound What);
	UFUNCTION(NetMulticast, Unreliable) void Multicast_Noise(FVector At, uint8 What);

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
};

// The orders a settlement panel can send. Values travel in the request.
namespace QRSettlement
{
	enum ActionId { Select=1, Roster, Assign, Release, Promote, Dismiss, Work, Escort, Recall,
		Store, Take, CycleFocus, Abandon, BurnBed, LimeBed, Scrub, Sow /* the food is the record */, ValueRoll=20, FullRoll=23,
		SetUse=30 /* what a depot is for; the kind is the record */,
		SetWish=31 /* how much of a good is wanted; "Timber 50" is the record */,
		CallDrill=32 /* at a leader's office */,
		DraftRoute=33 /* only the panel's own: what the next line of a new round says */,
		StartRoute=34 /* a round from this depot; the record says where and how */,
		EndRoute=35 /* the round's number is the record */ };
}

// The orders the parley panel can send: to the person at another camp's gate,
// and to people who ask to be let into this one.
namespace QRParley
{
	enum ActionId { PutOne=60, PutFive, PutAll, BackOne, BackFive, BackAll, ClearTable, Deal, Gift, TakeIn=70, SendOn };
}

// One stack somebody has put on the table at another camp's gate.
USTRUCT()
struct FQRTradeLine
{
	GENERATED_BODY()

	UPROPERTY() FGuid Item;
	UPROPERTY() int32 Count=0;
	// From the camp's shelf, not from the player's pack.
	UPROPERTY() bool bTheirs=false;
};

DECLARE_MULTICAST_DELEGATE_TwoParams(FQRColonyAnswer, const FString& /*Message*/, bool /*bDone*/);

/**
 * A player's line to the colony. The panel sends an order as ids only;
 * the server checks reach, membership and stock, carries it out and
 * answers with the sentence the panel shows. Host and guest use the
 * same path. Added to each player pawn by the mission director.
 */
UCLASS()
class QUIETRIFTENIGMA_API UQRColonyRelayComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UQRColonyRelayComponent();

	static UQRColonyRelayComponent* For(const AQRCharacter* Player);

	// Any machine: asks the host, under the next number of this player's pack
	// (UQRInventoryComponent::Ask). The panels call this.
	void Server_Order(AActor* Site, uint8 Action, AActor* Subject, FGuid Item, FName Record);
	UFUNCTION(Server, Reliable)
	void Server_NumberedOrder(int32 Number, AActor* Site, uint8 Action, AActor* Subject, FGuid Item, FName Record);

	// The Last Council: a player commits the colony's course (QRStory::Ending),
	// or gives an order for the last undertaking (UQRStoryDirector::EOrder). The
	// answer comes back through Client_Answer like any other order.
	UFUNCTION(Server, Reliable)
	void Server_CommitCourse(uint8 Course);

	UFUNCTION(Client, Reliable)
	void Client_Answer(const FString& Message, bool bDone);

	// Somebody from another camp (AQRCampEnvoy at their gate, AQRRefugee at
	// yours) turns to this player: open the parley panel on their screen, or
	// close it when it is already open.
	UFUNCTION(Client, Reliable)
	void Client_OpenParley(AQRNPCActor* Who);

	// Host: this player's pack took something in (UQRInventoryComponent::
	// OnItemQuantityAdded). The missions count it for them.
	UFUNCTION() void HandlePickup(FName ItemId, int32 Qty);

	// The sheet of a side quest that waits for an answer (Quests above).
	UFUNCTION(Client, Reliable)
	void Client_OpenQuest(FName Quest);

	FQRColonyAnswer OnAnswer;

	// The panel opened by Client_OpenParley (this player's machine only).
	TWeakObjectPtr<UQRParleyWidget> Parley;

	// What this player has put on the table at another camp's gate. Only
	// stack ids: nothing leaves either side before the deal.
	UPROPERTY(Replicated)
	TArray<FQRTradeLine> Table;
	// Whose table it is (server).
	TWeakObjectPtr<AQRFactionCamp> TableWith;

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
};
