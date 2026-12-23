#include "QRCampSimComponent.h"
#include "QRCampHomeRules.h"
#include "QRDefenceDirector.h"
#include "QRFactionCamp.h"
#include "QRRaidRules.h"
#include "QRResearchComponent.h"
#include "QRLeaderComponent.h"
#include "QRGameMode.h"
#include "QRWeatherComponent.h"
#include "GameFramework/Actor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"


UQRCampSimComponent::UQRCampSimComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}


void UQRCampSimComponent::AdvanceGameHours(float DeltaGameHours)
{
	if (DeltaGameHours <= 0.0f) return;

	const float DeltaDays = DeltaGameHours / 24.0f;
	AQRFactionCamp* Camp = Cast<AQRFactionCamp>(GetOwner());
	if (Camp) Camp->PassHours(DeltaGameHours);
	if (Camp && Camp->HasFallen()) return;   // nobody lives there any more

	// Resource income — scaled by current population (workers).
	const float PopFactor = FMath::Clamp(State.Population / 10.0f, 0.5f, 3.0f);
	State.Resources += ResourceIncomePerDay * DeltaDays * PopFactor;

	AdvanceStores(DeltaDays);

	// Population growth — scaled by resources available. Nobody joins a camp
	// that is short of food.
	const float StarvedScalar = (State.Resources > 0.0f && StoredDays(QRCamp::Food) >= QRCamp::ShortDays) ? 1.0f : 0.0f;
	const float PopDelta = BasePopGrowthPerDay * DeltaDays * StarvedScalar;
	if (State.Population < PopulationCap)
	{
		// Accumulate fractional pop until it ticks an integer up.
		// (Member accumulator — the old function-static map keyed by raw
		// `this` leaked entries and could collide across PIE worlds.)
		PopulationFraction += PopDelta;
		while (PopulationFraction >= 1.0f && State.Population < PopulationCap)
		{
			State.Population += 1;
			PopulationFraction -= 1.0f;
		}
	}

	// Hostility creep — camps heat up over time until something (a
	// defeat, leader death) cools them off. Without this nothing ever
	// RAISED hostility, so the 0.55 raid gate was unreachable from the
	// 0.4 starting value and no camp could ever launch its first raid.
	// A camp that would not raid the colony cools instead; a hungry one that
	// would heats up twice as fast.
	const float Heat = Camp && !Camp->MayRaidColony() ? -1.0f
		: StoredDays(QRCamp::Food) < QRCamp::ShortDays ? 2.0f : 1.0f;
	State.Hostility = FMath::Clamp(
		State.Hostility + Heat * HostilityGrowthPerDay * DeltaDays, 0.0f, 1.0f);

	// Military recruitment — convert resources into soldiers when we
	// have spare population to train.
	// Deployed raiders are neither spare nor garrison (S4-P3).
	const int32 SpareCivilians = State.Population - State.MilitaryStrength - State.DeployedMilitary;
	TrainPauseHours = FMath::Max(0.0f, TrainPauseHours - DeltaGameHours);
	if (State.Resources >= ResourcesPerSoldier && SpareCivilians > 0 && TrainPauseHours <= 0.0f)
	{
		const int32 NewSoldiers = FMath::Min(
			static_cast<int32>(State.Resources / ResourcesPerSoldier),
			SpareCivilians);
		State.MilitaryStrength += NewSoldiers;
		State.Resources        -= NewSoldiers * ResourcesPerSoldier;
	}

	State.HoursSinceLastRaid    += DeltaGameHours;
	State.HoursSinceLastDefeat  += DeltaGameHours;

	// The camp leader's clocks run on game hours now (S4-P12); the sim is
	// the camp's clock.
	if (AActor* Owner = GetOwner())
	{
		if (UQRLeaderComponent* L = Owner->FindComponentByClass<UQRLeaderComponent>())
		{
			L->AdvanceGameHours(DeltaGameHours);
		}
	}

	AdvanceMarches(DeltaGameHours);
	TryDecideRaid();
}


uint32 UQRCampSimComponent::CampSeed() const
{
	// From the text of the id: an FName hashes differently in every session.
	return GetTypeHash(CampId.ToString());
}


void UQRCampSimComponent::EnsureStores()
{
	for (int32 What = 0; What < QRCamp::Stores; ++What)
	{
		if (State.Stock[What] < 0.0f) State.Stock[What] = QRCamp::FirstDays(CampSeed(), What) * State.Population;
	}
}


