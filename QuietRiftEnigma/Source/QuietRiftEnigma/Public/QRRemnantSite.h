#pragma once

#include "CoreMinimal.h"
#include "Engine/TimerHandle.h"
#include "GameFramework/Actor.h"
#include "QRInteractable.h"
#include "QRRemnantRules.h"
#include "QRRootCauseRules.h"
#include "QRTypes.h"
#include "QRRemnantSite.generated.h"

class AQRCharacter;
class AQRFactionCamp;
class AQRGameMode;
class AQRNPCActor;
class UQRStoryDirector;
class UParticleSystemComponent;
class UPointLightComponent;
class UStaticMesh;
class UStaticMeshComponent;
struct FQRRemnantSaveData;
namespace QRRemnant { struct FPlan; struct FStone; }

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnRemnantWakeStateChanged,
	EQRRemnantWakeState, NewState);

// Somebody busy at a site. Several can be, at different things.
USTRUCT()
struct FQRRemnantWork
{
	GENERATED_BODY()
	UPROPERTY() TObjectPtr<AQRCharacter> Who;
	UPROPERTY() uint8 Job = 0;             // QRRemnant::EJob
	UPROPERTY() uint8 Spot = 0;            // QRRemnant::ESpot
	UPROPERTY() uint8 Percent = 0;
	// Server.
	float Done = 0.0f;                     // seconds
	float HealthThen = 0.0f;
};

/**
 * A Remnant site: a place some 50 m across with a heart and three to five
 * spots worth reaching. Four a world (AQRWorldGenSpawner), one of each design;
 * the first two are the Still Choir and the Cinderjaw Engine.
 *
 * What it is made of comes from the seed (QRRemnantLayout.h): every machine
 * puts up the same stones by itself, on ground the server measured. They stand
 * while a player is within a few hundred metres. What it does comes from
 * QRRemnantRules.h: people coming deep, noise, power and taking things raise
 * its level, being left alone lowers it, and the level makes the state.
 *
 * F: search a spot, feed a slab, study it, read language fragments, speak to
 * it, set up a relay, cut its heart out. All of these take a while; F again
 * stops. The server decides; the state, what is open and what was taken
 * replicate.
 *
 * Who holds it is a second thing beside its state (QRRemnantHold.cpp). One site
 * of a world has a garrison of the capital from the start. Whoever is driven
 * out wants it back; a relay of ours gives research and a thing a day and draws
 * a party every few days; a site whose heart was cut out is nobody's any more.
 *
 * In the last undertaking of the Root Cause ending the story takes hold of
 * several sites at once through their relays (QRRootCause.cpp).
 */
UCLASS(BlueprintType, Blueprintable)
class QUIETRIFTENIGMA_API AQRRemnantSite : public AActor, public IQRInteractable
{
	GENERATED_BODY()

public:
	AQRRemnantSite();

