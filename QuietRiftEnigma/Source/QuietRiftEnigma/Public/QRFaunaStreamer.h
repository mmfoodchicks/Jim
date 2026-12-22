#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Wildlife/QRFaunaCells.h"
#include "Wildlife/QRHerdRules.h"
#include "QRFaunaStreamer.generated.h"

class AQRWildlifeBase;
class AQRWorldGenSpawner;
class UQRWorldGenSubsystem;
struct FStreamableHandle;
struct FQRMilkedSave;
struct FQRHerdSaveData;

// One hunted territory slot, as the save keeps it. Only slots that have
// lost animals are stored.
struct FQRFaunaCellRecord
{
	int32  X = 0;
	int32  Y = 0;
	uint8  Slot = 0;
	uint8  Lost = 0;
	double AtHour = 0.0;   // game hour the recovery clock last moved
	uint8  Taken = 0;      // of the slot's elite; gone for good
};

struct FQRFaunaLiveGroup
{
	UClass* Cls = nullptr;
	FVector Anchor = FVector::ZeroVector;
	int32   HerdId = 0;
	int32   Size = 0;
	int32   Queued = 0;
	bool    bFarLastSweep = false;
	bool    bElite = false;
	bool    bAway = false;     // out on a visit to the camp (Lead)
	bool    bGoing = false;    // on the way home: leaves once nobody looks
	bool    bHunters = false;  // follow the herds that cross their ground
	bool    bHerd = false;     // on its round (QRHerdRules.h)
	bool    bWalking = false;  // from one pasture to the next
	FVector Ground = FVector::ZeroVector;   // where it feeds or hunts, whatever the hour
	double  U = 0.5;           // its place inside the territory
	double  V = 0.5;
	TArray<TWeakObjectPtr<AQRWildlifeBase>> Members;
	TArray<TWeakObjectPtr<AActor>> Told;    // who has been told what it is doing
};

struct FQRFaunaQueued
{
	FIntVector Key = FIntVector::ZeroValue;
	int32 Member = 0;
};

struct FQRFaunaViewer
{
	FVector At = FVector::ZeroVector;
	FVector Eye = FVector::ZeroVector;
	FVector Facing = FVector::ForwardVector;
};

/**
 * Keeps wildlife around every player on the whole map.
 *
 *  - The map is cut into territories (three worldgen cells a side). Each
 *    has three slots; what a slot holds comes from the world seed, the
 *    cell and the biome's UQRFaunaSpawnRule, so the same valley holds the
 *    same herd every visit (QRFaunaCells.h).
 *  - Groups appear whole, out of sight, in a ring around any player, and
 *    leave when calm, unhurt, wild, far from everyone and unwatched.
 *  - Herds stand at water around dawn and dusk and near caves at night
 *    where the cell has them; hunters settle toward the nearest herd.
 *  - Five species keep no territory: their herds walk a round of four
 *    pastures by a clock of their own (QRHerdRules.h, QRFaunaHerds.cpp),
 *    and the hunters whose ground they cross follow them.
 *  - A slot remembers animals killed or tamed out of it and gets one
 *    back every RecoverHoursPerHead game hours.
 *  - Cost: a hard cap on live animals, a few spawns per frame, and only
 *    its own lists are walked. Nothing here scans all actors.
 *
 * Replaces AQRWorldGenSpawner's one-shot fill in game worlds while
 * qr.FaunaStream is 1. Authority only.
 */
UCLASS()
class QUIETRIFTENIGMA_API AQRFaunaStreamer : public AActor
{
	GENERATED_BODY()

public:
	AQRFaunaStreamer();

	// qr.FaunaStream: 1 = stream (default), 0 = the old one-shot fill.
	static bool IsEnabled();
	static AQRFaunaStreamer* Find(const UWorld* World);
	static AQRFaunaStreamer* Ensure(UWorld* World);

	// Save glue. Restore may run before the world is generated.
	static void Capture(UWorld* World, TArray<FQRFaunaCellRecord>& Out);
	static void Restore(UWorld* World, const TArray<FQRFaunaCellRecord>& In);
	static void CaptureMilked(UWorld* World, TArray<FQRMilkedSave>& Out);
	static void RestoreMilked(UWorld* World, const TArray<FQRMilkedSave>& In);

	// Animals per km2 before the biome rule's own multiplier.
	UPROPERTY(EditAnywhere, Category = "QR|Fauna", meta = (ClampMin = "0"))
	float FaunaPerKm2 = 14.0f;

	// Never more streamed animals alive than this.
	UPROPERTY(EditAnywhere, Category = "QR|Fauna", meta = (ClampMin = "0"))
	int32 MaxLive = 90;

	UPROPERTY(EditAnywhere, Category = "QR|Fauna", meta = (ClampMin = "1", ClampMax = "16"))
	int32 SpawnsPerFrame = 2;