float UQRCampSimComponent::StoredDays(int32 What) const
{
	if (What < 0 || What >= QRCamp::Stores) return 0.0f;
	return State.Stock[What] < 0.0f ? QRCamp::FirstDays(CampSeed(), What) : QRCamp::DaysLeft(State.Stock[What], State.Population);
}


void UQRCampSimComponent::AddToStore(int32 What, float PersonDays)
{
	if (What < 0 || What >= QRCamp::Stores) return;
	EnsureStores();
	State.Stock[What] = FMath::Clamp(State.Stock[What] + PersonDays, 0.0f,
		QRCamp::CapDays * static_cast<float>(FMath::Max(1, State.Population)));
}


void UQRCampSimComponent::AdvanceStores(float Days)
{
	EnsureStores();
	const AQRFactionCamp* Camp = Cast<AQRFactionCamp>(GetOwner());
	const UWorld* W = GetWorld();
	const AQRGameMode* GM = W ? W->GetAuthGameMode<AQRGameMode>() : nullptr;
	const int32 Day = GM ? GM->DayNumber : 1;
	const QRCamp::Kind Kind = Camp ? Camp->Kind() : QRCamp::Kind::Splinter;
	for (int32 What = 0; What < QRCamp::Stores; ++What)
	{
		const float PerHead = QRCamp::Found(Kind, What, CampSeed(), Day, State.Population,
			QRCamp::Short(State.Stock[What], State.Population));
		State.Stock[What] = QRCamp::Pass(State.Stock[What], PerHead, State.Population, Days);
	}

	// Nothing left to eat: one leaves each day, down to the few the land feeds.
	if (State.Stock[QRCamp::Food] > 0.0f || State.Population <= QRCamp::SmallCamp)
	{
		HungerDays = 0.0f;
		return;
	}
	HungerDays += Days;
	while (HungerDays >= 1.0f && State.Population > FMath::Max(QRCamp::SmallCamp, State.DeployedMilitary))
	{
		HungerDays -= 1.0f;
		State.Population -= 1;
		State.MilitaryStrength = FMath::Min(State.MilitaryStrength, State.Population - State.DeployedMilitary);
		++State.HungerLeft;
	}
}


float UQRCampSimComponent::ComputeMarchHours(const FVector& Target) const
{
	const FVector From = GetOwner() ? GetOwner()->GetActorLocation() : Target;
	const float Km = FVector::Dist2D(From, Target) / 100000.0f;
	const float Lo = FMath::Max(0.0f, MinMarchHours);
	// Raid Early Warning (colony study): the warning goes out at launch, so
	// a longer march is the lead time. Scouts spot the party sooner.
	return FMath::Clamp(Km / FMath::Max(MarchKmPerGameHour, 0.1f), Lo, FMath::Max(Lo, MaxMarchHours))
		* UQRResearchComponent::ColonyBonus(this, FName(TEXT("RaidDetectionLeadTime")));
}


void UQRCampSimComponent::LaunchRaid(const FVector& Target, float TravelHours)
{
	const int32 PartySize = FMath::Max(1,
		FMath::FloorToInt(State.MilitaryStrength * MilitaryRaidCommitment * RaidSizeScale));
	State.MilitaryStrength = FMath::Max(0, State.MilitaryStrength - PartySize);
	State.DeployedMilitary += PartySize;
	State.HoursSinceLastRaid = 0.0f;

	FQRRaidPlan Plan;
	Plan.SourceCampId      = CampId;
	Plan.RaidSerial        = State.NextRaidSerial++;
	Plan.OriginLocation    = GetOwner() ? GetOwner()->GetActorLocation() : FVector::ZeroVector;
	Plan.TargetLocation    = Target;
	Plan.PartySize         = PartySize;
	Plan.HostilityAtLaunch = State.Hostility;
	Plan.Experience        = DetermineRaidTier();
	Plan.TravelHours       = FMath::Max(0.0f, TravelHours);
	MarchingRaids.Add(Plan);
	OnRaidLaunched.Broadcast(Plan);

	UE_LOG(LogTemp, Log,
		TEXT("[QRCamp %s] launching raid #%d — party=%d hostility=%.2f march=%.1fh"),
		*CampId.ToString(), Plan.RaidSerial, PartySize, State.Hostility, Plan.TravelHours);
}


