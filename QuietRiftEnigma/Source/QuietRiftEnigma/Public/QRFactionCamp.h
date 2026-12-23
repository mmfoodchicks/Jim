#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameplayTagContainer.h"
#include "QRTypes.h"
#include "QRCampRules.h"
#include "QRFactionCamp.generated.h"

class UStaticMeshComponent;
class USphereComponent;
class UQRCampPeople;
class UQRCampSimComponent;
class UQRLeaderComponent;
class UQRFactionComponent;
class UQRInventoryComponent;
class UQRItemInstance;
class AQRCampEnvoy;
class AQRCharacter;
struct FQRCampSaveData;
struct FQRTradeLine;


/**
 * One other AI camp — Master GDD §30 "factions operate under the same
 * pressures as the player." Hosts:
 *
 *   • UQRCampSimComponent  : population / military / resources sim
 *                            (ticks game-hours via GameMode)
 *   • UQRLeaderComponent   : LeadershipAptitude drives raid quality
 *   • UQRFactionComponent  : faction membership + reputation
 *
 * The worldgen pipeline auto-spawns one of these at each
 * FactionSatellite POI placement so the world starts with several
 * autonomous camps that grow + raid on their own schedule.
 *
 * The Concordat itself stays as AQRVanguardColony (mega-faction
 * special-cased); these are the regular AI camps that surround it.
 *
 * Camps come in kinds (QRCampRules.h). Four kinds talk: they keep one
 * person at the edge of the camp (AQRCampEnvoy) while a player is near,
 * and a camp on good terms with the colony never raids it. Raider
 * splinters and the Concordat garrison never talk. How a camp stands to
 * the colony is its Faction relation to Faction.Player, and nothing else.
 */
