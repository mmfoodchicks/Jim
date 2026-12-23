#pragma once

#include "CoreMinimal.h"
#include "QRNPCActor.h"
#include "QRTypes.h"
#include "QRSaveTypes.h"
#include "QRNPCColonist.generated.h"

class AQRCharacter;
class UQRItemInstance;

// What an unrecruited survivor is short of. Meeting it is the big step
// toward them trusting the player (GDD MQ_002 "Voices in the Debris":
// survivors are recovered and brought to camp, never bought).
UENUM(BlueprintType)
enum class EQRSurvivorNeed : uint8
{
	Unset     UMETA(DisplayName = "Unset"),
	Food      UMETA(DisplayName = "Food"),
	Water     UMETA(DisplayName = "Clean water"),
	Medicine  UMETA(DisplayName = "Medicine"),
	Tool      UMETA(DisplayName = "A tool"),
	Weapon    UMETA(DisplayName = "A weapon"),
};

// One line of the colonist talk menu (UQRColonistTalkWidget).
UENUM(BlueprintType)
enum class EQRColonistTalkCmd : uint8
{
	Chat,        // "Who are you?" -- a little trust, once a day
	GiveFood,    // hand over one food item
	GiveNeed,    // hand over the thing they need
	Join,        // invite them to the camp
	Follow,      // follow me
	Wait,        // wait here
	Resume,      // back to your routine
	Stay,        // they gave notice: ask them not to go
	KeepJob,     // recruited only: this job for good, or as the heads need them
	NextRole,    // recruited only: cycle their job. Last: AQRCharacter checks against it
};

/**
 * Subclass of AQRNPCActor that knows its role. Designer drops a
 * Farmer / Engineer / Hunter / Cook / Medic / Guard variant in the
 * level (or qr_spawn_starter_village creates a mix), and the brain's
 * AssignedWorkPost auto-snaps to the nearest matching station:
 *
 *   Farmer   → nearest AQRFarmPlotActor
 *   Engineer → nearest workbench AQRStationBase
 *   Hunter   → the depot with the weapons; from there after the game
 *   Cook     → nearest cooking station
 *   Medic    → nearest infirmary tag
 *   Guard    → nearest fortification piece (build tag)
 *
 * Resolution runs on BeginPlay so dropping one anywhere in the level
 * sends the colonist to the right job without per-NPC wiring. The
 * lookup falls back to spawn location, which keeps the brain busy
 * wandering even when no matching station exists.
 */