void UQRCampSimComponent::AdvanceMarches(float DeltaGameHours)
{
	if (MarchingRaids.Num() == 0) return;

	TArray<FQRRaidPlan> Arrived;
	for (int32 i = MarchingRaids.Num() - 1; i >= 0; --i)
	{
		MarchingRaids[i].TravelHours -= DeltaGameHours;
		if (MarchingRaids[i].TravelHours <= 0.0f)
		{
			Arrived.Add(MarchingRaids[i]);
			MarchingRaids.RemoveAt(i);
		}
	}
	// Broadcast after the array is settled (a handler may launch again).
	for (int32 i = Arrived.Num() - 1; i >= 0; --i)
	{
		FQRRaidPlan& Plan = Arrived[i];
		Plan.TravelHours = 0.0f;
		// The colony may have moved during the march: aim at where it is now.
		FVector Now;
		if (FindRaidTargetLocation(Now)) Plan.TargetLocation = Now;
		OnRaidArrived.Broadcast(Plan);
	}
}


bool UQRCampSimComponent::ForceLaunchRaid(bool bSkipMarch)
{
	FVector Target;
	if (!FindRaidTargetLocation(Target)) return false;
	if (State.MilitaryStrength <= 0)
	{
		// Debug path: conscript one so the cheat always shows a raid.
		State.MilitaryStrength = 1;
		State.Population = FMath::Max(State.Population,
			State.MilitaryStrength + State.DeployedMilitary);
	}
	LaunchRaid(Target, bSkipMarch ? 0.0f : ComputeMarchHours(Target));
	return true;
}


bool UQRCampSimComponent::LaunchGuard(int32 Many, float Share)
{
	FVector Target;
	if (Many <= 0 || State.MilitaryStrength < Many || !FindRaidTargetLocation(Target)) return false;
	// Borrow the ordinary launch: only its size and its nerve differ.
	const float Size = RaidSizeScale;
	const bool bWere = bForceFanaticTier;
	RaidSizeScale     = (Many + 0.5f) / FMath::Max(KINDA_SMALL_NUMBER, State.MilitaryStrength * MilitaryRaidCommitment);
	bForceFanaticTier = true;
	LaunchRaid(Target, ComputeMarchHours(Target) * FMath::Clamp(Share, 0.1f, 1.0f));
	RaidSizeScale     = Size;
	bForceFanaticTier = bWere;
	return true;
}


void UQRCampSimComponent::ModifyHostility(float Delta)
{
	State.Hostility = FMath::Clamp(State.Hostility + Delta, 0.0f, 1.0f);
}


void UQRCampSimComponent::LoseAtHome(bool bSoldier)
{
	if (bSoldier) State.MilitaryStrength = FMath::Max(0, State.MilitaryStrength - 1);
	State.Population = FMath::Max(State.MilitaryStrength + State.DeployedMilitary, State.Population - 1);
	TrainPauseHours  = QRCampHome::TrainPauseHours;
	// They have other things to do than to raid now.
	State.HoursSinceLastRaid   = FMath::Min(State.HoursSinceLastRaid, 0.0f);
	State.HoursSinceLastDefeat = 0.0f;
}


void UQRCampSimComponent::ReportRaiderLost(int32 RaidSerial)
{
	// The whole party left MilitaryStrength at launch; a dead raider now
	// leaves the camp for good -- killing raiders used to never shrink a
	// camp, it just refilled (S4-P3).
	State.DeployedMilitary = FMath::Max(0, State.DeployedMilitary - 1);
	State.Population       = FMath::Max(State.MilitaryStrength + State.DeployedMilitary,
		State.Population - 1);
	// Defeat cooldown: push the next raid out (never pulled back in by a
	// later returner -- ReportRaiderReturned leaves the clock alone).
	State.HoursSinceLastRaid   = FMath::Min(State.HoursSinceLastRaid, -DefeatExtraCooldownHours);
	State.HoursSinceLastDefeat = 0.0f;
	// Losses discourage further hostility, scaled per raider.
	State.Hostility = FMath::Max(0.0f, State.Hostility - 0.02f);

	if (FFieldTally* Tally = FieldRaids.Find(RaidSerial))
	{
		++Tally->Lost;
		CloseRaidIfDone(RaidSerial, /*bAnnounce*/ true);
	}
}


