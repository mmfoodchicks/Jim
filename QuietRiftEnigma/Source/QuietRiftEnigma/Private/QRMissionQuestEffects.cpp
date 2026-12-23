#include "QRMissionQuests.h"
#include "QRCampRules.h"
#include "QRCampSimComponent.h"
#include "QRCharacter.h"
#include "QRColonyActorIndex.h"
#include "QRColonyStateComponent.h"
#include "QRFactionCamp.h"
#include "QRFarmPlotActor.h"
#include "QRFramePiece.h"
#include "QRGameMode.h"
#include "QRLeaderComponent.h"
#include "QRMapRules.h"
#include "QRMissionErrand.h"
#include "QRMissionPlaces.h"
#include "QRMissionTaskRules.h"
#include "QRMissionStranger.h"
#include "QRMountHusbandryComponent.h"
#include "QRNPCAppearance.h"
#include "QRNPCBrainComponent.h"
#include "QRNPCColonist.h"
#include "QRNPCMovement.h"
#include "QRPowerPiece.h"
#include "QRPowerRules.h"
#include "QRPredatorDirector.h"
#include "QRResearchComponent.h"
#include "QRSaveSnapshotLibrary.h"
#include "QRSurvivalComponent.h"
#include "QRWildlifeAIController.h"
#include "QRWorldItem.h"
#include "Wildlife/QRWildlife_GlassjawCluster.h"
#include "Wildlife/QRWildlife_VaultbackDray.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include <utility>

// What follows from a side quest. Goods only change hands where they
// physically are; everything else is people: how they feel, what they have
// learned, who thinks what of us (the reward law, bible section 1).
namespace QRQuestDeeds
{
	static_assert(int(QRCamp::Kind::Commonwealth) == int(QRQuest::Folk::Commonwealth) && int(QRCamp::Kind::Science) == int(QRQuest::Folk::Science)
		&& int(QRCamp::Kind::Engineers) == int(QRQuest::Folk::Engineers) && int(QRCamp::Kind::Scavengers) == int(QRQuest::Folk::Scavengers)
		&& int(QRCamp::Kind::Splinter) == int(QRQuest::Folk::Splinter) && int(QRCamp::Kind::Concordat) == int(QRQuest::Folk::Concordat), "who likes what is a table by kind");
	static_assert(int(EQRMoralCompassAxis::Compassion) == int(QRQuest::Axis::Compassion) && int(EQRMoralCompassAxis::Autonomy) == int(QRQuest::Axis::Autonomy)
		&& int(EQRMoralCompassAxis::RemnantCuriosity) == int(QRQuest::Axis::Remnant), "the leader keeps the policy vector in this order");

	constexpr double StandCm  = 2400.0;   // strangers wait this far from the middle of the camp
	constexpr double AppearCm = 7000.0;   // and come into sight here
	constexpr double GuardCm  = 13000.0;  // a player this near wakes what watches over a nest

	static bool Edge(const UWorld* World, const FVector& From, double Far, float Yaw, FVector& Out)
	{
		for (const float Turn : { 0.0f, 20.0f, -20.0f, 45.0f, -45.0f, 80.0f, -80.0f, 130.0f, -130.0f, 180.0f })
			if (QRMissionErrand::Ground(World, From + FRotator(0.0f, Yaw + Turn, 0.0f).Vector() * Far, Out) && FMath::Abs(Out.Z - From.Z) < 2500.0) return true;
		return false;
	}