UCLASS(BlueprintType, Blueprintable)
class QUIETRIFTENIGMA_API AQRNPCColonist : public AQRNPCActor
{
	GENERATED_BODY()

public:
	AQRNPCColonist();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "QR|Colonist")
	EQRNPCRole ColonistRole = EQRNPCRole::Unassigned;

	// Max distance (cm) the colonist will walk to claim a work post.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Colonist",
		meta = (ClampMin = "1000", ClampMax = "30000"))
	float MaxClaimRangeCm = 8000.0f;

	// ── Job execution (5s cadence via actor TickInterval) ─────────
	// How close (cm) to AssignedWorkPost the colonist must stand before
	// the stationary jobs (farm / guard-advance) fire.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Colonist|Job",
		meta = (ClampMin = "100", ClampMax = "5000"))
	float JobReachCm = 700.0f;

	// Seed a farmer replants into a fallow plot whose DefaultYieldItemId
	// is unset. Lattice tubers are the colony staple crop.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Colonist|Job")
	FName FallbackSeedId = FName(TEXT("FOD_LATTICE_TUBER"));

	// Health restored per job tick by a medic treating a patient.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Colonist|Job",
		meta = (ClampMin = "1", ClampMax = "100"))
	float MedicHealPerTick = 8.0f;

	// Food units a farmer deposits per harvested plot. With the colony's
	// 0.5-a-day ration, six plots on a 72 h cycle feed about twelve.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Colonist|Job",
		meta = (ClampMin = "1", ClampMax = "50"))
	int32 HarvestYieldPerPlot = 4;

	virtual void Tick(float DeltaTime) override;

	// Re-snap AssignedWorkPost to the nearest station for the role (the
	// GameMode calls this after giving an older save its farm plots).
	void RefreshWorkPost();

	UPROPERTY(Replicated) FQRColonistCareer Career;
	UPROPERTY(Replicated) float WorkRate=1.f;
	UPROPERTY(Replicated) float TravelRate=1.f;
	UPROPERTY(Replicated) float SkillRate=1.f;
	bool Leads() const { return Career.Office.IsValid(); }
	bool IsTraining() const { return Career.Duty==EQRLeaderDuty::Training; }
	bool AtDesk() const { return Leads() && Career.Duty==EQRLeaderDuty::Office; }
	bool CanWorkJob() const;
	bool Matches() const { return Career.Specialty==ColonistRole; }
	bool FitsDepartment() const;
	float Aptitude() const;
	int32 LeaderLevel() const;
	float CommandRate() const;
	FString Profile() const;
	static FString RoleName(EQRNPCRole CraftRole);
	static EQRNPCRole Department(EQRNPCRole CraftRole);
	void StartCareer();
	void RollAura(int32 Slot, bool bTier);
	void SetDuty(EQRLeaderDuty Duty, AQRCharacter* Player=nullptr);
	// Server: another job, with the kit, the post and the clothes for it.
	void SetJob(EQRNPCRole Job);
	// Heads at their desks give idle hands work that is short (QRHeads.cpp,
	// numbers in QRHeadRules.h), never to somebody whose job a player chose
	// (Career.bJobFixed). Server, from AdvanceTeams.
	static void PlaceIdleHands(UWorld* World,const TArray<AQRNPCColonist*>& Crew,
		const TMap<EQRNPCRole,AQRNPCColonist*>& Heads,const TArray<AQRNPCColonist*>& AtDesks,float Hours);
	// A head's own: since they last went through what could be asked for.
	float DeskHours = -1.f;
	float IdleHours=0.f;         // working hours stood idle, server
	void UpdateRegistry();
	static void AdvanceTeams(UWorld* World,float Hours,float Seconds);
	float CropFraction=0.f;
	// How dirty these hands are for an Earth crop (0..3). Raised by lifting
	// native crops and tainted rows, halves each game day, saved (v16).
	// Replicated: a guest's settlement panel names the dirty hands.
	UPROPERTY(Replicated) float CropContam=0.f;
	// Game hours a lye scrub still keeps them clean.
	UPROPERTY(Replicated) float WashHoursLeft=0.f;
	UPROPERTY(Replicated) FString WorkReport;
	// What a guest needs to read a villager: the name (DisplayName itself
	// is saved, not replicated) and the standing order, 1 follow, 2 hold.
	UPROPERTY(ReplicatedUsing=OnRep_NetName) FString NetName;
	UPROPERTY(Replicated) uint8 OrderNote=0;
	UFUNCTION() void OnRep_NetName();
	void PublishState();
	UPROPERTY(ReplicatedUsing=RefreshCargo) uint8 CargoStyle=0;
	UPROPERTY(Transient) TObjectPtr<class UStaticMeshComponent> CargoMesh;
	UFUNCTION() void InspectPack();
	UFUNCTION() void RefreshCargo();
	FName WorkBlocker;
	uint8 TeamFocus=0;
	int32 TradeXP() const;
	void CreditTask(EQRNPCRole Job,FName Evidence);
	static void ReportService(UWorld* World,EQRNPCRole Job,FName Evidence);
	static FString Guidance(FName Issue);

	// ── Scouting trips (UQRMapDirector sends them) ────────────────
	// A scout walks out of camp in plain sight. Past its edge they are
	// away: hidden, no collision, no brain, so no job, raid or medic finds
	// them. They took their meals along; the colony still counts them.
	UPROPERTY(ReplicatedUsing=OnRep_Away, BlueprintReadOnly, Category="QR|Colonist") bool bAway=false;
	UFUNCTION() void OnRep_Away();
	bool IsOnTrip() const { return bAway || SetOutAt>0. || RoutePace>0.f; }
	// Host: on a round between two depots, times the usual walk (UQRRouteDirector).
	float RoutePace=0.f;
	bool CanScout(double NowHour) const;
	void SetOut(const FVector& EdgeOfCamp,const FString& Report);
	bool HasLeftCamp() const;    // at the edge, or long enough on the way there
	void SetAway(bool bNow,const FString& Report=FString());
	double RestedAtHour=0.;      // game hours; no new trip before this
	double SetOutAt=0.;          // world seconds; 0 = not walking out
	// ── The working day (QRWorkShift.cpp, numbers in QRWorkdayRules.h) ──
	// Career.Tiredness runs from 0 (rested) to 100. At 90 they stop, go to
	// their bed and come back at 60. Career.LastMishap says what went wrong
	// last. Both are saved and reach guests with Career.
	bool IsSpent() const { return bRecruited && Career.bSpent; }
	// On a route, at a task or away: work that tires and can go wrong.
	bool IsBusy() const;
	// How much of their pace tiredness and the spot they stand on leave.
	float ShiftRate() const;
	// Time passes for this person: tiredness, sleep, healing, mishaps, a hunt
	// that is due back. Server, from AdvanceTeams, about once a second.
	void PassHours(float Hours,float Seconds,float Morale,float LeadPace);
	// "Tired    /    Strength 54%", plus the last mishap when there is one.
	FString ShiftLine() const;
	// Recruited people alive: the mouths a cook and a hunter reckon with.
	static int32 CampHeads(const UObject* WorldContext);
	// Writes a mishap into their report; bTellCamp also puts it on the HUD.
	void NoteMishap(const FString& What,bool bTellCamp);
	bool IsClearingUp() const { return ClearingUp; }
	// The bench they run now (AdvanceTeams), null for everybody else.
	TWeakObjectPtr<class AQRCraftingBench> Station;
	bool bAtTask=false;          // at the post and really doing something
	// ── Hunting (QRWorkHunting.cpp, numbers in QRHuntRules.h) ──────
	bool IsHunting() const { return HuntStep!=0; }
	// The dressing scouts and hunters take along (QRWorkMedicine.cpp). UseDressing
	// takes it out of the pack; false = there is none.
	void PackDressing();
	bool HasDressing() const;
	bool UseDressing();
	// Drops the hunt. What is in the pack goes home with the next load.
	void EndHunt(const FString& Report);
	// Back in the camp at once, empty-handed. Call it before somebody leaves
	// the colony for good: only the crew's clock brings a hunter home.
	void CallHomeFromHunt();
	UFUNCTION(NetMulticast, Unreliable) void Multicast_HuntShot(bool bGun);

	// ── Losing heart (QRMorale.cpp, numbers in QRMoraleRules.h) ─────
	float CurrentMood() const;                     // 0..100 with what their head adds; server
	bool RefusesTrip() const;               // no scouting, hunting or walking out today
	bool RefusesRoughWork() const;          // stays near the stores today
	uint8 Grievances(float FoodDays) const; // QRMorale::Cause bits
	// They have said they will go. Known to guests through Career.
	bool GaveNotice() const { return Career.LeaveAtHour>0.; }
	bool IsLeaving() const { return Career.LeaveAtHour<0.; }
	FString LeaveReason() const;
	FString LeaveRemedy() const;      // what would keep them, as an order
	// "Tumelo wants to leave tonight", for the HUD; empty while nobody does. Server.
	static FString LeaverNotice(const UObject* WorldContext);
	// Warnings, changes of mind and the night itself. From AdvanceTeams.
	static void CheckLeavers(UWorld* World);
	FText AskToStay();
	void WalkAway();


	// ── Recruitment (talk menu) ───────────────────────────────────
	// False = a survivor who isn't part of the colony yet: no registry
	// record, no job, doesn't eat from the depots. A survival start
	// spawns the starter village this way; creative and editor-placed
	// colonists default to recruited.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Replicated, Category = "QR|Colonist|Recruit")
	bool bRecruited = true;

	// 0..100 trust in the player. Talking, food and meeting their need
	// raise it; Join works at RecruitRapportNeeded or above.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "QR|Colonist|Recruit",
		meta = (ClampMin = "0", ClampMax = "100"))
	float Rapport = 20.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Colonist|Recruit",
		meta = (ClampMin = "0", ClampMax = "100"))
	float RecruitRapportNeeded = 50.0f;

	// Left Unset, it's picked from the name on BeginPlay.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "QR|Colonist|Recruit")
	EQRSurvivorNeed Need = EQRSurvivorNeed::Unset;

	UPROPERTY(BlueprintReadOnly, Replicated, Category = "QR|Colonist|Recruit")
	bool bNeedMet = false;

	// Join / leave the colony: registry record, job and work post. Safe to
	// call either way at any time (a save restore sets it after spawn).
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "QR|Colonist|Recruit")
	void SetRecruited(bool bInRecruited);

	// Server: run one talk-menu line from Player; returns what the
	// colonist says back.
	FText HandleTalk(AQRCharacter* Player, EQRColonistTalkCmd Cmd);
	// HandleTalk's body; the wrapper publishes the new order to guests.
	FText TalkReply(AQRCharacter* Player, EQRColonistTalkCmd Cmd);

	// Client-safe readouts for the talk menu (replicated state only).
	FText GetNeedLabel() const;
	FText GetRoleLabel() const;
	bool  CanJoinNow() const { return !bRecruited && Rapport >= RecruitRapportNeeded; }
	bool  IsColonistDead() const;

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void OnNPCDied() override;

	// Look from the name: the same survivor always has the same body and
	// colours. Uniform: strangers wear their own clothes, members dress
	// for the job, department heads wear the veteran kit.
	virtual FQRNPCAppearance MakeDefaultAppearance() const override;
	virtual EQRNPCUniform ComputeUniform() const override;

