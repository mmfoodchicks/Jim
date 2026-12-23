#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "QRTypes.h"
#include "QRSaveTypes.h"
#include "QRDefenceRules.h"
#include "QRDefenceDirector.generated.h"

class AQRArmoryRackActor;
class AQRDefencePiece;
class AQRFactionCamp;
class AQRFramePiece;
class AQRNPCActor;
class AQRNPCColonist;
class UQRInventoryComponent;
class UQRRaidPartyAI;
struct FQRRaidPlan;

/**
 * The host's view of the colony under threat (QRDefenceRules.h has the rules):
 *   • who is raiding right now, looked up once a second for everybody, so no
 *     raider and no villager searches the world on their own;
 *   • the places to defend from, which guard has which post and shift, and
 *     the alarm a manned watch post raises;
 *   • what each raiding party is after, who does what in it, what they carry
 *     off and when it is over: every party ends, whatever happens to it;
 *   • the report everybody reads afterwards (journal, one line on the HUD).
 *
 * A component of AQRGameMode, made on first use: guests have none. The
 * reports reach them through UQRColonyBoardComponent, the save through
 * UQRStoryDirector (FQRDefenceSaveData).
 */
UCLASS()
class QUIETRIFTENIGMA_API UQRDefenceDirector : public UActorComponent
{
	GENERATED_BODY()

public:
	UQRDefenceDirector();

	static UQRDefenceDirector* Get(const UObject* WorldContext);

	virtual void TickComponent(float DeltaTime, ELevelTick TickType,
		FActorComponentTickFunction* ThisTickFunction) override;

	// ── Places ──────────────────────────────────────────
	void Enter(AQRDefencePiece* Piece);
	AQRDefencePiece* NearestPlace(QRDefence::Place What, const FVector& From, float WithinCm) const;
	bool HasPlace(QRDefence::Place What) const;
	const TArray<TWeakObjectPtr<AQRDefencePiece>>& GetPieces() const { return Pieces; }
	// A nest or a turret stands this close to here.
	bool GunWithin(const FVector& At, float Cm) const;
	// The nearest raider this gun has in its arc, in reach and in clear sight.
	// Raiders on the list only: no player, colonist, animal or guest is on it.
	AActor* RaiderFor(const AQRDefencePiece& Gun, const FVector& Muzzle) const;
	// Raiders have beaten a turret to pieces.
	void NoteWrecked(const AQRDefencePiece& Gun, const AActor* By);
	// The post this body stands on.
	AQRDefencePiece* PostHeldBy(const AActor* Who) const;
	// A lamp or floodlight burns here.
	bool IsLit(const FVector& At) const;

	// Guards: who has which post now, and who sleeps by day instead.
	bool StandsNights(const AActor* Guard) const;
	bool OnShift(const AActor* Guard) const;
	AQRDefencePiece* PostOf(const AActor* Guard) const;
	// A guard's hours (UQRNPCBrainComponent): true = theirs differ from the
	// usual now. Out on watch with the place to go to, or in bed by day.
	bool KeepsOwnHours(AQRNPCColonist& Guard, bool& bOutOnWatch, FVector& OutGo) const;

	// Rounds for a fighter from the nearest locker, armory depot or depot
	// within reach: where to go. Null = there are none anywhere near.
	// A rack takes good rounds only (QRCartridgeRules.h).
	AActor* RoundsNear(FName Rounds, const FVector& From, float WithinCm, bool bGoodOnly = false) const;
	// At that place: how many they get, and how those are loaded. Without
	// OutLoad only good ones are drawn.
	int32 DrawRounds(AActor* Source, FName Rounds, int32 Count, FName* OutLoad = nullptr) const;
	// Loose rounds back into the nearest locker or depot.
	void PutBackRounds(FName Rounds, int32 Count, const FVector& From, FName Load = NAME_None) const;

	// ── Raiders ─────────────────────────────────────────
	void Enter(UQRRaidPartyAI* Raider);
	void Leave(UQRRaidPartyAI* Raider);
	// The nearest living raider. Guards of a foreign post do not count.
	AActor* NearestRaider(const FVector& From, float WithinCm) const;
	// Somebody this raider would turn on, from the list made once a second.
	// Not = somebody they could not get at; bNotOnPosts = nobody up on a post.
	AActor* NearestVictim(const UQRRaidPartyAI& Raider, float WithinCm, const AActor* Not = nullptr, bool bNotOnPosts = false) const;
	// A manned watch post that has this place in view, raiders or not.
	const AQRDefencePiece* PostThatSees(const FVector& At) const;
	// A manned watch post has seen them, or they are among the houses.
	bool IsAlarm() const { return AlarmLeft > 0.0f; }
	bool UnderAttack() const { return Raids.Num() > 0; }

	// ── A drill ─────────────────────────────────────────────────
	// The line for whoever called it. False: it does not start.
	bool CallDrill(FString& Out);
	bool IsDrill() const { return DrillLeft > 0.0f; }
	// From each who answers the call: on the way to a place, or with none to go
	// to; and again once they are there.
	void NoteDrill(const AActor& Who, bool bHasPlace, bool bThere);