UCLASS(BlueprintType, Blueprintable)
class QUIETRIFTENIGMA_API AQRFactionCamp : public AActor
{
	GENERATED_BODY()

public:
	AQRFactionCamp();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "QR|Camp")
	TObjectPtr<USphereComponent> AreaSphere;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "QR|Camp")
	TObjectPtr<UStaticMeshComponent> CampMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "QR|Camp")
	TObjectPtr<UQRCampSimComponent> Sim;

	// Guards, walkers and the one who leads, while a player is near.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "QR|Camp")
	TObjectPtr<UQRCampPeople> Folk;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "QR|Camp")
	TObjectPtr<UQRLeaderComponent> Leader;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "QR|Camp")
	TObjectPtr<UQRFactionComponent> Faction;

	// "the Commonwealth camp in the north-east": every machine works it out
	// from the kind and the place. The spawner's own name for the garrison stays.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Camp")
	FText DisplayName;

	// Which kind of camp this is: a QRCamp::Kind, dealt from the world seed
	// by the camp's place among the faction sites.
	UPROPERTY(ReplicatedUsing = OnRep_KindId, BlueprintReadOnly, Category = "QR|Camp")
	uint8 KindId = static_cast<uint8>(QRCamp::Kind::Splinter);

	// A camp placed by hand: its kind (0 to 5, QRCamp::Kind). -1 = dealt.
	UPROPERTY(EditAnywhere, Category = "QR|Camp", meta = (ClampMin = "-1", ClampMax = "5"))
	int32 PlacedKind = -1;

	// NPC actor class spawned for each raid-party member. Defaults to
	// AQRNPCActor; designer can swap to a faction-themed soldier.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Camp")
	TSubclassOf<class AQRNPCActor> RaiderClass;

	// Where an arriving raid party appears (S4-P4): this far (cm) out from
	// its target, on the camp's side. A camp closer than that spawns the
	// party at its own door, as before.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Camp",
		meta = (ClampMin = "2000", ClampMax = "100000"))
	float RaidStagingDistanceCm = 30000.0f;

	// Drops effective leadership to 0 and applies a hostility decay.
	// Call when the camp's leader NPC is killed by the player or in
	// faction-vs-faction combat. The sim then reads chaotic leadership
	// (poor decisions, rash raids) until the player kills the camp
	// off entirely or it recovers (recovery is a follow-up feature).
	UFUNCTION(BlueprintCallable, Category = "QR|Camp")
	void OnLeaderDied();

	// What a raider brings home, into the stores or onto the shelf (host).
	void TakeIn(UQRInventoryComponent& Sack);

	// The leader walks with a raid of at least this many (0 = never).
	// That raider dying in the field is what calls OnLeaderDied.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Camp|Raid", meta = (ClampMin = "0"))
	int32 LeaderMarchPartySize = 5;

	// The leader's raider left the field (died, got home, or was pulled
	// by a load): they may lead a later raid if still alive.
	void NoteLeaderLeftField() { bLeaderInField = false; }
	// They put the gun down, and it is not decided what becomes of them.
	void NoteLeaderOut() { bLeaderInField = true; }
	// Led away as a prisoner, and home again (UQRCaptiveDirector).
	void OnLeaderTaken();
	void OnLeaderBack();

	// What a loaded save says about this camp's leader. Dead: the same
	// lasting state as OnLeaderDied, without the one-off hostility drop (the
	// saved hostility already carries it). Alive: back as they were, when
	// they died later in the session that loads the older save.
	void RestoreLeader(bool bAlive);

	// ── The camp as a neighbour ──────────────────────────────────

	QRCamp::Kind Kind() const { return static_cast<QRCamp::Kind>(KindId); }

	// A camp made by people who left the colony together (UQRLegacyDirector,
	// QRLegacyRules.h): who spoke for them, and what they left over
	// (QRMorale::Cause). It keeps house and trades as the Free Scavengers do,
	// under its own name and with its own memory. Empty = not one of those.
	UPROPERTY(ReplicatedUsing = OnRep_KindId)
	FString Founder;
	UPROPERTY(ReplicatedUsing = OnRep_KindId)
	uint8 LeftOver = 0;
	bool IsOurOwn() const { return !Founder.IsEmpty(); }
	// Server, set before BeginPlay: how they thought of us when they went, and
	// the game hour of that evening.
	float PartingTrust = 0.0f;
	double LeftAtHour = 0.0;
	// Where their trust in the colony comes to rest when nobody does anything.
	float RestingTrust() const;
	// What is said at the gate, by how they stand to you, and about themselves. Any machine.
	FString Greeting() const;
	FString WhoTheyAre() const;

	// How they stand to the player's colony. Replicated with the relation.
	float Trust() const;
	EQRFactionStance Stance() const;
	bool OnGoodTerms() const;      // friendly or allied: they trade
	bool MayRaidColony() const;

	// "Commonwealth camp in the north-east", to start a line with.
	FString Title() const;

	// Server. Everybody is told when the change crosses into another stance.
	void ChangeTrust(float Delta);
	// Server. Somebody spoke with them today: two quiet days start again.
	void NoteContact() { QuietFor = 0.0f; bMet = true; }
	// Server, for the story: somebody has talked with them, and how often they
	// were helped or traded with.
	bool HasMet() const { return bMet; }
	int32 DealingsSoFar() const { return Dealings; }

	// Server, from the sim's clock: forgetting, the shut gate, the person there.
	void PassHours(float Hours);

	// Server, from the person at the gate.
	void EnvoyHurt(AQRCharacter* By);
	void EnvoyDied(AQRCharacter* By);

	// ── Trade and aid (QRCampTrade.cpp) ──────────────────────────

	// What they have out today, by kind and by what the camp can spare
	// (QRTradeRules.h). What you give them lies here until the next morning.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "QR|Camp")
	TObjectPtr<UQRInventoryComponent> Goods;

	// Whole days left of food, water and medicine, and how many they are
	// (QRCamp::DaysIn, QRCamp::PeopleIn). Anybody at the gate can see it.
	UPROPERTY(Replicated)
	int32 Larder = 0;

	// What they ask for one of theirs, or give for one of yours. 0 = they do
	// not take it. Any machine.
	int32 PriceOf(const UQRItemInstance* Item, bool bTheirs) const;
	// How many more of this they would buy before the next morning.
	int32 WantsMore(const UQRItemInstance* Item) const;
	// How many of this it takes to fill their store of it, as a gift.
	int32 RoomForGift(const UQRItemInstance* Item) const;
	// What this stack would add to their stores, for Count of it: the store
	// (QRCamp::Store, Stores = none) and the person-days.
	static int32 HelpFrom(const UQRItemInstance* Item, int32 Count, float& OutPersonDays);

	// Server. One order from the parley panel. Table is that player's own.
	FString RunParley(AQRCharacter* Player, int32 Action, const FGuid& Item, TArray<FQRTradeLine>& Table, bool& bDone);

	// ── People who leave (UQRNeighbourDirector) ──────────────────

	// Server. Why a group would walk out of here now; Count = nobody would.
	QRCamp::Why WantsOut() const;
	// Server. They go. Returns how many: 0 when nobody is left to go. Many =
	// so many at most, 0 = two or three, as the dice fall.
	int32 LetGo(QRCamp::Why Reason, uint32 Seed, int32 Many = 0);
	// Server. People from elsewhere join this camp.
	void TakeInto(int32 People);
	// Server. Its people have gone elsewhere (UQRCampMoves): given up, and nobody
	// is left to come and ask us for a place.
	void Empty();
	// Given up: no raids, nobody at the gate, and it never comes back.
	bool HasFallen() const { return bFallen; }

	// ── At home (UQRCampPeople) ──────────────────────────────────

	// Server. The leader is here, not dead, held by us or out with a raid.
	bool IsLeaderHome() const;
	bool HasGateKeeper() const;
	// Server. Those who fought for it have had enough. The camp is given up;
	// the capital's garrison lays down its arms instead.
	void DrivenOut(AQRCharacter* By);

	// The Director (QRCampHome::Fate) and what became of his garrison. Only
	// the capital's own camp uses these.
	UPROPERTY(Replicated)
	uint8 ImrieFate = 0;
	UPROPERTY(Replicated)
	bool bStoodDown = false;
	int32 ImrieDay = 0;                    // the day it was decided
	bool OnTerms() const;
	void BreakTerms();
	// Server. What becomes of him, and everybody is told.
	void SettleImrie(uint8 Fate);
	// The capital's camp in this world, or null.
	static AQRFactionCamp* Garrison(const UObject* WorldContext);
	// Its people leave the colony alone. False without a capital.
	static bool CapitalAtPeace(const UObject* WorldContext);

	// To the nearest living player on foot, cm. Very far when there is none.
	double NearestPlayerCm() const;

	void CaptureNeighbour(FQRCampSaveData& Out) const;
	void RestoreNeighbour(const FQRCampSaveData& Data);

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	void SettleKind();
	void SettleName();
	UFUNCTION() void OnRep_KindId();
	UFUNCTION() void HandleStance(FGameplayTag Other, EQRFactionStance NewStance);
	void TendGate();
	void SpawnEnvoy();
	// Trade: a new morning's goods, and back into the stores with the old.
	void KeepShelf();
	void ClearShelf();
	void TrimTable(const AQRCharacter* Player, TArray<FQRTradeLine>& Table) const;
	FString Bargain(AQRCharacter* Player, TArray<FQRTradeLine>& Table, bool& bDone);
	FString TakeGift(AQRCharacter* Player, TArray<FQRTradeLine>& Table, bool& bDone);
	void NoteStores();
	int32 ShelfDay = 0;           // the day the goods were put out
	// Taken from us in raids and not bought back yet. It stays on the shelf
	// from day to day; a camp that gives up leaves it lying there.
	TMap<FName, int32> Spoils;
	void SettleSpoils();
	float AidToday = 0.0f;        // trust won today by help, and by trade
	float TradeToday = 0.0f;
	bool bMet = false;            // somebody has talked with them
	int32 Dealings = 0;           // deals made and gifts taken, ever
	bool bFallen = false;
	int32 Leaving = 0;            // a bit per QRCamp::Why nobody has walked out over yet

	void Fall(bool bDriven);
	void TellPlayers(const FText& Line) const;

	UPROPERTY(Transient) TObjectPtr<AQRCampEnvoy> Envoy;
	EQRFactionStance LastStance = EQRFactionStance::Unknown;
	bool bRestoring = false;
	float QuietFor = 0.0f;        // game hours without a word
	float GateShutHours = 0.0f;   // nobody at the gate for this long
	float WoundQuietHours = 0.0f; // one wound counts per hour
	float DriftOwed = 0.0f;       // hours of forgetting not applied yet
	int32 GateKeeper = 0;         // how many have stood there before this one
	// Launch = early-warning HUD message only; nobody spawns yet.
	UFUNCTION()
	void HandleRaidLaunched(struct FQRRaidPlan Plan);

	// March over: spawn the party at the staging point.
	UFUNCTION()
	void HandleRaidArrived(struct FQRRaidPlan Plan);

	// The last raider of a fielded party is accounted for: tell the colony.
	UFUNCTION()
	void HandleRaidEnded(int32 RaidSerial, bool bDefeated, int32 Survivors);

	// Ground under XY (WorldStatic, from far above), else FallbackZ.
	FVector GroundAt(const FVector& XY, float FallbackZ) const;

	// Track whether the leader is still alive — sim reads this via the
	// component's accessor. Cleared by OnLeaderDied.
	bool bLeaderAlive = true;
	// One leader, one raid at a time.
	bool bLeaderInField = false;
	// The camp goes on without its leader; their two numbers are kept.
	void LoseLeader();
	float SimLeadership = 5.0f;
	float LeaderAptitude = 5.0f;
public:
	UFUNCTION(BlueprintPure, Category = "QR|Camp")
	bool IsLeaderAlive() const { return bLeaderAlive; }
};