	// One more of us, weak and with a trade of their own.
	static AQRNPCColonist* Newcomer(UWorld* World, const FTransform& Pose, const FVector& Home, const FString& Name, const FQRNPCAppearance* Was, float HealthPart)
	{
		FQRNPCAppearance Look;
		Look.Preset   = Was ? Was->Preset : QRAppearance::SurvivorPreset();
		Look.BodyType = Was ? Was->BodyType : QRAppearance::BodyTypeForName(Name);
		Look.Seed     = Was ? Was->Seed : QRAppearance::SeedForName(Name);
		AQRNPCColonist* Person = World->SpawnActorDeferred<AQRNPCColonist>(AQRNPCColonist::StaticClass(), Pose, nullptr, nullptr,
			ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
		if (!Person) return nullptr;
		Person->DisplayName  = FText::FromString(Name);
		Person->ColonistRole = static_cast<EQRNPCRole>(QRCamp::JobOf(static_cast<QRCamp::Kind>(FMath::RandRange(0, int32(QRCamp::Kind::Count) - 1)), unsigned(FMath::RandRange(0, 9999))));
		Person->bRecruited   = true;
		Person->SavedMorale  = QRCamp::NewcomerMorale;
		Person->SetAppearance(Look);
		Person->FinishSpawning(Pose);
		if (Person->Survival) Person->Survival->DrainHealth(Person->Survival->MaxHealth * (1.0f - HealthPart));
		// The camp is home from now on, not the spot they were found at.
		if (Person->Brain)
		{
			const FVector Corner = Home + FRotator(0.0f, FMath::FRandRange(0.0f, 360.0f), 0.0f).Vector() * 900.0;
			FVector Bed;
			Person->Brain->HomePosition = Person->Brain->AssignedBed = QRMissionErrand::Ground(World, Corner, Bed) ? Bed : Home;
		}
		return Person;
	}

	static FQRSurvivorRecord* RecordOf(UQRColonyStateComponent* Colony, const FString& Name)
	{
		return Colony ? Colony->SurvivorRecords.FindByPredicate([&Name](const FQRSurvivorRecord& Each)
			{ return Each.bIsAlive && Each.DisplayName.ToString() == Name; }) : nullptr;
	}

	static QRMap::EMark MarkOf(std::string_view Word)
	{
		using QRMap::EMark;
		return Word == "Wreck" ? EMark::Wreck : Word == "Cave" ? EMark::Cave : Word == "Danger" ? EMark::PinDanger
			: Word == "Home" ? EMark::PinShelter : EMark::Landmark;
	}

	static bool FamilyOf(std::string_view Word, EQRResearchFamily& Out)
	{
		const std::pair<std::string_view, EQRResearchFamily> All[] = {
			{ "Food", EQRResearchFamily::Food }, { "Water", EQRResearchFamily::Water }, { "Medicine", EQRResearchFamily::Medicine },
			{ "Materials", EQRResearchFamily::Materials }, { "Metalwork", EQRResearchFamily::Metalwork }, { "Electronics", EQRResearchFamily::Electronics },
			{ "Agriculture", EQRResearchFamily::Agriculture }, { "Ecology", EQRResearchFamily::Ecology }, { "Military", EQRResearchFamily::Military },
			{ "Remnant", EQRResearchFamily::Remnant } };
		for (const auto& Each : All) if (Each.first == Word) { Out = Each.second; return true; }
		return false;
	}
}

void UQRMissionQuests::Carry(FQRErrand& E, const char* Effects)
{
	QRQuest::EachEffect(Effects ? Effects : "", [&](const QRQuest::Effect& Effect) { Do(E, Effect); });
}

void UQRMissionQuests::Do(FQRErrand& E, const QRQuest::Effect& Effect)
{
	using namespace QRQuestDeeds;
	AQRGameMode* Mode = Game();
	UWorld* World = GetWorld();
	if (!Mode || !World || DoDeal(E, Effect)) return;
	const std::string_view Word = QRQuest::WordOf(Effect);
	const std::string_view Param(Effect.Param);
	const float Value = float(Effect.Value);
	FQRErrandSaveData& S = E.Saved;
	UQRColonyStateComponent* Colony = Mode->ColonyState;
	// Whom it is about, or, when it is about nobody, whoever told it.
	AQRNPCColonist* Person = E.Subject.IsValid() ? E.Subject.Get() : E.Teller.Get();
	const FString Name = Person ? Person->DisplayName.ToString() : FString();
	FVector Home = S.Place;
	Mode->GetColonyAnchor(Home);

	if (Word == "Morale") { if (Colony) Colony->ApplyColonyMoraleEvent(Value); }
	else if (Word == "Mood")
	{
		if (FQRSurvivorRecord* Record = RecordOf(Colony, Name))
		{
			Record->Morale = FMath::Clamp(Record->Morale + Value, 0.0f, 100.0f);
			Colony->RecalculateColonyStats();
		}
	}
	else if (Word == "Lift")
	{
		if (Name.IsEmpty()) return;
		float& Lift = Kept.Lifts.FindOrAdd(Name);
		Lift = FMath::Min(QRQuest::LiftCap, Lift + Value);
	}
	else if (Word == "Calm")
	{
		if (!Person) return;
		Person->Career.ShakenHours = 0.0f;
		Person->Career.Composure = FMath::Min(FMath::Max(10.0f, Person->Career.Composure), Person->Career.Composure + QRQuest::BolderBy);
	}
	else if (Word == "XP")
	{
		if (!Person || Person->ColonistRole == EQRNPCRole::Unassigned) return;
		const int32 Trade = int32(Person->ColonistRole);
		if (Person->Career.JobXP.Num() <= Trade) Person->Career.JobXP.SetNumZeroed(Trade + 1);
		Person->Career.JobXP[Trade] += Effect.Value;
		// Whoever has a desk learns that along with the trade, most of all when
		// it was about them: 10 points make somebody new to it a head like others.
		if (Person->Leads()) Person->Career.XP += Value / (Person == E.Subject.Get() ? 3.0f : 10.0f);
	}
	else if (Word == "Retrain")
	{
		// The work they learned it in, whatever they do by now.
		if (Person) Person->Career.Specialty = S.Number > 0 && S.Number <= int32(EQRNPCRole::Hunter) ? static_cast<EQRNPCRole>(S.Number) : Person->ColonistRole;
	}
	else if (Word == "Leader") { if (Mode->ColonyLeader) Mode->ColonyLeader->GainLeaderXP(Value); }
	else if (Word == "Trust") { if (AQRFactionCamp* Camp = E.Camp.Get()) Camp->ChangeTrust(Value); }
	else if (Word == "Aid")
	{
		AQRFactionCamp* Camp = E.Camp.Get();
		if (Camp && Camp->Sim) Camp->Sim->AddToStore(Param == "Food" ? QRCamp::Food : Param == "Water" ? QRCamp::Water : QRCamp::Medicine, Value);
	}
	else if (Word == "Compass")
	{
		const int32 Axis = QRQuest::AxisOf(Param);
		if (Axis < 0) return;
		if (UQRLeaderComponent* Leader = Mode->ColonyLeader; Leader && Leader->CampPolicyVector.IsValidIndex(Axis))
			Leader->CampPolicyVector[Axis] = FMath::Clamp(Leader->CampPolicyVector[Axis] + Value * QRQuest::CompassStep, -1.0f, 1.0f);
		for (TActorIterator<AQRFactionCamp> It(World); It; ++It)
		{
			const int32 Pull = QRQuest::Pull(QRQuest::Axis(Axis), QRQuest::Folk(int32(It->Kind())));
			if (Pull != 0 && It->HasMet() && !It->HasFallen() && QRCamp::Talks(It->Kind())) It->ChangeTrust(float(Pull) * Value * QRQuest::TrustPerPoint);
		}
	}
	else if (Word == "Points")
	{
		EQRResearchFamily Family = EQRResearchFamily::Food;
		if (Mode->Research && FamilyOf(Param, Family)) Mode->Research->AddResearchPoints(Value, Family);
	}
	else if (Word == "Road")
	{
		// The way through the place, for as long as the light and the bunk stand.
		Kept.Roads.Add(S.Place);
		while (Kept.Roads.Num() > QRTask::MostRoads) Kept.Roads.RemoveAt(0);
		QRMissionErrand::Draw(World, QRMap::EMark::PinShelter, S.Place, FString(TEXT("Half way to ")) + S.PlaceName);
		KeepRoads();
	}
	else if (Word == "Ease") { if (Mode->ColonyLeader) Mode->ColonyLeader->HealCondition(S.Item); }
	else if (Word == "Mark") QRMissionErrand::Draw(World, MarkOf(Param), S.Place, QRMissionErrand::LabelOf(S.PlaceName));
	else if (Word == "MarkCamp")
	{
		if (const AQRFactionCamp* Camp = E.Camp.Get()) QRMissionErrand::Draw(World, QRMap::EMark::Camp, Camp->GetActorLocation(), Camp->Title());
	}
	else if (Word == "Intel")
	{
		if (S.Number >= 0 && S.Number < QRMap::MarkCount) QRMissionErrand::Draw(World, QRMap::EMark(S.Number), S.Place, QRMissionErrand::LabelOf(S.PlaceName));
	}
	// Hunters are counted round the camp only, and a smell comes home with people.
	else if (Word == "Smell") UQRPredatorDirector::Heard(World, Home, QRQuest::SmellCm);
	else if (Word == "Yield")
	{
		const UQRItemDefinition* Def = FQRSaveSnapshot::ResolveItemDefinition(FName(ANSI_TO_TCHAR(Effect.Param)));
		if (!Def) return;
		FActorSpawnParameters Args;
		Args.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		// Beside what it came out of, not inside it.
		const FVector Pile = (S.Spots.IsEmpty() ? S.Place : S.Spots[0]) + FRotator(0.0f, FMath::FRandRange(0.0f, 360.0f), 0.0f).Vector() * 330.0;
		FVector At;
		if (!QRMissionErrand::Ground(World, Pile, At)) At = Pile;
		if (AQRWorldItem* Drop = World->SpawnActor<AQRWorldItem>(AQRWorldItem::StaticClass(), At + FVector(0.0, 0.0, 40.0), FRotator::ZeroRotator, Args)) Drop->InitializeFrom(Def, Effect.Value);
	}
	else if (Word == "Wake")
	{
		const FVector Pod = S.Spots.IsEmpty() ? S.Place : S.Spots[0];
		for (int32 I = 0; I < Effect.Value; ++I)
		{
			FVector At;
			const FVector Beside = FRotator(0.0f, 140.0f * I, 0.0f).Vector() * 340.0;
			if (!QRMissionErrand::Ground(World, Pod + Beside, At)) At = Pod + Beside;
			const FString New = QRMissionPlaces::FreeName(World, Colony);
			AQRNPCColonist* Sleeper = Newcomer(World, FTransform(FRotator(0.0f, 140.0f * I + 180.0f, 0.0f), At + FVector(0.0, 0.0, 95.0)), Home, New, nullptr, 0.4f);
			if (!Sleeper) continue;
			if (I == 0) S.Subject = New;
			// They know nobody else here: they walk home with whoever woke them.
			if (AQRCharacter* By = Actor.Get(); By && Sleeper->Brain) Sleeper->Brain->OrderFollow(By);
		}
	}
	else if (Word == "Arrive")
	{
		// They know the way: from the edge of what one sees, on foot, to the camp.
		const float Yaw = S.Place.IsZero() || FVector::Dist2D(S.Place, Home) < 3000.0 ? FMath::FRandRange(0.0f, 360.0f) : float((S.Place - Home).Rotation().Yaw);
		for (int32 I = 0; I < Effect.Value; ++I)
		{
			FVector At;
			if (!Edge(World, Home, AppearCm, Yaw + 9.0f * I, At)) At = Home + FVector(200.0 * I, 300.0, 0.0);
			Newcomer(World, FTransform(FRotator(0.0f, float((Home - At).Rotation().Yaw), 0.0f), At + FVector(0.0, 0.0, 95.0)), Home,
				QRMissionPlaces::FreeName(World, Colony), nullptr, QRCamp::NewcomerHealth);
		}
	}
	else if (Word == "Join")
	{
		AQRMissionStranger* Was = E.Stranger.Get();
		if (!Was || !Was->Survival) return;
		const FTransform Pose(FRotator(0.0f, float(Was->GetActorRotation().Yaw), 0.0f), Was->GetActorLocation());
		const FQRNPCAppearance Look = Was->Appearance;
		const float Part = FMath::Clamp(Was->Survival->Health / FMath::Max(1.0f, Was->Survival->MaxHealth), 0.1f, 1.0f);
		Was->SetMood(AQRMissionStranger::Leaves);   // not a death
		Was->Destroy();
		Newcomer(World, Pose, Home, S.Subject, &Look, Part);
	}
	else if (Word == "Part")
	{
		AQRMissionStranger* Stranger = E.Stranger.Get();
		if (!Stranger) return;
		// Brought to a gate, they walk in; otherwise away from ours.
		const FVector Here = Stranger->GetActorLocation();
		const AQRFactionCamp* Camp = E.Camp.Get();
		Stranger->WalkOff(Camp && FVector::Dist2D(Here, Camp->GetActorLocation()) < 15000.0 ? Here * 2.0 - Camp->GetActorLocation() : Home);
	}
	else if (Word == "Leave") { if (AQRNPCColonist* Ours = E.Subject.Get()) Ours->WalkAway(); }
	else if (Word == "Return") { if (AQRNPCColonist* Ours = E.Subject.Get()) Ours->SetAway(false); }
	else if (Word == "Mend")
	{
		for (TActorIterator<AQRFramePiece> It(World); It; ++It)
			if (It->Breakable() && FVector::DistSquared(It->GetActorLocation(), S.Place) < 2500.0) It->RestoreWall(1.0f, 1.0f, 0.0f);
		if (const UQRPowerGridSubsystem* Grid = UQRPowerGridSubsystem::Get(World))
			for (const TWeakObjectPtr<AQRPowerPiece>& Entry : Grid->GetPieces())
				if (AQRPowerPiece* Piece = Entry.Get(); Piece && Piece->GetKind() == QRPower::Kind::Generator && FVector::DistSquared(Piece->GetActorLocation(), S.Place) < 2500.0)
					Piece->SetFuel(FMath::Max(Piece->GetFuel(), float(S.Number)));
	}
	else if (Word == "Burn")
	{
		for (TActorIterator<AQRFarmPlotActor> It(World); It; ++It)
			if (It->BaseState == EQREarthCropBaseState::Mutated && FVector::Dist2D(It->GetActorLocation(), S.Place) < 1000.0) It->BurnAndReplant();
	}
	else if (Word == "Perish")
	{
		if (AQRWildlifeBase* Beast = E.Animal.Get(); Beast && !Beast->IsDead()) Beast->TakeDamage_Wildlife(Beast->MaxHealth * 10.0f, nullptr);
	}
	else if (Word == "Heal" || Word == "Soothe" || Word == "Free")
	{
		AQRWildlifeBase* Beast = E.Animal.Get();
		if (!Beast || Beast->IsDead()) return;
		UQRMountHusbandryComponent* Care = Beast->FindComponentByClass<UQRMountHusbandryComponent>();
		if (Word == "Heal")
		{
			Beast->CurrentHealth = Beast->MaxHealth * 0.8f;
			if (!Beast->GetController()) Beast->SpawnDefaultController();
			// One day's trust: the rest of the taming is up to whoever feeds it.
			if (Care && !Care->bIsTamed) Care->DaysTamed = FMath::Max(Care->DaysTamed, 1.0f);
		}
		if (Care && Word != "Free") Care->CurrentStressPool = 0.0f;
		// Brought home, it stays there again. A pen keeps its own.
		if (AQRWildlifeAIController* Will = Word == "Soothe" && !(Care && Care->bPenned) ? Cast<AQRWildlifeAIController>(Beast->GetController()) : nullptr) Will->StayNear(Beast->GetActorLocation());
		if (Care && Word == "Free")
		{
			// Nobody's any more: not on a rope, not in a pen.
			Care->DropLead();
			Care->SetPen(nullptr);
			Care->bIsTamed = false;
			Care->DaysTamed = 0.0f;
		}
		Beast->ForceNetUpdate();
	}
}

// ── Whoever and whatever a quest brings along ─────────────────

void UQRMissionQuests::SpawnStranger(FQRErrand& E, bool bAgain)
{
	using namespace QRQuestDeeds;
	const AQRGameMode* Mode = Game();
	UWorld* World = GetWorld();
	FVector Colony;
	if (!Mode || !World || !Mode->GetColonyAnchor(Colony)) return;
	FQRErrandSaveData& S = E.Saved;
	if (S.Subject.IsEmpty()) S.Subject = QRMissionPlaces::FreeName(World, Mode->ColonyState);
	// Somebody out there is found where they lit their fire.
	const QRQuest::Quest* Rule = RuleOf(E);
	const bool bOutThere = Rule && QRTask::OutThere(*Rule);
	if (bOutThere && S.Where.IsZero()) S.Where = S.Place;

	// They come from the place they speak of, where there is one.
	const float Yaw = S.Place.IsZero() ? FMath::FRandRange(0.0f, 360.0f) : float((S.Place - Colony).Rotation().Yaw);
	FVector Stand = S.Where, Start = S.Where;
	if (!bOutThere && (S.Where.IsZero() || !bAgain))
	{
		if (!Edge(World, Colony, StandCm, Yaw, Stand)) Stand = Colony;
		if (!Edge(World, Colony, AppearCm, float((Stand - Colony).Rotation().Yaw), Start)) Start = Stand;
	}
	else if (QRMissionErrand::Ground(World, S.Where, Start) && bOutThere) Stand = Start;
	S.Where = Stand;
	const FTransform Pose(FRotator(0.0f, float((Colony - Start).Rotation().Yaw), 0.0f), Start + FVector(0.0, 0.0, 95.0));
	AQRMissionStranger* Who = World->SpawnActorDeferred<AQRMissionStranger>(AQRMissionStranger::StaticClass(), Pose, nullptr, nullptr,
		ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
	if (!Who) return;
	Who->Setup(S.Id, S.Subject);
	FQRNPCAppearance Look;
	Look.Preset   = QRAppearance::SurvivorPreset();
	Look.BodyType = QRAppearance::BodyTypeForName(S.Subject);
	Look.Seed     = QRAppearance::SeedForName(S.Subject);
	Who->SetAppearance(Look);
	Who->FinishSpawning(Pose);
	FQRNPCMovement::SnapToGround(Who);
	const QRQuest::Way* Way = WayOf(E);
	const bool bWalks = Way && (!QRContract::Is(*Rule) || QRContract::Escorts(*Way));
	if (bWalks) Who->SetMood(AQRMissionStranger::Waits);   // after a load: ask them to come along again
	if (Who->Brain) Who->Brain->OrderHold(bWalks ? Start : Stand);
	E.Stranger = Who;
}

void UQRMissionQuests::SpawnAnimal(FQRErrand& E)
{
	UWorld* World = GetWorld();
	if (!World) return;
	FQRErrandSaveData& S = E.Saved;
	const bool bHurt = S.Id == TEXT("SQ_FAUNA_005");
	FVector At = S.Where.IsZero() ? S.Place : S.Where;
	if (!bHurt)
	{
		// It keeps out of sight until somebody comes near what it guards.
		double Away = 0.0;
		QRMissionErrand::NearestPlayer(World, S.Place, Away);
		if (Away > QRQuestDeeds::GuardCm) return;
		At = S.Place + FVector(600.0, 0.0, 0.0);
	}
	if (!QRMissionErrand::Ground(World, At, At)) return;
	const FTransform Pose(FRotator(0.0f, FMath::FRandRange(0.0f, 360.0f), 0.0f), At + FVector(0.0, 0.0, 120.0));
	UClass* Kind = bHurt ? AQRWildlife_VaultbackDray::StaticClass() : AQRWildlife_GlassjawCluster::StaticClass();
	AQRWildlifeBase* Beast = World->SpawnActorDeferred<AQRWildlifeBase>(Kind, Pose, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
	if (!Beast) return;
	// Hurt as it is, it does not go anywhere.
	if (bHurt) Beast->AutoPossessAI = EAutoPossessAI::Disabled;
	Beast->FinishSpawning(Pose);
	if (bHurt)
	{
		// Nobody moves it, so nothing sets it down either.
		Beast->SetActorLocation(At + FVector(0.0, 0.0, Beast->GetSimpleCollisionHalfHeight() + 2.0));
		Beast->CurrentHealth = Beast->MaxHealth * 0.3f;
	}
	else E.bGuard = true;
	E.Animal = Beast;
}
