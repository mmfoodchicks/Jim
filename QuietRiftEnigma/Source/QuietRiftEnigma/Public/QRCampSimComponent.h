#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "QRTypes.h"
#include "QRCampSimComponent.generated.h"

class AQRFactionCamp;


/**
 * The persistent state of a single enemy AI camp. Grows over time;
 * sometimes raids the player. Master GDD §30: "Enemy factions operate
 * under the same pressures as the player colony — shortages, morale,
 * leadership, raids, flight, merging, collapse."
 *
 * Numbers are deliberately abstract — a camp doesn't simulate
 * individual NPCs, just aggregates. The actual raid party spawns
 * physical AQRNPCActor instances on launch.
 */
USTRUCT(BlueprintType)
struct QUIETRIFTENIGMA_API FQRCampState
{
	GENERATED_BODY()

	// Civilian + soldier headcount combined.
	UPROPERTY(BlueprintReadOnly) int32 Population = 5;

	// Subset of population trained for combat. Spent on raids.
	UPROPERTY(BlueprintReadOnly) int32 MilitaryStrength = 2;

	// Resource pool. Accumulates over time, spent on training new
	// military or growing population.
	UPROPERTY(BlueprintReadOnly) float Resources = 0.0f;

	// 0..1 hostility toward the player. 0 = neutral, 1 = open war.
	// Modified by player actions (faction-component diplomacy events).
	UPROPERTY(BlueprintReadOnly) float Hostility = 0.4f;

	// Game-hours since the camp's last successful raid launch.
	UPROPERTY(BlueprintReadOnly) float HoursSinceLastRaid = 0.0f;

	// Game-hours since the last failed raid (party wiped). Camps that
	// just lost their force back off.
	UPROPERTY(BlueprintReadOnly) float HoursSinceLastDefeat = 9999.0f;

	// Camps "learn" — raid count climbs the experience ladder.
	// Determined at launch time by DetermineRaidTier(); influences the
	// per-raider perception, march speed, retreat threshold, damage.
	UPROPERTY(BlueprintReadOnly) int32 SuccessfulRaids = 0;

	// Soldiers out on a raid right now. Not spare civilians (the old
	// Pop - Mil recruited them twice) and not garrison until they return.
	UPROPERTY(BlueprintReadOnly) int32 DeployedMilitary = 0;

	// Raid serials: each launch takes NextRaidSerial; a raid is credited
	// as a success once (LastCreditedSerial), not once per returner.
	UPROPERTY(BlueprintReadOnly) int32 NextRaidSerial = 1;
	UPROPERTY(BlueprintReadOnly) int32 LastCreditedSerial = 0;

	// Food, water and medicine put by, in person-days (QRCamp::Store,
	// QRCampRules.h): a person gets through one of each in a day.
	// Negative = this camp has not counted yet.
	UPROPERTY() float Stock[3] = { -1.0f, -1.0f, -1.0f };

	// How many hunger has driven out since a group of them last reached the
	// colony (UQRNeighbourDirector).
	UPROPERTY() int32 HungerLeft = 0;
};


/**
 * One launched raid party. The camp emits this when it decides to
 * attack; the spawner system reads it to materialize the NPCs.
 */
USTRUCT(BlueprintType)
struct QUIETRIFTENIGMA_API FQRRaidPlan
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly) FName SourceCampId;
	UPROPERTY(BlueprintReadOnly) FVector OriginLocation = FVector::ZeroVector;
	UPROPERTY(BlueprintReadOnly) FVector TargetLocation = FVector::ZeroVector;
	UPROPERTY(BlueprintReadOnly) int32 PartySize = 3;
	UPROPERTY(BlueprintReadOnly) float HostilityAtLaunch = 0.5f;

	// Launch id, carried by every raider of this party (S4-P2).
	UPROPERTY(BlueprintReadOnly) int32 RaidSerial = 0;

	// Per DT_RaidExperienceTiers (Inexperienced / Competent / Veteran /
	// Fanatic). UQRRaidPartyAI applies tier-specific perception, march
	// speed, retreat behavior, and damage on attach. Derived in
	// UQRCampSimComponent::DetermineRaidTier from camp size, successful
	// raid count, and a fanatic-faction tag.
	UPROPERTY(BlueprintReadOnly) EQRRaidExperienceTier Experience = EQRRaidExperienceTier::Competent;

	// Game hours of abstracted march left before the party reaches its
	// staging point near the target (S4-P4). Set at launch; counts down in
	// the sim; OnRaidArrived fires at zero.
	UPROPERTY(BlueprintReadOnly) float TravelHours = 0.0f;
};


DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnRaidLaunched, FQRRaidPlan, Plan);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnRaidArrived, FQRRaidPlan, Plan);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FOnRaidEnded, int32, RaidSerial, bool, bDefeated, int32, Survivors);


/**
 * Per-camp autonomous simulation. Ticks game-hours, grows population,
 * trains military, accumulates resources, eventually rolls a raid
 * decision. Lives on AQRFactionCamp as a default subobject.
 *
 * Grand-strategy style — each camp ticks independently. Multiple
 * camps can raid concurrently. Player can't predict the wave from
 * a centralized scheduler.
 *
 * AQRGameMode drives the sim by calling AdvanceGameHours on each
 * camp's component every world-tick (camps find themselves in the
 * world via TActorIterator and the game mode walks them all).
 */
UCLASS(ClassGroup=(QuietRift), meta=(BlueprintSpawnableComponent))
class QUIETRIFTENIGMA_API UQRCampSimComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UQRCampSimComponent();

	// ── Config ────────────────────────────────────────────────────

	// Camp identity tag.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Camp")
	FName CampId;

	// Population growth rate per game-day. Modified by hostility +
	// resources (resource-starved camps don't grow).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Camp",
		meta = (ClampMin = "0", ClampMax = "10"))
	float BasePopGrowthPerDay = 0.5f;

	// Hostility gained per game-day of simmering. This is what lets a
	// camp reach the raid gate at all — defeats and leader deaths cool
	// it back down. 0.05/day ≈ first raid after ~3 game-days from the
	// 0.4 default vs the 0.55 gate.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Camp",
		meta = (ClampMin = "0", ClampMax = "1"))
	float HostilityGrowthPerDay = 0.05f;

	// Resources gained per game-day from territory + foraging.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Camp",
		meta = (ClampMin = "0", ClampMax = "50"))
	float ResourceIncomePerDay = 4.0f;

	// Resources spent to train one new military unit.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Camp",
		meta = (ClampMin = "1", ClampMax = "100"))
	float ResourcesPerSoldier = 8.0f;

	// Population cap for this camp. Beyond this, growth stalls and the
	// camp may "split" into a new camp (future feature).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Camp",
		meta = (ClampMin = "5", ClampMax = "200"))
	int32 PopulationCap = 30;

	// Minimum military strength required before the camp will consider
	// launching a raid.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Camp|Raid",
		meta = (ClampMin = "1", ClampMax = "50"))
	int32 RaidMilitaryThreshold = 6;

	// Hostility threshold below which the camp won't raid regardless
	// of strength. Keeps neutral camps from attacking even if they
	// have soldiers.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Camp|Raid",
		meta = (ClampMin = "0", ClampMax = "1"))
	float RaidHostilityThreshold = 0.55f;

	// Minimum game-hours between raid launches per camp.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Camp|Raid",
		meta = (ClampMin = "1", ClampMax = "240"))
	float RaidCooldownHours = 36.0f;

	// Defeat penalty (game-hours added back to cooldown after a wipe).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Camp|Raid",
		meta = (ClampMin = "0", ClampMax = "240"))
	float DefeatExtraCooldownHours = 48.0f;

	// Fraction of military to commit per raid. 0.6 = send 60% of
	// available soldiers, keep the rest at home.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Camp|Raid",
		meta = (ClampMin = "0.1", ClampMax = "1"))
	float MilitaryRaidCommitment = 0.6f;

	// Camp-vs-camp raids (S4-P4). Off: a raid on another camp has no
	// outcome yet (camps have no NPCs to fight, and the target sim is
	// never touched), so they only burned the party's march.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Camp|Raid")
	bool bAllowInterCampRaids = false;

	// Abstracted march (S4-P4): instead of walking kilometres in real
	// time (7-46 real minutes, by which time the target had moved), the
	// party travels off-map at this pace, then appears at a staging point
	// a few hundred metres from the colony. Clamped to Min/Max hours.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Camp|Raid",
		meta = (ClampMin = "0.5", ClampMax = "20"))
	float MarchKmPerGameHour = 2.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Camp|Raid",
		meta = (ClampMin = "0", ClampMax = "24"))
	float MinMarchHours = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Camp|Raid",
		meta = (ClampMin = "0", ClampMax = "48"))
	float MaxMarchHours = 4.0f;

	// ── Leadership influence ──────────────────────────────────────
	// The camp's effective leader skill drives raid quality:
	//   Low leadership  (< 3): camp launches early, ignores conditions,
	//                          under-prepared. Player gets hit by
	//                          poorly-staged raids in bad weather /
	//                          mid-day / outnumbered.
	//   High leadership (> 7): camp waits for the right moment —
	//                          full military strength, nighttime,
	//                          active weather event, player far from
	//                          base. Hits hard when it hits.
	//
	// Read at decision time from the owning actor's
	// UQRLeaderComponent::LeadershipAptitude (0..10). Falls back to
	// FallbackLeadership if no leader component is found.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Camp|Leadership",
		meta = (ClampMin = "0", ClampMax = "10"))
	float FallbackLeadership = 5.0f;

	// High-skill leaders raise the bar — effective MilitaryThreshold
	// = base × (0.5 + 0.1 × Leadership). At L=0 → 0.5×, L=5 → 1.0×,
	// L=10 → 1.5×.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Camp|Leadership",
		meta = (ClampMin = "0", ClampMax = "1"))
	float LeadershipThresholdInfluence = 1.0f;

	// Leaders above this skill prefer night raids and active weather.
	// They'll hold a raid even when ready in plain daylight.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Camp|Leadership",
		meta = (ClampMin = "0", ClampMax = "10"))
	float ConditionGatedSkillFloor = 6.5f;

	// The wait between raids times Gap, the party times Size: what the
	// capital's lost posts cost it, and a beacon that calls everybody
	// (AQRFactionCamp::PassHours sets both).
	float RaidGapScale  = 1.0f;
	float RaidSizeScale = 1.0f;

	// ── State ─────────────────────────────────────────────────────

	UPROPERTY(BlueprintReadOnly, Category = "QR|Camp|State")
	FQRCampState State;

	// Fires at launch: an early warning (HUD message). Nobody spawns yet.
	UPROPERTY(BlueprintAssignable, Category = "QR|Camp|Events")
	FOnRaidLaunched OnRaidLaunched;

	// Fires when the march ends: the owner spawns the party at a staging
	// point near Plan.TargetLocation (re-resolved at arrival).
	UPROPERTY(BlueprintAssignable, Category = "QR|Camp|Events")
	FOnRaidArrived OnRaidArrived;

	// Fires once per fielded party when its last raider is accounted for:
	// wiped out (no survivors) or withdrawn (Survivors got home).
	UPROPERTY(BlueprintAssignable, Category = "QR|Camp|Events")
	FOnRaidEnded OnRaidEnded;

	// ── API ───────────────────────────────────────────────────────

	// Advance the sim by N game-hours. Called by AQRGameMode each
	// world tick (DeltaGameHours = real-DeltaTime × 24 / DayLengthRealSeconds).
	UFUNCTION(BlueprintCallable, Category = "QR|Camp")
	void AdvanceGameHours(float DeltaGameHours);

	// Apply hostility delta from player actions (treaty broken, NPC
	// killed, faction quest accepted, etc.). Clamped [0, 1].
	UFUNCTION(BlueprintCallable, Category = "QR|Camp")
	void ModifyHostility(float Delta);

	// One raider of raid RaidSerial died: it leaves the camp for good
	// (Deployed and Population both drop), the camp backs off (defeat
	// cooldown) and cools a little.
	UFUNCTION(BlueprintCallable, Category = "QR|Camp")
	void ReportRaiderLost(int32 RaidSerial);

	// One raider of raid RaidSerial got home: back into the garrison. The
	// raid counts as a success (tier ladder, hostility) only once per
	// serial, and only if a raider hurt someone or brought something home.
	UFUNCTION(BlueprintCallable, Category = "QR|Camp")
	void ReportRaiderReturned(int32 RaidSerial, bool bDealtDamage);

	// A raider removed without a report (load wipe): its soldier returns
	// to the garrison, uncredited. No-op when nothing is deployed (a
	// freshly restored camp already folded its raiders back).
	void ReturnUnreportedRaider(int32 RaidSerial = 0);

	// The owner spawned Spawned raiders for raid RaidSerial. Opens the
	// party's tally so its end can be told from its last raider's report.
	void NoteRaidFielded(int32 RaidSerial, int32 Spawned);

	// The end of one fielded party, called once by the tally when its last
	// raider is accounted for. The soldiers themselves were already settled
	// one by one (ReportRaiderLost / ReportRaiderReturned): these close the
	// raid as a whole and must never repeat that bookkeeping.
	// Defeated = nobody came home. Successful = some did; whatever they
	// carried back joins the camp's Resources.
	UFUNCTION(BlueprintCallable, Category = "QR|Camp")
	void ReportRaidDefeated(int32 RaidSerial, int32 PartySize);

	UFUNCTION(BlueprintCallable, Category = "QR|Camp")
	void ReportRaidSuccessful(int32 RaidSerial, int32 SurvivingMilitary, float LootedResources);

	// Save support (S4-G6). Capture folds deployed raiders back into the
	// garrison (raiders aren't saved); Restore takes that state as-is.
	FQRCampState CaptureStateForSave(float& OutPopulationFraction) const;
	void RestoreSavedState(const FQRCampState& Saved, float SavedPopulationFraction);

	// Cheat / debug: launch a raid now, ignoring cooldown, thresholds and
	// conditions (one soldier is conscripted if the garrison is empty).
	// bSkipMarch = arrive on the next sim step. False when no target.
	bool ForceLaunchRaid(bool bSkipMarch);

	// Imrie's own people (QRImrieRules.h): so many of the soldiers here, all of
	// them fanatics, on a march of Share of the usual one. False = no target.
	bool LaunchGuard(int32 Many, float Share);

	// Somebody died at home (UQRCampPeople): gone from the camp, a soldier
	// from the garrison too, and nobody new is trained for a day.
	void LoseAtHome(bool bSoldier);
	float TrainPauseHours = 0.0f;
	// How good those at home are: as good as the next raid would be.
	EQRRaidExperienceTier HomeTier() const { return DetermineRaidTier(); }

	// Raids still on the march (not saved: capture folds Deployed back
	// into the garrison, which is where these soldiers return on load).
	int32 GetMarchingRaidCount() const { return MarchingRaids.Num(); }

	// The stores (QRCamp::Store). Everything traded or given goes through here.
	float StoredDays(int32 What) const;               // days left for everybody
	void  AddToStore(int32 What, float PersonDays);   // negative takes out
	// The same number on every load: dice for the stores and the shelf.
	uint32 CampSeed() const;

	// Designer hook -- Remnant/cult camps spawn as Fanatic regardless of
	// their kill count. Set true on the BP class for that faction.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Camp|Raid")
	bool bForceFanaticTier = false;
	// Counts the stores if nobody has yet.
	void EnsureStores();