void UQRCampSimComponent::ReportRaiderReturned(int32 RaidSerial, bool bDealtDamage)
{
	// Only a soldier that is actually out can come home (the legacy
	// ReportRaidSuccessful wrapper, or a return landing after a restore,
	// used to mint military from nothing).
	if (State.DeployedMilitary > 0)
	{
		State.DeployedMilitary -= 1;
		State.MilitaryStrength += 1;
	}

	// One success per raid, not per returner: a party of 3 that walked to
	// an empty spot and back used to add 3 "successful raids" (Veteran
	// after two raids) and +0.15 hostility (S4-P2).
	if (bDealtDamage && RaidSerial > State.LastCreditedSerial)
	{
		State.LastCreditedSerial = RaidSerial;
		State.SuccessfulRaids++;
		State.Hostility = FMath::Min(1.0f, State.Hostility + 0.05f);
	}

	if (FFieldTally* Tally = FieldRaids.Find(RaidSerial))
	{
		++Tally->Home;
		CloseRaidIfDone(RaidSerial, /*bAnnounce*/ true);
	}
}


void UQRCampSimComponent::ReturnUnreportedRaider(int32 RaidSerial)
{
	if (FFieldTally* Tally = FieldRaids.Find(RaidSerial))
	{
		++Tally->Pulled;
		CloseRaidIfDone(RaidSerial, /*bAnnounce*/ false);
	}
	if (State.DeployedMilitary <= 0) return;
	State.DeployedMilitary -= 1;
	State.MilitaryStrength += 1;
}


void UQRCampSimComponent::NoteRaidFielded(int32 RaidSerial, int32 Spawned)
{
	if (Spawned <= 0) return;
	FieldRaids.FindOrAdd(RaidSerial).Fielded += Spawned;
}


void UQRCampSimComponent::CloseRaidIfDone(int32 RaidSerial, bool bAnnounce)
{
	const FFieldTally* Tally = FieldRaids.Find(RaidSerial);
	if (!Tally || !QRRaidRules::Accounted(Tally->Fielded, Tally->Lost, Tally->Home, Tally->Pulled)) return;
	const FFieldTally Done = *Tally;
	// Remove first: the reports below broadcast, and a listener must not
	// find this party still open.
	FieldRaids.Remove(RaidSerial);
	if (!bAnnounce) return;
	switch (QRRaidRules::Close(Done.Fielded, Done.Lost, Done.Home, Done.Pulled))
	{
	case QRRaidRules::Outcome::Defeated: ReportRaidDefeated(RaidSerial, Done.Lost); break;
	// What they carried off went into the camp's stores as each of them came
	// home (AQRFactionCamp::TakeIn), so there is no lump sum to add here.
	case QRRaidRules::Outcome::Withdrew: ReportRaidSuccessful(RaidSerial, Done.Home, 0.0f); break;
	default: break;
	}
}


void UQRCampSimComponent::ReportRaidDefeated(int32 RaidSerial, int32 PartySize)
{
	// Each death already cost the camp a soldier, a head of population,
	// some hostility and the defeat cooldown (ReportRaiderLost). The wipe
	// itself only has to be told.
	UE_LOG(LogTemp, Log, TEXT("[QRCampSim %s] raid %d wiped out (%d lost)"),
		*CampId.ToString(), RaidSerial, PartySize);
	OnRaidEnded.Broadcast(RaidSerial, /*bDefeated*/ true, 0);
}


void UQRCampSimComponent::ReportRaidSuccessful(int32 RaidSerial, int32 SurvivingMilitary, float LootedResources)
{
	// The survivors are already back in the garrison and the raid already
	// credited once (ReportRaiderReturned). Only the haul is new.
	State.Resources += FMath::Max(0.0f, LootedResources);
	UE_LOG(LogTemp, Log, TEXT("[QRCampSim %s] raid %d withdrew (%d home, loot %.1f)"),
		*CampId.ToString(), RaidSerial, SurvivingMilitary, LootedResources);
	OnRaidEnded.Broadcast(RaidSerial, /*bDefeated*/ false, FMath::Max(0, SurvivingMilitary));
}


FQRCampState UQRCampSimComponent::CaptureStateForSave(float& OutPopulationFraction) const
{
	FQRCampState Out = State;
	// Raiders in the field aren't saved -- they come home on load.
	Out.MilitaryStrength += Out.DeployedMilitary;
	Out.DeployedMilitary  = 0;
	// A raid still marching is cancelled by the load, so don't make the
	// camp pay the cooldown it started at launch: it may raid again.
	if (MarchingRaids.Num() > 0)
	{
		Out.HoursSinceLastRaid = FMath::Max(Out.HoursSinceLastRaid, RaidCooldownHours);
	}
	OutPopulationFraction = PopulationFraction;
	return Out;
}