	// The thing in the middle, one mesh per design. Always there; the rest of
	// the place is put up round it.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "QR|Remnant")
	TObjectPtr<UStaticMeshComponent> StructureMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "QR|Remnant")
	TObjectPtr<UPointLightComponent> PulseLight;

	// Which design. The spawner sets it before BeginPlay.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, ReplicatedUsing = OnRep_Design, Category = "QR|Remnant")
	EQRRemnantStructureType Kind = EQRRemnantStructureType::SignalSpire;

	// Stable id ("Remnant_00" to "Remnant_03"), set by the spawner in the order
	// worldgen placed them. The same in every session of a world: seed and save
	// go by it.
	UPROPERTY(BlueprintReadOnly, Category = "QR|Remnant")
	FName SiteId;

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_State, Category = "QR|Remnant")
	EQRRemnantWakeState WakeState = EQRRemnantWakeState::Dormant;

	UPROPERTY(BlueprintAssignable, Category = "QR|Remnant|Events")
	FOnRemnantWakeStateChanged OnWakeStateChanged;

	// Puts it into a state at once (cheats, missions). Everything else goes
	// through Stir.
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "QR|Remnant")
	void SetWakeState(EQRRemnantWakeState NewState);

	// Remnant research for a study while it sleeps; more when it is awake.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Remnant|Study", meta = (ClampMin = "0"))
	float BaseStudyPoints = 40.0f;

	// One study per site per this many game hours.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Remnant|Study", meta = (ClampMin = "0"))
	float StudyCooldownGameHours = 24.0f;

	// Total game hours at the last study, -1 = never. Server.
	UPROPERTY(BlueprintReadWrite, Category = "QR|Remnant|Study")
	float LastStudyGameHour = -1.0f;

	// ── For other systems ─────────────────────────────────────────────────

	FString GetSiteName() const;             // "The Still Choir"
	FName GetCodexId() const;                // "REM_STILL_CHOIR"
	QRRemnant::EDesign GetDesign() const;
	QRRemnant::EWake GetWake() const;
	bool IsTaken(QRRemnant::ESpot Spot) const { return (TakenBits >> int32(Spot)) & 1; }
	bool IsOpen(QRRemnant::ESpot Spot) const { return (OpenBits >> int32(Spot)) & 1; }
	// Where the thing of a spot is. False while the place does not stand here.
	bool WhereIs(QRRemnant::ESpot Spot, FVector& Out) const;
	uint32 GetSeed() const { return Seed; }
	// On the ground before the threshold, where people come in.
	FVector WayIn() const;

	// Server: something happened there that wakes it (QRRemnant::Kick*).
	void Stir(QRRemnant::ECause Why, float Amount);

	// ── Who holds it (QRRemnantHold.cpp) ────────────────────────────────

	// Server sets, everybody sees. A garrison set this way is the capital's.
	QRRemnant::EHold GetHold() const { return QRRemnant::EHold(HeldBy); }
	void SetHold(QRRemnant::EHold NewHold);
	// Whose people hold it, or want it back. Empty = nobody's.
	const FString& GetHolderName() const { return HolderName; }
	int32 GetGuardsUp() const { return GuardsUp; }
	// A core or a stabilizer works in a relay of ours there. They change what
	// it calms to; with a stabilizer it never overclocks.
	UPROPERTY(ReplicatedUsing = OnRep_Look)
	bool bRelayCore = false;
	UPROPERTY(ReplicatedUsing = OnRep_Look)
	bool bRelayStabilizer = false;
	// 0 = nobody of the colony has been there, 1 = seen, 2 = studied.
	uint8 GetVisited() const { return Visited; }
	// Its page in the journal, the same on every machine.
	FString GetPageText() const;
	// How it is called on a map: "The Slab Archive, held by the Concordat".
	FString GetMapLabel() const;
	// Server: somebody comes for it now (cheats, the last undertaking).
	void SendParty();

	// ── The last undertaking (QRRootCause.cpp) ──────────────────────────

	// Which way the part in the relay is for; None = there is none in it.
	QRRoot::EWay GetRootPart() const { return QRRoot::EWay(RootPart); }
	void SetRootPart(QRRoot::EWay Way);
	// Our relay runs, the part for this way is in it, and nothing else in it
	// works against that.
	bool ReadyFor(QRRoot::EWay Way, FString* OutWhy = nullptr) const;
	// Server, all of them. Held: its state is that of the way, or of a site
	// that got away, and time and noise do not move it until LetGo.
	void HoldFor(QRRoot::EWay Way, float Grip, bool bPushNow);
	void LetGo(bool bSpent);
	float TakeNoise() { const float Out = NoiseOwed; NoiseOwed = 0.0f; return Out; }
	// People of ours are posted there: nobody simply walks in.
	void SetKept(int32 People) { Kept = People; }
	int32 GetParty() const { return Party; }
	bool IsWatched() const;                  // near enough that people fight for real
	AQRNPCActor* NearestGuard(const FVector& From, double WithinCm) const;
	void ThinParty(int32 Fell);
	void GiveUp();                           // to the party that is there
	void Vacate();                           // a garrison leaves by itself
	// What the undertaking left behind, at every site and for good.
	QRRoot::EWay GetSettled() const { return QRRoot::EWay(Settled); }
	void SetSettled(QRRoot::EWay Way);
	// Where somebody posted there stands.
	FVector KeepersSpot(int32 Number) const;

	static void All(const UWorld* World, TArray<AQRRemnantSite*>& Out);
	// How many sites people of this camp hold. Server.
	// What happened at all sites together (server).
	static int32 TallyOf(const UWorld* World, QRRemnant::ETally What);
	static int32 HeldSites(const UWorld* World, FName CampId);
	// Herds keep out of this spot: a site near it is awake or lived in.
	static bool HerdsKeepOff(const UWorld* World, const FVector& Where);

	// Server: players within reach of the middle, alive.
	void PlayersWithin(double Cm, TArray<AQRCharacter*>& Out) const;
	void TellNear(const FString& Line, double WithinCm = QRRemnant::TellCm) const;
	// Into the pack, or to the feet of somebody whose pack is full.
	bool Give(AQRCharacter& To, FName ItemId, int32 Count) const;

	// A noise somewhere: sites within earshot stir. Server.
	static void Heard(const UWorld* World, const AActor* Source, const FVector& Where, float RadiusCm);
	// Is this point inside a site? Plants and rocks keep out of them.
	static bool Covers(const UWorld* World, const FVector& Where);
	// Language fragments people of this world have read side by side.
	static int32 WordsKnown(const UWorld* World);
	static AQRRemnantSite* Nearest(const UWorld* World, const FVector& To);

	// Server. A site no save knows is left as it is.
	void Capture(FQRRemnantSaveData& Out) const;
	void Restore(const FQRRemnantSaveData& In);

	// What F does by the old way in (AQRCharacter): says why nothing happens.
	bool TryStudy(AActor* By, FText& OutMessage);

	// ── Engine ────────────────────────────────────────────────────────────

	virtual bool CanInteract_Implementation(AQRCharacter* By) const override;
	virtual FText GetInteractPrompt_Implementation(AQRCharacter* By) const override;
	virtual void Interact_Implementation(AQRCharacter* By) override;

	virtual void Tick(float DeltaTime) override;
	virtual float TakeDamage(float DamageAmount, const FDamageEvent& DamageEvent,
		AController* EventInstigator, AActor* DamageCauser) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UFUNCTION()
	void OnRep_Design();
	UFUNCTION()
	void OnRep_State();
	UFUNCTION()
	void OnRep_Look();
	UFUNCTION()
	void OnRep_Strikes();
	UFUNCTION()
	void OnRep_Pushes();