private:
	void AdvanceStores(float Days);
	float HungerDays = 0.0f;   // since the last one left with nothing to eat

	void TryDecideRaid();
	// Commit a party and start its march (shared by TryDecideRaid and
	// ForceLaunchRaid).
	void LaunchRaid(const FVector& Target, float TravelHours);
	void AdvanceMarches(float DeltaGameHours);
	float ComputeMarchHours(const FVector& Target) const;

	TArray<FQRRaidPlan> MarchingRaids;

	// Parties in the field, by raid serial. Not saved: a load pulls every
	// raider home (ReturnUnreportedRaider) and RestoreSavedState clears it.
	struct FFieldTally { int32 Fielded = 0; int32 Lost = 0; int32 Home = 0; int32 Pulled = 0; };
	TMap<int32, FFieldTally> FieldRaids;
	// bAnnounce false = closed by a pull (load, level change): no outcome.
	void CloseRaidIfDone(int32 RaidSerial, bool bAnnounce);

	// False = no valid target: don't launch (M5).
	bool FindRaidTargetLocation(FVector& OutTarget) const;
	float   GetEffectiveLeadership() const;
	bool    AreConditionsFavorable() const;

	// Fractional population accumulator (replaces the leaky function-
	// static map keyed by raw `this`).
	float PopulationFraction = 0.0f;

	// Pick a tier per the Raid_Experience_Tiers design ladder:
	//   Inexperienced  : <2 successful raids (still learning)
	//   Competent      : 2-5
	//   Veteran        : >=6 OR leadership >= 8 + favorable conditions
	//   Fanatic        : bForceFanaticTier set on the BP class
	EQRRaidExperienceTier DetermineRaidTier() const;
};