void UQRCampSimComponent::RestoreSavedState(const FQRCampState& Saved, float SavedPopulationFraction)
{
	State = Saved;
	State.DeployedMilitary = 0;
	State.NextRaidSerial   = FMath::Max(State.NextRaidSerial, State.LastCreditedSerial + 1);
	PopulationFraction     = FMath::Clamp(SavedPopulationFraction, 0.0f, 0.999f);
	// Marches aren't saved (their soldiers were folded back into
	// MilitaryStrength at capture). A mid-session load must not let a
	// pre-load march arrive with soldiers the restored state never sent.
	MarchingRaids.Reset();
	FieldRaids.Reset();
}


EQRRaidExperienceTier UQRCampSimComponent::DetermineRaidTier() const
{
	if (bForceFanaticTier) return EQRRaidExperienceTier::Fanatic;

	// Veteran teams come either from sustained success OR from a
	// well-led camp that's currently picking its moment (high
	// leadership + favorable conditions = veteran cadre even on the
	// first raid).
	const float Leadership = GetEffectiveLeadership();
	if (State.SuccessfulRaids >= 6) return EQRRaidExperienceTier::Veteran;
	if (Leadership >= 8.0f && AreConditionsFavorable())
	{
		return EQRRaidExperienceTier::Veteran;
	}
	if (State.SuccessfulRaids >= 2) return EQRRaidExperienceTier::Competent;
	return EQRRaidExperienceTier::Inexperienced;
}


// ─── Raid decision ──────────────────────────────────────────────────

void UQRCampSimComponent::TryDecideRaid()
{
	// Friends don't raid, and some kinds only raid an enemy (QRCampRules.h).
	const AQRFactionCamp* Camp = Cast<AQRFactionCamp>(GetOwner());
	if (Camp && !Camp->MayRaidColony()) return;

	// Cooldown — never launches inside a cooldown window. What their lookouts
	// see of the colony makes it shorter or longer: full stores, open doors, a
	// dark night and few guards invite, lamps and guards put them off.
	const float Gap = RaidCooldownHours * RaidGapScale;
	if (State.HoursSinceLastRaid < Gap / QRDefence::MostTempting) return;
	const UQRDefenceDirector* Defence = UQRDefenceDirector::Get(this);
	const float Tempted = Camp && Defence ? Defence->Temptation(DetermineRaidTier()) : 1.0f;
	if (State.HoursSinceLastRaid < Gap / Tempted) return;

	const float Leadership = GetEffectiveLeadership();

	// Leadership modifies thresholds. High-skill leaders prepare more
	// thoroughly; low-skill rush an under-staffed force.
	const float Scalar = FMath::Lerp(
		1.0f - 0.5f * LeadershipThresholdInfluence,   // L=0 → 0.5×
		1.0f + 0.5f * LeadershipThresholdInfluence,   // L=10 → 1.5×
		Leadership / 10.0f);

	const int32 EffectiveMilThreshold      = FMath::CeilToInt(RaidMilitaryThreshold * Scalar);
	const float EffectiveHostilityThreshold = RaidHostilityThreshold * Scalar;

	if (State.MilitaryStrength < EffectiveMilThreshold) return;
	if (State.Hostility        < EffectiveHostilityThreshold) return;

	// Competent leaders gate on favorable conditions; rash ones don't.
	if (Leadership >= ConditionGatedSkillFloor && !AreConditionsFavorable())
	{
		// Hold this tick — wait for night / weather / vulnerability.
		return;
	}

	// Pick the target BEFORE committing anyone (M5): with no valid
	// target the old code still launched -- at the camp itself -- and the
	// party "arrived" at once and walked home as N successes.
	FVector Target;
	if (!FindRaidTargetLocation(Target)) return;

	// All gates passed — commit a fraction of military and start the march.
	LaunchRaid(Target, ComputeMarchHours(Target));
}