	// ── A party in the field ────────────────────────────
	// The camp has put its people down: give each their part and their way in.
	// Nobody is left to raid against: they go with what they have (AQRGameMode::AfterWipe).
	void CallOffAll();
	void RaidFielded(AQRFactionCamp& Camp, const FQRRaidPlan& Plan, const TArray<UQRRaidPartyAI*>& Party);
	// The camp's tally is closed. False when this raid was none of ours.
	bool RaidOver(int32 Serial, const AQRFactionCamp& Camp, bool bDefeated, int32 Survivors);
	// Called by the raiders:
	// at the store: fill the sack. False when nothing came of it.
	bool Loot(UQRRaidPartyAI& Raider);
	// nothing here (any more): another store worth the walk, or none.
	bool NextStore(UQRRaidPartyAI& Raider);
	void NoteHammering(const UQRRaidPartyAI& Raider, const AQRFramePiece& Piece);
	void NoteBroken(const UQRRaidPartyAI& Raider, const AQRFramePiece& Piece);
	void NoteDropped(const UQRRaidPartyAI& Raider, FName Item, int32 Count);
	void NoteTakenHome(const UQRRaidPartyAI& Raider, FName Item, int32 Count);
	void NoteLost(const UQRRaidPartyAI& Raider);
	// Called by the people of the colony:
	void NoteRanDry(const AActor& Fighter);
	void NoteNoKit(const AActor& Fighter);
	void NoteBareShelter();

	// ── What the camps see ──────────────────────────────
	const QRDefence::Look& ColonyLook() const;
	float Temptation(EQRRaidExperienceTier Tier) const;

	void Capture(FQRDefenceSaveData& Out) const;
	// Raiders are not saved. What they carry off goes into the save as goods
	// lying where they are.
	void CaptureSacks(TArray<FQRWorldItemSaveData>& Out) const;
	void Restore(const FQRDefenceSaveData& In);
	const TArray<FQRRaidReport>& GetReports() const { return Reports; }

	// "north", "south-west": where this lies from the middle of the colony.
	FString SideOf(const FVector& At) const;

private:
	struct FBody
	{
		TWeakObjectPtr<AActor> Actor;
		FString Name;
		float Health = 0.0f;
		bool bCounted = false;
		bool bDead = false;
	};
	struct FRaid
	{
		int32 Serial = 0;
		TWeakObjectPtr<AQRFactionCamp> Camp;
		FName CampId;
		QRDefence::Tier Tier = QRDefence::Tier::Competent;
		QRDefence::Goal Goal = QRDefence::Goal::None;
		TArray<TWeakObjectPtr<UQRRaidPartyAI>> Party;
		FVector Stage = FVector::ZeroVector;
		FVector Anchor = FVector::ZeroVector;
		float Seconds = 0.0f;
		int32 Size = 0;
		int32 Lost = 0;
		bool bHungry = false, bNight = false, bLeaderDown = false;
		bool bLeaving = false, bNothingLeft = false, bTurnedBack = false;
		bool bToldComing = false, bToldBreach = false;
		int32 Had[6] = {};
		int32 Taken[6] = {};
		TMap<FName, int32> TakenHome;
		TMap<FName, int32> Dropped;
		TArray<FString> Broken;
		int32 GunShots = 0;                                 // by nests and turrets
		TSet<TWeakObjectPtr<const AActor>> Silent;          // guns told about already
		TMap<TWeakObjectPtr<const AActor>, bool> WasWorn;   // before the first blow
		TArray<FBody> People;
		QRDefence::Facts Facts;
		float Morale = 0.0f;
	};

	void LookForRaiders();
	void WatchAndWarn(float Seconds);
	void ShareOutGuards();
	void WorkGuns();
	// Places a guard stands at, in the order they are taken.
	TArray<AQRDefencePiece*> PostsInOrder() const;
	void KeepStocked();
	void MindRaid(FRaid& Raid, float Seconds);
	void CallOff(FRaid& Raid, bool bNow);
	FRaid* RaidOf(const UQRRaidPartyAI& Raider);
	FRaid* RaidFor(const FName& CampId, int32 Serial);
	void WriteReport(const FRaid& Raid, const AQRFactionCamp& Camp, bool bDefeated, int32 Survivors);
	void Publish() const;
	void Tell(const FString& Line) const;

	// Stores that hold some of this, best first for this kind of raider.
	AActor* StoreFor(const FRaid& Raid, QRDefence::Goal Goal, const FVector& From, const AActor* Not) const;
	static int32 HeldBy(const AActor* Store, QRDefence::Goal Goal);
	void PlanWay(const FRaid& Raid, UQRRaidPartyAI& Raider) const;
	bool WayIn(const FRaid& Raid, const FVector& From, const AActor& Store, FVector& OutBefore, FVector& OutBehind, bool& bOutOpen) const;
	void TakeALook() const;
	bool IsNight() const;

	TArray<TWeakObjectPtr<AQRDefencePiece>> Pieces;
	TArray<TWeakObjectPtr<UQRRaidPartyAI>> Raiders;
	TArray<TWeakObjectPtr<AActor>> Victims;
	TMap<TWeakObjectPtr<AActor>, TWeakObjectPtr<AQRDefencePiece>> Posts;
	TSet<TWeakObjectPtr<AActor>> NightGuards;
	// Posts with a guard for the day and one for the night: they change over.
	TSet<TWeakObjectPtr<AQRDefencePiece>> SharedPosts;
	TArray<FRaid> Raids;

	UPROPERTY()
	TArray<FQRRaidReport> Reports;

	mutable QRDefence::Look Seen;
	mutable TArray<FVector4> Lamps;      // place, and how far it reaches
	mutable double SeenAt = -1.0e9;

	float AlarmLeft = 0.0f;
	int32 Rings = 0;                     // strokes of the alarm still to come
	float DrillLeft = 0.0f;              // seconds the drill still runs
	double LastDrill = -1.0e9;           // game hours; not saved
	TArray<FString> DrillGoing, DrillThere, DrillNowhere;
	void EndDrill(bool bBroken);
	int32 Beat = 0;
	mutable bool bPublished = false;     // the board has these reports
};