	// Groups are set up once their anchor is this near a player...
	UPROPERTY(EditAnywhere, Category = "QR|Fauna", meta = (ClampMin = "100"))
	float AppearRangeM = 520.0f;

	// ...and may leave beyond this (hysteresis). Watched animals wait
	// until FarRangeM.
	UPROPERTY(EditAnywhere, Category = "QR|Fauna", meta = (ClampMin = "150"))
	float LeaveRangeM = 720.0f;

	UPROPERTY(EditAnywhere, Category = "QR|Fauna", meta = (ClampMin = "200"))
	float FarRangeM = 1000.0f;

	// Nothing appears nearer than this, seen or not.
	UPROPERTY(EditAnywhere, Category = "QR|Fauna", meta = (ClampMin = "0"))
	float TooCloseM = 120.0f;

	// Inside this range a group only appears behind terrain or a player's back.
	UPROPERTY(EditAnywhere, Category = "QR|Fauna", meta = (ClampMin = "0"))
	float SightRangeM = 260.0f;

	// Game hours for one lost animal to be replaced.
	UPROPERTY(EditAnywhere, Category = "QR|Fauna", meta = (ClampMin = "0"))
	float RecoverHoursPerHead = 36.0f;

	UFUNCTION(BlueprintCallable, Category = "QR|Fauna")
	void ResetAll(bool bForgetHunting);

	UFUNCTION(BlueprintPure, Category = "QR|Fauna")
	int32 GetLiveCount() const { return LiveAnimals; }

	// An animal somebody feeds but has not tamed, outside any herd: should
	// they give up on it, it leaves like the rest once nobody is near.
	void Mind(AQRWildlifeBase* Animal);

	// A wild animal gives milk once in its time, however often its herd comes
	// and goes. Game hours; QRFaunaTraits::NeverMilked when nobody did.
	void NoteMilked(const AQRWildlifeBase& Animal, double Hour);
	double MilkedAt(const AQRWildlifeBase& Animal) const;

	// ── Night visits to the camp (UQRPredatorDirector) ──
	// A pack of hunters on its own ground, as many heads as are left of it.
	struct FPack
	{
		FIntVector Key = FIntVector::ZeroValue;
		UClass* Cls = nullptr;
		int32 Heads = 0;
		int32 HerdId = 0;
		double AwayCm = 0.0;
	};
	// Those within Range of a place by night. Elites keep to their ground.
	void PacksAround(const FVector& At, double Range, TArray<FPack>& Out);
	// Hunters without ground of their own here.
	FPack PassingThrough(const FVector& At, UClass* Cls, int32 Heads) const;
	// The middle of a pack's ground.
	FVector GroundOf(const FIntVector& Key) const;
	// Dark ground MinCm to MaxCm from a place where nobody can see them step
	// out, on the side of Toward if there is any.
	bool FindStage(const FVector& Around, const FVector& Toward, double MinCm, double MaxCm, FVector& Out) const;
	// The pack leaves its ground and turns up at Stage. False when it cannot
	// tonight: somebody is looking at it, or it is hurt or busy.
	bool Lead(const FPack& Pack, const FVector& Stage);
	// Who is there of a pack that was led out. False once the pack is gone.
	bool MembersOf(const FIntVector& Key, TArray<AQRWildlifeBase*>& Out, int32& OutStillToCome) const;
	// It is over for them: each goes as soon as nobody sees it.
	void SendOff(const FIntVector& Key);
	// One of a pack died where nobody was.
	void NoteLost(const FPack& Pack, int32 Heads);

	// ── Herds on their round (QRFaunaHerds.cpp) ──
	struct FHerdNote
	{
		FText   Name;             // of one animal
		int32   Heads = 0;
		FVector At = FVector::ZeroVector;
		FVector Next = FVector::ZeroVector;   // the pasture after this one
		double  DaysLeft = 0.0;   // until it sets out, or until it arrives
		bool    bWalking = false;
	};
	// Every herd within reach of a path, wherever on the map it runs.
	void HerdsAlong(const TArray<FVector>& Way, double WithinCm, TArray<FHerdNote>& Out);
	// Herds people met again at another pasture, so far.
	int32 GetHerdsTracked() const { return Tracked; }
	void PassHerdDays(double Days);           // qr.Herds
	static void CaptureHerds(UWorld* World, FQRHerdSaveData& Out);
	static void RestoreHerds(UWorld* World, const FQRHerdSaveData& In);

	virtual void Tick(float DeltaTime) override;

protected:
	virtual void BeginPlay() override;

private:
	UFUNCTION()
	void HandleWorldGenComplete();

	struct FRolled
	{
		QRFaunaCells::FGroup Group;
		UClass* Cls = nullptr;
		FVector Anchor = FVector::ZeroVector;
		bool    bPredator = false;
		bool    bElite = false;
		const QRHerd::FHabit* Habit = nullptr;   // it moves on: Anchor is its first pasture
	};
	struct FHerd
	{
		FRolled Rolled;
		FVector Pastures[QRHerd::Stops];
		double  Start = 0.0;      // where on its round when the clock began
		double  LookAgain = 0.0;  // world seconds
	};