private:
	// What F would do for somebody, and what the prompt says.
	struct FOffer
	{
		QRRemnant::EJob Job = QRRemnant::EJob::None;
		QRRemnant::ESpot Spot = QRRemnant::ESpot::Heart;
		FString Text;
	};
	FOffer OfferTo(const AQRCharacter* By) const;
	FOffer SpotOffer(QRRemnant::ESpot Spot, const AQRCharacter& By) const;
	bool ShutIn(QRRemnant::ESpot Spot, const AQRCharacter& By) const;
	const FQRRemnantWork* WorkOf(const AQRCharacter* By) const;
	const FQRRemnantWork* SomebodyAt(const FOffer& What) const;
	FString StateWords() const;              // "The Still Choir: asleep"
	FString ThingName(QRRemnant::ESpot Spot) const;
	FVector Local(const FVector& World) const;

	const QRRemnant::FPlan* GetPlan();
	float GroundAt(int32 Foot) const;
	void Register(bool bHere);               // among the sites of its world

	// ── Every machine ──
	void LookAround();                       // every two seconds
	double NearestCm() const;                // this machine's players
	bool MeasureGround();                    // server
	bool GroundUnder(double X, double Y, double& OutZ) const;
	void RaiseSome();
	UStaticMeshComponent* Raise(const QRRemnant::FStone& Stone);
	void Furnish();
	void PutAway();
	void ApplyDesignVisual();
	void ShowState();
	void MoveLids(float DeltaTime);
	void Dress(float DeltaTime);             // light and sound
	void Sound(const TCHAR* Cue, float Volume, float Pitch);
	void Wear(UStaticMeshComponent* Part, int32 Matter) const;
	UMaterialInterface* StuffOf(int32 Matter) const;
	double SharedClock() const;              // the same on every machine

	// ── Server ──
	const AQRGameMode* Game() const;
	void LiveBeat(float Seconds);
	void PassTime(float Rate);
	void Changed(QRRemnant::ECause Why);
	void UpdateOpen();
	void Feel(AQRCharacter& Who, const FVector& At, double Away, float Seconds);
	void Greet(AQRCharacter& Who);
	void RunEye(float Seconds);
	void Strike(float Harm, float ReachCm);
	bool EyeSees(const AActor& Who) const;
	FVector EyeWorld() const;
	void Begin(AQRCharacter* By, const FOffer& What);
	void Stop(const AQRCharacter* By);
	void WorkOn(float DeltaTime);
	bool KeepsAt(FQRRemnantWork& Task, const QRRemnant::FPlan& P) const;
	void Finish(AQRCharacter& By, QRRemnant::EJob What, QRRemnant::ESpot Spot);
	void Study(AQRCharacter& By);
	int32 PowerWithin(double Cm, const FVector& Of) const;
	float Muffled() const;                   // how much of a stir reaches it
	int32 BurnedElsewhere() const;

	// ── Who holds it: every machine ──
	bool RelaySpot(FVector& OutLocal) const;
	bool NearRelay(const AQRCharacter& By) const;
	FString HoldWords() const;               // "held by the Concordat, 4 of them here"
	FOffer RelayOffer(const AQRCharacter& By) const;
	bool HoldOffer(const AQRCharacter& By, FOffer& Out) const;
	bool PartOffer(const AQRCharacter& By, FOffer& Out) const;    // at the relay
	bool RootOffer(const AQRCharacter& By, FOffer& Out) const;    // in the middle
	void ShowHold();

	// ── Who holds it: server ──
	void FirstHold(int32 WorldSeed, int32 Number);
	void TendHold(double NearCm, float Seconds);
	void TendGuards(float Hours, double NearCm);
	void TendParty(float Hours, float Seconds, double NearCm);
	void TendRelay(float Hours);
	void CountGuards(int32& Left);
	void CallGuardsIn();
	void PostGuard(int32 Number, int32 Many, bool bComing);
	void WalkOf(int32 Number, int32 Many, FVector& OutPost, float& OutRound, int32& OutNth, int32& OutOf) const;
	AQRFactionCamp* FindCamp(FName Id) const;
	AQRFactionCamp* WhoWants() const;
	void SomebodyComes();
	void SettleIn(int32 People);
	void DrivenOut();
	void PartyOver(bool bBeaten);
	void DropRelay();
	void FinishHold(AQRCharacter& By, QRRemnant::EJob What);
	void FitPart(AQRCharacter& By);
	void ShowAs(QRRemnant::EWake State);
	UQRStoryDirector* Story() const;
	void SetUpRelay(AQRCharacter& By);
	void CutHeart(AQRCharacter& By);
	void BlowUp();
	void WordGetsRound(QRRemnant::EDeed What) const;
	void TellAll(const FString& Line) const;
	void NoteOnMaps(const AQRCharacter* Only = nullptr) const;
	int32 RingOthers(const AQRCharacter& Reader) const;

	// ── Replicated ──
	UPROPERTY(ReplicatedUsing = OnRep_Design)
	uint32 Seed = 0;                         // 0 = not known yet
	// The ground under each foot of the plan, cm from the actor.
	UPROPERTY(Replicated)
	TArray<int16> Ground;
	UPROPERTY(ReplicatedUsing = OnRep_Look)
	uint8 OpenBits = 0;
	UPROPERTY(ReplicatedUsing = OnRep_Look)
	uint8 TakenBits = 0;
	UPROPERTY(ReplicatedUsing = OnRep_Look)
	uint8 HeldBy = 0;
	UPROPERTY(ReplicatedUsing = OnRep_Look)
	bool bEyeOpen = false;
	UPROPERTY(ReplicatedUsing = OnRep_Look)
	bool bEyeBlind = false;
	UPROPERTY(ReplicatedUsing = OnRep_Strikes)
	uint8 Strikes = 0;
	UPROPERTY(Replicated)
	TArray<FQRRemnantWork> Busy;
	UPROPERTY(Replicated)
	uint8 Words = 0;                         // fragments read here side by side
	UPROPERTY(Replicated)
	uint8 StudyWaits = 0;                    // game hours until a study gives something
	UPROPERTY(Replicated)
	uint8 SpeakWaits = 0;
	UPROPERTY(Replicated)
	bool bAsked = false;                     // people know the Interface Protocol
	// What people can read of its level once they know Site Analysis: one more
	// than the level, 0 while they do not.
	UPROPERTY(Replicated)
	uint8 Gauge = 0;
	UPROPERTY(Replicated)
	FString HolderName;
	UPROPERTY(Replicated)
	uint8 GuardsUp = 0;                      // of a garrison or a party, close to it
	UPROPERTY(Replicated)
	uint8 PartyIn = 0;                       // hours until a party is there that the relay hears; 0 = none
	UPROPERTY(Replicated)
	bool bPartyHere = false;
	UPROPERTY(ReplicatedUsing = OnRep_Look)
	uint8 Tray = 0;
	UPROPERTY(ReplicatedUsing = OnRep_Look)
	bool bPapers = false;                    // the garrison's chest, still full
	UPROPERTY(Replicated)
	bool bBurning = false;                   // its heart is cut: it blows when the overclock ends
	UPROPERTY(Replicated)
	uint8 Visited = 0;
	UPROPERTY(ReplicatedUsing = OnRep_Look)
	uint8 RootPart = 0;                      // QRRoot::EWay it is for
	UPROPERTY(Replicated)
	uint8 HeldFor = 0;                       // QRRoot::EWay while the story holds it
	UPROPERTY(Replicated)
	uint8 Grip = 0;                          // how firmly; 0 = it got away
	UPROPERTY(ReplicatedUsing = OnRep_Pushes)
	bool bPushes = false;                    // it pushes back and waits for an answer
	UPROPERTY(Replicated)
	uint8 Settled = 0;                       // QRRoot::EWay it was all done by

	// ── Server ──
	QRRemnant::FMachine Machine;
	QRRemnant::ECause LastCause = QRRemnant::ECause::Itself;
	uint8 FedBits = 0;
	double LastHours = -1.0;
	double SpokenHours = -1000.0;
	double EyeBlindUntil = 0.0;
	float EyeHealth = QRRemnant::EyeHealth;
	float EyeInto = 0.0f;
	bool bPowerNear = false;
	bool bGauged = false;
	int32 MeasuredTimes = 0;
	float Beat = 0.0f;
	double HurtAt = -100.0;
	TMap<TWeakObjectPtr<AQRCharacter>, double> InsideAt;
	TMap<TWeakObjectPtr<AQRCharacter>, double> HeatTold;

	// Who holds it. Server.
	FName HolderCamp;
	QRRemnant::FClock Clock;
	TArray<int32> Tally;   // by QRRemnant::ETally
	void Note(QRRemnant::ETally What);
	double HoldAt = -1.0;                    // game hours at the last look
	int32 GuardsLeft = 0, GuardsFull = 0;
	bool bBossGone = false;         // whoever commanded this garrison is dead or taken
	float Relief = 0.0f;
	int32 Party = 0;                         // of theirs, here for it; 0 = none
	float PartyFor = 0.0f;                   // hours they have been at it
	float Taking = 0.0f;                     // seconds nobody of ours stood by it
	float TrayInto = 0.0f;
	float PointsOwed = 0.0f;
	TArray<TWeakObjectPtr<AQRNPCActor>> Guards;
	int32 Kept = 0;                          // people of ours who are posted there
	float NoiseOwed = 0.0f;                  // heard while it is held (QRRemnant::KickNoise)

	// ── Looks ──
	FTimerHandle LookTimer;
	TSharedPtr<const QRRemnant::FPlan> Plan;
	bool bStanding = false;                  // up, or going up
	int32 Raised = 0;
	float LidUp[int32(QRRemnant::ESpot::Count)] = {};
	float Pulse = 0.0f;
	float Flash = 0.0f;
	int32 EyeSkin = INDEX_NONE;
	uint8 VentsOn = 0;
	EQRRemnantWakeState Shown = EQRRemnantWakeState::Dormant;

	// What rises when a spot opens, by spot; three of them are ever used.
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Lids;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> EyeBall;
	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> Core;   // body of a middle whose mesh has none

	// One for each stone of the plan, in its order.
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> Stones;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> Things;       // by spot
	UPROPERTY(Transient)
	TArray<TObjectPtr<UPointLightComponent>> SpotLights;   // by spot
	UPROPERTY(Transient)
	TArray<TObjectPtr<UParticleSystemComponent>> Mists;    // cell, pit
	UPROPERTY(Transient)
	TArray<TObjectPtr<UParticleSystemComponent>> VentJets;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> HoldParts;    // a relay, a flag, a chest
	UPROPERTY(Transient)
	TObjectPtr<UPointLightComponent> HoldLight;
	int32 HoldShown = -1;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInterface>> Stuff;          // by QRRemnant::EMatter
	UPROPERTY(Transient)
	TObjectPtr<UStaticMesh> Box;
};