bool UQRCampSimComponent::FindRaidTargetLocation(FVector& OutTarget) const
{
	UWorld* W = GetWorld();
	if (!W) return false;
	AActor* Owner = GetOwner();
	const FVector OwnerLoc = Owner ? Owner->GetActorLocation() : FVector::ZeroVector;

	// Raids go for the player's COLONY (user decision, S4-P4): its depot,
	// else the colonist centroid, else the build pieces, else the start
	// anchor. Aiming at the pawn's launch-time position sent parties to a
	// spot the player had long left.
	FVector ColonyLoc;
	AQRGameMode* GM = W->GetAuthGameMode<AQRGameMode>();
	if (!GM || !GM->GetColonyAnchor(ColonyLoc)) return false;

	if (!bAllowInterCampRaids)
	{
		OutTarget = ColonyLoc;
		return true;
	}

	// Inter-camp raids (off by default): score the colony against rival
	// camps by distance, relative weakness and hostility.
	auto Score = [&](const FVector& Loc, float TargetMilitary, float HostilityToTarget) -> float
	{
		const float DistKm = FVector::Distance(OwnerLoc, Loc) / 100000.0f;
		const float DistScore     = FMath::Clamp(1.0f - (DistKm / 25.0f), 0.0f, 1.0f);
		const float WeaknessScore = FMath::Clamp(1.0f - (TargetMilitary / FMath::Max(1.0f, (float)State.MilitaryStrength)), 0.0f, 1.5f);
		const float HostScore     = FMath::Clamp(HostilityToTarget, 0.0f, 1.0f);
		return DistScore * 0.35f + WeaknessScore * 0.30f + HostScore * 0.35f;
	};

	// The colony: unknown military, soft stand-in of 5.
	FVector BestLoc = ColonyLoc;
	float BestScore = Score(ColonyLoc, 5.0f, State.Hostility);

	for (TActorIterator<AActor> It(W); It; ++It)
	{
		AActor* A = *It;
		if (!A || A == Owner) continue;
		UQRCampSimComponent* Other = A->FindComponentByClass<UQRCampSimComponent>();
		if (!Other || Other == this) continue;
		if (Other->CampId == CampId) continue;          // same faction id: allies
		if (State.Hostility < 0.55f) continue;           // only hot camps look at rivals
		const float S = Score(A->GetActorLocation(),
			static_cast<float>(Other->State.MilitaryStrength), State.Hostility);
		if (S > BestScore) { BestScore = S; BestLoc = A->GetActorLocation(); }
	}

	OutTarget = BestLoc;
	return true;
}


float UQRCampSimComponent::GetEffectiveLeadership() const
{
	if (AActor* Owner = GetOwner())
	{
		if (UQRLeaderComponent* L = Owner->FindComponentByClass<UQRLeaderComponent>())
		{
			// Worldgen stamps per-camp variation onto FallbackLeadership
			// (it can't reach the leader component pre-BeginPlay). The camp
			// always carries a leader component, so the fallback was dead:
			// prefer the leader's aptitude once anything actually changed
			// it; an untouched 5.0 default defers to a stamped fallback.
			const bool bLeaderTouched   = !FMath::IsNearlyEqual(L->LeadershipAptitude, 5.0f);
			const bool bFallbackStamped = !FMath::IsNearlyEqual(FallbackLeadership, 5.0f);
			if (bLeaderTouched || !bFallbackStamped)
			{
				return FMath::Clamp(L->LeadershipAptitude, 0.0f, 10.0f);
			}
		}
	}
	return FMath::Clamp(FallbackLeadership, 0.0f, 10.0f);
}


bool UQRCampSimComponent::AreConditionsFavorable() const
{
	UWorld* W = GetWorld();
	if (!W) return false;

	AQRGameMode* GM = W->GetAuthGameMode<AQRGameMode>();
	if (!GM) return false;

	int32 Score = 0;

	// Night ≈ +1
	if (GM->bIsNight) ++Score;

	// Active weather event ≈ +1. Direct call — the old reflective lookup
	// searched for a property named "bEventActive" that has never existed
	// on UQRWeatherComponent, so weather NEVER counted toward raid
	// conditions. Both classes live in this module; no reflection needed.
	if (UQRWeatherComponent* Weather = GM->Weather)
	{
		if (Weather->HasActiveEvent()) ++Score;
	}

	// Player away from the colony (out exploring: an undefended base)
	// ≈ +1. The old test measured the player's distance from THIS camp
	// (> 8 km), which on the 8 km map almost never fired and said nothing
	// about the base the raid now targets.
	if (APlayerController* PC = W->GetFirstPlayerController())
	{
		APawn* P = PC->GetPawn();
		FVector ColonyLoc;
		if (P && GM->GetColonyAnchor(ColonyLoc) &&
			FVector::Dist2D(P->GetActorLocation(), ColonyLoc) > 40000.0f)   // 400 m
		{
			++Score;
		}
	}

	// 2+ favorable conditions = launch.
	return Score >= 2;
}