private:
	// Chosen on the server before the first replication. DisplayName is
	// saved but isn't replicated, and the current job can change.
	UPROPERTY(Replicated)
	bool bUseGuardAppearance = false;

	void TryGuardAppearance();

	// Best-fit world point for Role. Returns the actor location when no
	// matching station exists, so the brain still has a real target.
	FVector ResolveWorkPostForRole() const;

	// Role duties, fired from Tick at the actor's TickInterval while the
	// brain is in Work state. Farmer/Guard require standing at the post;
	// Medic roams to patients so it skips the at-post gate.
	void TickFarmerJob();
	// QRWorkFarming.cpp. True while a job at the pens has them.
	bool TickAnimalChores();
	uint8 ChoreKind=0;                      // EQRPenChore
	TWeakObjectPtr<AActor> ChoreOn;         // the pen piece or the animal
	double ChoreSince=0.;                   // world seconds
	void TickGuardJob();
	// QRWorkMedicine.cpp
	void TickMedicJob();
	TWeakObjectPtr<AActor> CarePatient;
	FName CareDose;                         // fetched, and taken out of the store at the bedside
	float CareHours=0.f;                    // of care by hand for the wound in CareKind
	uint8 CareKind=0;                       // EQRInjuryType
	bool bCareDressed=false, bCareEased=false;
	// QRWorkJobs.cpp
	void TickCookJob();
	void TickResearcherJob();
	// QRWorkHunting.cpp
	void TickHunterJob();
	void TickHuntTrip(double NowHour);
	void TickLeaving();                     // QRMorale.cpp
	bool TakeHuntKit();
	void FindGame();
	void StalkGame();
	void DressGame();
	void ComeHomeFromHunt();
	uint8 HuntStep=0;                       // QRHuntWork::EStep
	TWeakObjectPtr<AActor> HuntSite;        // the depot, the animal or its body
	int32 HuntShots=0;                      // rounds loosed on this hunt
	FName HuntWeapon;
	double HuntSince=0., NextShotAt=0.;     // world seconds
	// QRWorkShift.cpp
	void SurveySpot();
	void HaveMishap(uint8 Kind,float Roll);
	uint8 WorkSpot=1;                       // QRWorkday::Place
	uint8 RestSpot=0;                       // QRWorkday::Rest
	double NextSurvey=0.;                   // world seconds
	double ClearUpUntil=0.;                 // game hours
	bool ClearingUp=false;
	float LabDone=0.f;                      // points since the last trade credit

	// Guard patrol waypoint cursor into the name-sorted build-piece list.
	int32 PatrolCursor = 0;

	// Brain blocked-leg counter last seen by the guard patrol.
	int32 LastSeenBlockedLegs = 0;

	// Route state and physical pack shared by all recruited roles.
	void EnsureHaulerKit();

	// Colony registry (S4-G3): one FQRSurvivorRecord per living colonist,
	// keyed by actor name. Dead -> MarkSurvivorDead; despawned alive (a
	// load wiping the village) -> UnregisterSurvivor.
	bool bInColonyRegistry = false;

public:
	// Morale to join the registry with (a loaded save). Negative = the
	// colony average. Set before BeginPlay; not replicated.
	float SavedMorale = -1.0f;

	// This person's own registry morale for the save; negative when they
	// have no record (strangers, the dead).
	float GetRegistryMorale() const;

private:
	class UQRColonyStateComponent* FindColonyState() const;
	void RegisterInColony();

	// Talk-menu pacing: one trust bump from chatting and up to two food
	// gifts per in-game day.
	int32 LastChatDay = -1;
	int32 GiftDay     = -1;
	int32 GiftsToday  = 0;
	int32 CurrentGameDay() const;

	// Server: take one item that satisfies Pred from the player's pack.
	// Returns its display name, or empty when there was none.
	FText TakeFromPlayer(AQRCharacter* Player, TFunctionRef<bool(const UQRItemInstance*)> Pred);
	// Server: pour ~250 mL of safe water from one of the player's
	// canteens. False when none holds that much safe water.
	bool TakeWaterFromPlayer(AQRCharacter* Player);

};