	float  CellCm() const;
	double NowHours() const;
	FIntPoint CellAt(const FVector& P) const;
	void   GatherViewers(TArray<FQRFaunaViewer>& Out) const;
	double NearestViewer(const TArray<FQRFaunaViewer>& Viewers, const FVector& P) const;
	bool   InFrontOfAnyone(const TArray<FQRFaunaViewer>& Viewers, const FVector& P, double Within) const;
	bool   SeenByAnyone(const TArray<FQRFaunaViewer>& Viewers, const FVector& P) const;

	bool   RollSlot(const FIntPoint& Cell, int32 Slot, bool bNight, FRolled& Out);
	// bTooEarly: the ground it depends on has not streamed in yet.
	FVector PlaceGroup(const FIntPoint& Cell, int32 Slot, const FRolled& R, bool bNight, double HourOfDay, bool& bTooEarly);
	bool   TryGroup(const FIntPoint& Cell, int32 Slot, const TArray<FQRFaunaViewer>& Viewers, bool bPriming);
	// How many are left of it now.
	int32  HeadsLeft(const FIntVector& Key, const FRolled& R);
	// Set up out of sight at Anchor. Null: not now.
	FQRFaunaLiveGroup* Appear(const FIntVector& Key, const FRolled& R, const FVector& Anchor,
		const TArray<FQRFaunaViewer>& Viewers, bool bPriming);
	// Where hunters lie in wait, seen from their own ground.
	FVector HuntingGround(const FIntPoint& Cell, int32 Slot, const FRolled& R, bool bNight);
	// Where grazers are at this hour, seen from the ground they feed on.
	FVector ByTheClock(const FVector& Graze, int32 Slot, double U, double V, double HourOfDay) const;
	double HourOfDay() const;
	void   RefreshCells(const TArray<FQRFaunaViewer>& Viewers, bool bPriming);

	// QRFaunaHerds.cpp
	void   TickHerdClock();
	bool   Feeds(const FVector& At, const UClass* Cls);
	FHerd  HerdOf(const FIntVector& Key, const FRolled& R);
	FVector HerdAt(const FHerd& Herd, double Days, QRHerd::FWhere* OutWhere = nullptr, FVector* OutNext = nullptr) const;
	void   RefreshHerds(const TArray<FQRFaunaViewer>& Viewers, bool bPriming);
	void   MoveGroups();
	void   NoticeHerds();
	void   Sweep(const TArray<FQRFaunaViewer>& Viewers);
	void   CountLosses();
	bool   SpawnQueued(const FQRFaunaQueued& Q, const TArray<FQRFaunaViewer>& Viewers, bool bPriming);
	bool   FindGround(const FVector& XY, FHitResult& Hit) const;
	UClass* ResolveClass(const struct FQRFaunaEntry& Entry);
	void   Warm(UClass* Cls);

	TWeakObjectPtr<AQRWorldGenSpawner> RuleSource;
	TWeakObjectPtr<UQRWorldGenSubsystem> WorldGen;
	int32 KnownSeed = 0;
	bool  bSeedKnown = false;
	bool  bWasNight = false;

	TMap<FIntVector, FQRFaunaLiveGroup> Live;        // (cell x, cell y, slot)
	TMap<FIntVector, QRFaunaCells::FCellMemory> Memory;
	TMap<FIntPoint, uint8> Cells;                    // slots already settled, as bits
	TArray<TWeakObjectPtr<AQRWildlifeBase>> Strays;  // see Mind
	TMap<FIntPoint, double> Milked;                  // (herd, member): game hour
	TArray<FQRFaunaQueued> Queue;
	int32 LiveAnimals = 0;

	TMap<FIntVector, FHerd> Herds;                   // those whose round may bring them near a player
	TSet<FIntPoint> Combed;                          // territories looked through for them
	TMap<FIntVector, int32> Met;                     // the pasture where somebody last saw a herd
	int32 Tracked = 0;
	double HerdDays = -1.0;                          // their clock; below 0: not started
	double HerdHour = -1.0;                          // game hour it was last moved on
	double Spoilt = 0.0;                             // 0..1, by storms
	QRHerd::FSpot Colony;
	bool  bColony = false;
	double NextColonyLook = 0.0;
	double NextHunterLook = 0.0;
	double NextHerdWord = 0.0;
	QRFaunaCells::EPlace LastPlace = QRFaunaCells::EPlace::Feed;

	TMap<FSoftObjectPath, UClass*> ClassCache;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UClass>> HeldClasses;
	TArray<TSharedPtr<FStreamableHandle>> WarmHandles;

	float RefreshCooldown = 0.0f;
	float SweepCooldown = 0.0f;
	float RuleSearchCooldown = 0.0f;
};
