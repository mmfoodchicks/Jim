#include "QRMissionErrand.h"
#include "QRArmoryRackActor.h"
#include "QRCampCount.h"
#include "QRCampRules.h"
#include "QRCampSimComponent.h"
#include "QRCapitalOutpost.h"
#include "QRCharacter.h"
#include "QRCodexSubsystem.h"
#include "QRColonyActorIndex.h"
#include "QRColonyBoardComponent.h"
#include "QRCraftingBench.h"
#include "QRCraftingComponent.h"
#include "QRDefenceDirector.h"
#include "QRDefencePiece.h"
#include "QRDepotActor.h"
#include "QRDirectiveRules.h"
#include "QRFactionCamp.h"
#include "QRFramePiece.h"
#include "QRGameMode.h"
#include "QRInventoryComponent.h"
#include "QRItemDefinition.h"
#include "QRItemInstance.h"
#include "QRMapComponent.h"
#include "QRMapDirector.h"
#include "QRMapRules.h"
#include "QRMissionQuestRules.h"
#include "QRMissionStranger.h"
#include "QRMountHusbandryComponent.h"
#include "QRNoise.h"
#include "QRNPCBrainComponent.h"
#include "QRNPCColonist.h"
#include "QRPowerPiece.h"
#include "QRPowerRules.h"
#include "QRPredatorDirector.h"
#include "QRRemnantRules.h"
#include "QRRemnantSite.h"
#include "QRResearchComponent.h"
#include "QRSky.h"
#include "QRSurvivalComponent.h"
#include "QRWeatherComponent.h"
#include "QRWildlifeBase.h"
#include "QRWreckHatch.h"
#include "CollisionQueryParams.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/HitResult.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"

namespace QRMissionErrandParts
{
	static AQRNPCColonist* Ours(const FQRErrand& E)
	{
		AQRNPCColonist* Person = E.Subject.Get();
		return Person && !Person->IsColonistDead() ? Person : nullptr;
	}

	// Where the one this is about stands: the animal, the stranger, ours.
	static bool Whereabouts(const FQRErrand& E, FVector& Out)
	{
		const AActor* Who = E.Animal.Get();
		if (!Who) Who = E.Stranger.Get();
		if (!Who) Who = Ours(E);
		if (!Who) return false;
		Out = Who->GetActorLocation();
		return true;
	}

	static bool Hunts(const AQRWildlifeBase& Beast)
	{
		const UQRMountHusbandryComponent* Care = Beast.FindComponentByClass<UQRMountHusbandryComponent>();
		return Beast.BehaviorRole == EQRWildlifeBehaviorRole::Predator && !Beast.IsDead() && !(Care && Care->IsKept());
	}

	static bool QuietBunk(const UWorld* World, const AQRNPCColonist& Person)
	{
		if (!Person.Career.Bunk.IsValid()) return false;
		const AQRFramePiece* Bed = nullptr;
		for (TActorIterator<AQRFramePiece> It(World); It && !Bed; ++It)
			if (It->PlanId() == AQRFramePiece::BunkId() && It->Guid() == Person.Career.Bunk) Bed = *It;
		if (!Bed) return false;
		const FVector At = Bed->GetActorLocation();
		const double Loud = FMath::Square(double(QRQuest::QuietBunkM) * 100.0);
		for (const AActor* Bench : UQRColonyActorIndex::Benches(World))
			if (Bench && FVector::DistSquared2D(Bench->GetActorLocation(), At) < Loud) return false;
		if (const UQRPowerGridSubsystem* Grid = UQRPowerGridSubsystem::Get(World))
			for (const TWeakObjectPtr<AQRPowerPiece>& Entry : Grid->GetPieces())
			{
				const AQRPowerPiece* Piece = Entry.Get();
				if (Piece && Piece->GetKind() == QRPower::Kind::Generator && FVector::DistSquared2D(Piece->GetActorLocation(), At) < Loud) return false;
			}
		return true;
	}

	static int32 Pieces(const UWorld* World, const FVector& At, double Cm, bool (*Counts)(const AQRFramePiece&))
	{
		int32 Found = 0;
		for (TActorIterator<AQRFramePiece> It(World); It; ++It)
			Found += FVector::DistSquared2D(It->GetActorLocation(), At) <= Cm * Cm && Counts(**It);
		return Found;
	}

	static void Fit(TArray<int32>& Numbers, int32 Num)
	{
		if (Numbers.Num() != Num) Numbers.Init(0, Num);
	}

	// Done of Target for the tracker. One count is shown as it is; several
	// things to do are counted as things done.
	static QRMissionErrand::FProgress Sum(const QRDirective::List& Goal, const int32* Now, const TArray<int32>& Best, const TArray<int32>& Start)
	{
		QRMissionErrand::FProgress Out;
		Out.bMet = Goal.Num > 0;
		bool bCounts = true;
		for (int32 I = 0; I < Goal.Num; ++I)
		{
			const bool bMet = QRDirective::Met(Goal.Items[I], Now[I], Best[I], Start[I]);
			Out.bMet = Out.bMet && bMet;
			bCounts = bCounts && (Goal.Num == 1 || QRDirective::Target(Goal.Items[I], Start[I]) <= 6);
		}
		// "30 pieces, and keep them a day": until they are there, the pieces are
		// what people follow.
		for (int32 I = 0; I < Goal.Num && !bCounts; ++I)
		{
			const int32 Wanted = QRDirective::Target(Goal.Items[I], Start[I]);
			if (Wanted <= 6 || QRDirective::Met(Goal.Items[I], Now[I], Best[I], Start[I])) continue;
			Out.Target = Wanted;
			Out.Done = QRDirective::Done(Goal.Items[I], Now[I], Best[I], Start[I]);
			return Out;
		}
		for (int32 I = 0; I < Goal.Num; ++I)
		{
			const bool bMet = QRDirective::Met(Goal.Items[I], Now[I], Best[I], Start[I]);
			Out.Target += bCounts ? QRDirective::Target(Goal.Items[I], Start[I]) : 1;
			Out.Done += bCounts ? QRDirective::Done(Goal.Items[I], Now[I], Best[I], Start[I]) : int32(bMet);
		}
		return Out;
	}
}

bool QRMissionErrand::StaysInCamp(EQRNPCRole Job)
{
	switch (Job)
	{
	case EQRNPCRole::Gatherer:
	case EQRNPCRole::Hauler:
	case EQRNPCRole::Miner:
	case EQRNPCRole::Scout:
	case EQRNPCRole::Hunter: return false;
	default: return true;
	}
}

TArray<AQRCharacter*, TInlineAllocator<4>> QRMissionErrand::Players(const UWorld* World)
{
	TArray<AQRCharacter*, TInlineAllocator<4>> Out;
	if (!World) return Out;
	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		const APlayerController* PC = It->Get();
		AQRCharacter* Person = PC ? Cast<AQRCharacter>(PC->GetPawn()) : nullptr;
		if (Person && !(Person->Survival && Person->Survival->bIsDead)) Out.Add(Person);
	}
	return Out;
}

AQRCharacter* QRMissionErrand::NearestPlayer(const UWorld* World, const FVector& To, double& OutCm)
{
	AQRCharacter* Best = nullptr;
	OutCm = TNumericLimits<double>::Max();
	for (AQRCharacter* Person : Players(World))
	{
		const double Cm = FVector::Dist2D(Person->GetActorLocation(), To);
		if (Cm < OutCm) { OutCm = Cm; Best = Person; }
	}
	return Best;
}

bool QRMissionErrand::Ground(const UWorld* World, const FVector& XY, FVector& Out, const AActor* Not)
{
	FHitResult Hit;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(QRErrandGround), false);
	if (!World || !World->LineTraceSingleByObjectType(Hit, FVector(XY.X, XY.Y, XY.Z + 200000.0), FVector(XY.X, XY.Y, XY.Z - 200000.0),
		FCollisionObjectQueryParams(ECC_WorldStatic), Query) || Hit.ImpactNormal.Z < 0.7f) return false;
	if (Not && Hit.GetActor() == Not) return false;
	// A tree or a boulder of the dressing is no ground to stand on.
	if (Cast<UInstancedStaticMeshComponent>(Hit.GetComponent())) return false;
	Out = Hit.ImpactPoint;
	return true;
}

FString QRMissionErrand::Direction(const FVector& From, const FVector& To)
{
	const double East = QRMap::EastOf(To.X / 100.0) - QRMap::EastOf(From.X / 100.0);
	const double North = QRMap::NorthOf(To.Y / 100.0) - QRMap::NorthOf(From.Y / 100.0);
	const double Metres = FMath::Sqrt(East * East + North * North);
	const FString Way = ANSI_TO_TCHAR(QRMap::Compass(QRMap::BearingDeg(East, North)));
	if (Metres < 40.0) return TEXT("in the middle of the camp");
	const int32 Said = QRMap::SpokenMetres(Metres);
	return Said >= 1000 ? FString::Printf(TEXT("%.1f km %s of the camp"), Said / 1000.0, *Way)
		: FString::Printf(TEXT("%d m %s of the camp"), Said, *Way);
}

FString QRMissionErrand::Roughly(const FVector& From, const FVector& To)
{
	const double East = QRMap::EastOf(To.X / 100.0) - QRMap::EastOf(From.X / 100.0);
	const double North = QRMap::NorthOf(To.Y / 100.0) - QRMap::NorthOf(From.Y / 100.0);
	const double Metres = FMath::Sqrt(East * East + North * North);
	const FString Side = ANSI_TO_TCHAR(QRMap::Compass(QRMap::BearingDeg(East, North)));
	const int32 Halves = FMath::RoundToInt32(Metres / 500.0);
	if (Halves < 2) return FString(TEXT("a few hundred metres to the ")) + Side;
	return FString::Printf(TEXT("about %d%s km to the %s"), Halves / 2, Halves % 2 ? TEXT(".5") : TEXT(""), *Side);
}

namespace QRMissionErrandParts
{
	// Names that are no names of their own: small letters in a sentence.
	static const TCHAR* const Common[] = { TEXT("Wreck"), TEXT("Cave Mouth"), TEXT("Thermal Vent Field"), TEXT("Flooded Sinkhole"),
		TEXT("Ice Tunnel"), TEXT("Meteor Impact Field"), TEXT("Listening post"), TEXT("Forward post"), TEXT("Hardpoint"), TEXT("Inner sanctum") };
}

FString QRMissionErrand::The(const FString& Name)
{
	if (Name.IsEmpty()) return TEXT("the place");
	if (Name.StartsWith(TEXT("the "))) return Name;
	for (const TCHAR* Each : QRMissionErrandParts::Common)
		if (Name.Equals(Each, ESearchCase::IgnoreCase)) return TEXT("the ") + Name.ToLower();
	return TEXT("the ") + Name;
}

FString QRMissionErrand::LabelOf(const FString& Spoken)
{
	// "The Still Choir" keeps its article, it is part of the name.
	const FString Name = Spoken.StartsWith(TEXT("the "), ESearchCase::CaseSensitive) ? Spoken.RightChop(4) : Spoken;
	for (const TCHAR* Each : QRMissionErrandParts::Common)
		if (Name.Equals(Each, ESearchCase::IgnoreCase)) return Each;
	return Name;
}

AQRFactionCamp* QRMissionErrand::CampNamed(const UWorld* World, FName CampId)
{
	if (CampId.IsNone()) return nullptr;
	for (TActorIterator<AQRFactionCamp> It(World); It; ++It)
		if (It->Sim && It->Sim->CampId == CampId) return *It;
	return nullptr;
}

bool QRMissionErrand::OnAnyMap(const UWorld* World, QRMap::EMark Kind, const FVector& At)
{
	UQRMapDirector* Maps = UQRMapDirector::Get(World);
	if (!Maps) return false;
	const int32 Id = QRMap::MarkId(Kind, At.X / 100.0, At.Y / 100.0);
	for (const AQRCharacter* Person : Players(World))
		if (Maps->SheetOf(Person).Marks.ContainsByPredicate([Id](const FQRMapMark& Mark)
			{ return Mark.Id == Id && !(Mark.Flags & QRMap::Rumour); })) return true;
	return false;
}

bool QRMissionErrand::Known(const UWorld* World, const FVector& At)
{
	UQRMapDirector* Maps = UQRMapDirector::Get(World);
	if (!Maps) return true;   // a level without maps hides nothing
	for (const AQRCharacter* Person : Players(World))
		for (const FQRMapMark& Mark : Maps->SheetOf(Person).Marks)
			if (!(Mark.Flags & QRMap::Rumour) && FVector::DistSquared2D(FVector(Mark.X * 100.0, Mark.Y * 100.0, 0.0), At) < FMath::Square(9000.0)) return true;
	return false;
}

bool QRMissionErrand::ThreatOver(const UWorld* World, const FQRErrand& E)
{
	const FQRErrandSaveData& S = E.Saved;
	if (S.CampId.IsNone())
	{
		// Number = hours until the storm comes, rounded up, counted from the
		// start. None is shorter than two hours, so an hour later it blows.
		const UQRWeatherComponent* Sky = QRSky::Over(World);
		return S.StepHours >= float(S.Number) + 1.0f && !(Sky && Sky->HasActiveEvent());
	}
	const AQRFactionCamp* Theirs = E.Camp.Get();
	const UQRDefenceDirector* Defence = UQRDefenceDirector::Get(World);
	return S.StepHours >= 0.1f && !(Theirs && Theirs->Sim && Theirs->Sim->GetMarchingRaidCount() > 0) && !(Defence && Defence->UnderAttack());
}

int32 QRMissionErrand::Readiness(const UWorld* World)
{
	int32 Guards = 0, Kits = 0, Shelters = 0, Walls = 0, Weak = 0, Lamps = 0;
	for (const AQRNPCColonist* Person : UQRColonyActorIndex::Colonists(World))
		Guards += Person->bRecruited && !Person->IsColonistDead() && Person->ColonistRole == EQRNPCRole::Guard;
	for (TActorIterator<AQRArmoryRackActor> It(World); It; ++It) Kits += It->GetKitsAvailable() + It->GetKitsCheckedOut();
	for (TActorIterator<AQRDefencePiece> It(World); It; ++It) Shelters += It->Supplied();
	for (TActorIterator<AQRFramePiece> It(World); It; ++It)
	{
		if (It->PlanId() == AQRFramePiece::LampId()) Lamps += !It->LampOff();
		else if (It->Breakable()) (It->Unfinished() || It->NeedsRepair() || It->Broken() ? Weak : Walls) += 1;
	}
	const int32 Medicine = QRCampCount::Goods(World).All[int32(QRDepot::Kind::Medical)];
	return int32(Guards > 0) + int32(Kits >= 2) + int32(Shelters > 0) + int32(Walls >= 4 && Weak == 0) + int32(Medicine >= 2) + int32(Lamps >= 2);
}

bool QRMissionErrand::Idle(const FQRErrand& E)
{
	const AQRCraftingBench* Bench = Cast<AQRCraftingBench>(E.Thing.Get());
	return Bench && Bench->Crafting && Bench->Crafting->RecipeQueue.IsEmpty() && !Bench->Crafting->IsCrafting();
}

void QRMissionErrand::Draw(const UWorld* World, QRMap::EMark Kind, const FVector& At, const FString& Label)
{
	UQRMapDirector* Maps = UQRMapDirector::Get(World);
	const AQRGameMode* Mode = World ? World->GetAuthGameMode<AQRGameMode>() : nullptr;
	if (!Maps) return;
	FQRMapMark New;
	New.Id = QRMap::MarkId(Kind, At.X / 100.0, At.Y / 100.0);
	New.Kind = uint8(Kind);
	New.X = float(At.X / 100.0);
	New.Y = float(At.Y / 100.0);
	New.Day = Mode ? Mode->DayNumber : 0;
	New.Label = Label;
	for (AQRCharacter* Person : Players(World))
	{
		UQRMapDirector::FSheet& Sheet = Maps->SheetOf(Person);
		if (Sheet.Removed.Contains(New.Id) || Sheet.Marks.Num() >= QRMap::MaxMarks) continue;
		// What was only a rumour until now becomes the place itself.
		Sheet.Marks.RemoveAll([&New](const FQRMapMark& Mark) { return Mark.Id == New.Id && (Mark.Flags & QRMap::Rumour); });
		if (Sheet.Marks.ContainsByPredicate([&New](const FQRMapMark& Mark) { return Mark.Id == New.Id; })) continue;
		Sheet.Marks.Add(New);
		if (UQRMapComponent* Link = UQRMapComponent::For(Person)) Link->SetMarks(Sheet.Marks);
	}
}

int32 QRMissionErrand::Read(const QRMissionMeasure::FColony& Colony, const FQRErrand& E, const QRDirective::Clause& Clause)
{
	using namespace QRMissionErrandParts;
	const std::string_view Name(Clause.Measure);
	if (!QRDirective::OfErrand(Name)) return QRMissionMeasure::Read(Colony, Clause);
	const UWorld* World = Colony.World;
	if (!World) return -1;
	const double Cm = 100.0 * FCStringAnsi::Atoi(Clause.Param);
	const FQRErrandSaveData& S = E.Saved;
	FVector At;

	if (Name == "Used") return FMath::CountBits(uint64(uint32(S.Used)));
	if (Name == "Back") return S.bBack ? 1 : 0;
	if (Name == "Evenings") return S.Evenings;
	if (Name == "Asked") return S.Asked.Num();
	if (Name == "Hours") return FMath::FloorToInt(S.StepHours);
	if (Name == "Quiet") return FMath::FloorToInt(S.Quiet);
	if (Name == "Near")
	{
		double Away = 0.0;
		const AQRWildlifeBase* Beast = E.Animal.Get();
		NearestPlayer(World, Beast ? Beast->GetActorLocation() : S.Place, Away);
		return Away <= Cm ? 1 : 0;
	}
	if (Name == "QuietBunk") { const AQRNPCColonist* Who = Ours(E); return Who && QuietBunk(World, *Who) ? 1 : 0; }
	if (Name == "Fits")
	{
		const AQRNPCColonist* Who = Ours(E);
		return Who && Who->ColonistRole != EQRNPCRole::Unassigned && Who->ColonistRole == Who->Career.Specialty ? 1 : 0;
	}
	if (Name == "CampWork") { const AQRNPCColonist* Who = Ours(E); return Who && StaysInCamp(Who->ColonistRole) ? 1 : 0; }
	if (Name == "Learned")
	{
		// The job they had when it began; another one teaches them nothing here.
		const AQRNPCColonist* Who = Ours(E);
		return Who && Who->Career.JobXP.IsValidIndex(S.Number) ? Who->Career.JobXP[S.Number] : 0;
	}
	if (Name == "Out")
	{
		double Beside = 0.0;
		if (!Whereabouts(E, At)) return 0;
		NearestPlayer(World, At, Beside);
		return Beside <= QRQuest::BesideM * 100.0 ? FMath::FloorToInt(FVector::Dist2D(At, Colony.Office) / 100.0) : 0;
	}
	if (Name == "Home")
	{
		// An animal in a pen is home, wherever the pen stands.
		const UQRMountHusbandryComponent* Care = E.Animal.IsValid() ? E.Animal->FindComponentByClass<UQRMountHusbandryComponent>() : nullptr;
		// One that has only just broken out is still on its way through the camp.
		const bool bRuns = Care && E.Saved.Hours < QRQuest::RunsHours;
		return (Care && Care->bPenned) || (!bRuns && Whereabouts(E, At) && FVector::Dist2D(At, Colony.Office) <= Cm) ? 1 : 0;
	}
	if (Name == "Arrived")
	{
		const AQRFactionCamp* Theirs = E.Camp.Get();
		if (!Theirs || Theirs->HasFallen() || !QRCamp::Talks(Theirs->Kind())) return 0;
		// 0 m = is there a camp to take them to at all?
		if (Cm <= 0.0) return 1;
		return Whereabouts(E, At) && FVector::Dist2D(At, Theirs->GetActorLocation()) <= Cm ? 1 : 0;
	}
	if (Name == "Joined")
	{
		for (const AQRNPCColonist* Person : UQRColonyActorIndex::Colonists(World))
			if (Person->bRecruited && !Person->IsColonistDead() && Person->DisplayName.ToString() == S.Subject) return 1;
		return 0;
	}
	if (Name == "Opened") { const AQRWreckHatch* Room = Cast<AQRWreckHatch>(E.Thing.Get()); return Room && Room->IsCleared() ? 1 : 0; }
	if (Name == "Mask")
	{
		for (const AQRCharacter* Person : Players(World))
			if (Person->WearsRespirator() && FVector::Dist2D(Person->GetActorLocation(), S.Place) <= 1500.0) return 1;
		return 0;
	}
	if (Name == "Walls") return Pieces(World, S.Place, Cm, [](const AQRFramePiece& P) { return P.Breakable() && !P.Unfinished() && !P.Broken(); });
	if (Name == "StoresNear")
	{
		int32 Found = 0;
		for (const AQRDepotActor* Store : UQRColonyActorIndex::Depots(World))
			Found += Store && FVector::Dist2D(Store->GetActorLocation(), S.Place) <= Cm;
		return Found;
	}
	if (Name == "LampsNear") return Pieces(World, S.Place, Cm, [](const AQRFramePiece& P) { return P.PlanId() == AQRFramePiece::LampId() && !P.LampOff(); });
	if (Name == "RestNear") return Pieces(World, S.Place, Cm, [](const AQRFramePiece& P) { return P.PlanId() == AQRFramePiece::BunkId(); });
	if (Name == "Dead") return E.bAnimalDead ? 1 : 0;
	if (Name == "Pressure") { const UQRPredatorDirector* Hunters = UQRPredatorDirector::Get(World); return Hunters ? FMath::RoundToInt(Hunters->GetPressure()) : 0; }
	if (Name == "Dealt") { const AQRFactionCamp* Theirs = E.Camp.Get(); return Theirs ? Theirs->DealingsSoFar() : 0; }
	if (Name == "Gate")
	{
		const AQRFactionCamp* Theirs = E.Camp.Get();
		double Away = 0.0;
		return Theirs && NearestPlayer(World, Theirs->GetActorLocation(), Away) && Away <= Cm ? 1 : 0;
	}
	if (Name == "Known")
	{
		// A guest's journal is their own: what any of them studied is noted on
		// the errand (UQRMissionQuests::NoteStudy).
		if (S.Used & 1) return 1;
		const UQRCodexSubsystem* Journal = World->GetSubsystem<UQRCodexSubsystem>();
		return Journal && Journal->GetEntry(S.Item).State >= EQRCodexDiscoveryState::Known ? 1 : 0;
	}
	if (Name == "Seen")
	{
		const UQRResearchComponent* Research = Colony.Game ? Colony.Game->Research.Get() : nullptr;
		return Research && Research->GetCodexState(S.Item) >= EQRCodexDiscoveryState::Observed ? 1 : 0;
	}
	if (Name == "Tested")
	{
		const UQRColonyBoardComponent* Shared = UQRColonyBoardComponent::Get(World);
		const FQRFoodNote* Note = Shared ? Shared->Foods.FindByPredicate([&S](const FQRFoodNote& Each) { return Each.Food == S.Item; }) : nullptr;
		return Note && Note->Known >= uint8(QRFood::EKnown::Tested) ? 1 : 0;
	}
	if (Name == "Supplied")
	{
		const AQRCraftingBench* Bench = Cast<AQRCraftingBench>(E.Thing.Get());
		int32 Missing = 0;
		return Bench && Bench->Crafting && !Idle(E) && Bench->Crafting->GetCurrentDemandItem(Missing).IsNone() ? 1 : 0;
	}
	if (Name == "Stalked")
	{
		int32 Found = 0;
		for (TActorIterator<AQRWildlifeBase> It(World); It; ++It)
			Found += Hunts(**It) && FVector::Dist2D(It->GetActorLocation(), S.Place) <= Cm;
		return Found;
	}
	if (Name == "Beside") return S.Beside;
	if (Name == "Ready")
		return !S.CampId.IsNone() ? Readiness(World) : int32(QRMissionMeasure::Holds(Colony, "WallsWorn <= 0"))
			+ int32(QRMissionMeasure::Holds(Colony, "FoodDays >= 1")) + int32(QRMissionMeasure::Holds(Colony, "Unhoused <= 0"));
	if (Name == "Passed")
	{
		if (!ThreatOver(World, E)) return 0;
		const UQRDefenceDirector* Defence = S.CampId.IsNone() || !Colony.Game ? nullptr : UQRDefenceDirector::Get(World);
		if (!Defence) return 1;
		const double Since = Colony.Game->GetTotalGameHours() - S.StepHours;
		for (const FQRRaidReport& Each : Defence->GetReports())
		{
			// Day 1 begins at 06:00, hour 0 of the count.
			const double When = (Each.Day - 1) * 24.0 + FMath::Fmod(double(Each.Hour) + 18.0, 24.0);
			if (Each.bLoss && When >= Since - 0.05) return 0;
		}
		return 1;
	}

	// ── About another camp (contracts) ──────────────────────────
	if (Name == "Larder")
	{
		const AQRFactionCamp* Theirs = E.Camp.Get();
		if (!Theirs || !Theirs->Sim) return 0;
		const std::string_view What(Clause.Param);
		return FMath::FloorToInt(Theirs->Sim->StoredDays(What == "Food" ? QRCamp::Food : What == "Water" ? QRCamp::Water : QRCamp::Medicine));
	}
	if (Name == "Shelf")
	{
		const AQRFactionCamp* Theirs = E.Camp.Get();
		int32 Found = 0;
		if (Theirs && Theirs->Goods)
			for (const TObjectPtr<UQRItemInstance>& Entry : Theirs->Goods->Items)
			{
				const UQRItemInstance* Item = Entry.Get();
				if (Item && Item->IsValid() && Item->Definition && QRDirective::Match(Clause.Param, TCHAR_TO_UTF8(*Item->Definition->ItemId.ToString()))) Found += Item->Quantity;
			}
		return Found;
	}
	if (Name == "Headless")
	{
		const AQRFactionCamp* Raiders = E.Foe.IsValid() ? E.Foe.Get() : E.Camp.Get();
		return Raiders && (Raiders->HasFallen() || !Raiders->IsLeaderAlive()) ? 1 : 0;
	}
	if (Name == "PostDown")
	{
		for (TActorIterator<AQRCapitalOutpost> It(World); It; ++It)
			if (FVector::Dist2D(It->GetActorLocation(), S.Place) < 1000.0) return It->bIsDestroyed ? 1 : 0;
		return 0;
	}
	if (Name == "Garrison" || Name == "Studied" || Name == "Wake")
	{
		const AQRRemnantSite* Site = AQRRemnantSite::Nearest(World, S.Place);
		if (!Site) return 0;
		if (Name == "Garrison") return QRRemnant::Garrisoned(Site->GetHold()) ? 1 : 0;
		if (Name == "Wake") return int32(Site->GetWake());
		// Since this step began, not some time before.
		return Colony.Game && Site->LastStudyGameHour >= 0.0f && double(Site->LastStudyGameHour) >= Colony.Game->GetTotalGameHours() - S.StepHours ? 1 : 0;
	}
	// Healed, Finished: nobody asks for them yet.
	return -1;
}

bool QRMissionErrand::Holds(const QRMissionMeasure::FColony& Colony, const FQRErrand& E, const char* Clauses)
{
	if (!Clauses || !*Clauses) return true;
	const QRDirective::List Goal = QRDirective::ParseList(Clauses, " and ", false);
	if (!Goal.bValid) return false;
	for (int32 I = 0; I < Goal.Num; ++I)
	{
		const int32 Now = Read(Colony, E, Goal.Items[I]);
		if (Now < 0 || !QRDirective::Holds(Goal.Items[I].Compare, Now, Goal.Items[I].Value)) return false;
	}
	return true;
}

bool QRMissionErrand::Asks(const char* Goal, std::string_view Measure)
{
	const QRDirective::List All = QRDirective::ParseList(Goal ? Goal : "", " and ", true);
	for (int32 I = 0; I < All.Num; ++I) if (Measure == All.Items[I].Measure) return true;
	return false;
}

bool QRMissionErrand::ReadyToTell(const QRMissionMeasure::FColony& Colony, const FQRErrand& E, const char* Goal)
{
	const QRDirective::List All = QRDirective::ParseList(Goal ? Goal : "", " and ", true);
	const FQRErrandSaveData& S = E.Saved;
	if (!All.bValid || S.Best.Num() != All.Num || S.Start.Num() != All.Num) return false;
	for (int32 I = 0; I < All.Num; ++I)
	{
		if (std::string_view(All.Items[I].Measure) == "Back") continue;
		const int32 Now = All.Items[I].How == QRDirective::Mode::Held ? FMath::FloorToInt(S.Held) : Read(Colony, E, All.Items[I]);
		if (Now < 0 || !QRDirective::Met(All.Items[I], Now, FMath::Max(Now, S.Best[I]), S.Start[I])) return false;
	}
	return true;
}

void QRMissionErrand::ResetStep(FQRErrand& E)
{
	FQRErrandSaveData& S = E.Saved;
	S.StepHours = S.Held = S.Quiet = 0.0f;
	S.Used = S.Evenings = S.Beside = 0;
	S.LastEvening = -1;
	S.bBack = false;
	S.Asked.Reset();
	S.Best.Reset();
	S.Start.Reset();
	S.Spots.Reset();
}

QRMissionErrand::FProgress QRMissionErrand::Look(const QRMissionMeasure::FColony& Colony, const FQRErrand& E, const char* Goal)
{
	const QRDirective::List All = QRDirective::ParseList(Goal ? Goal : "", " and ", true);
	if (!All.bValid) return FProgress();
	if (E.Saved.Best.Num() != All.Num || E.Saved.Start.Num() != All.Num) return FProgress{ 0, 1, false };   // not read yet
	int32 Now[4] = {};
	for (int32 I = 0; I < All.Num; ++I)
		Now[I] = All.Items[I].How == QRDirective::Mode::Held ? FMath::FloorToInt(E.Saved.Held) : FMath::Max(0, Read(Colony, E, All.Items[I]));
	return QRMissionErrandParts::Sum(All, Now, E.Saved.Best, E.Saved.Start);
}

QRMissionErrand::FProgress QRMissionErrand::Advance(const QRMissionMeasure::FColony& Colony, FQRErrand& E, const char* Goal, float Hours, float Seconds)
{
	using QRDirective::Mode;
	const QRDirective::List All = QRDirective::ParseList(Goal ? Goal : "", " and ", true);
	if (!All.bValid) return FProgress();
	FQRErrandSaveData& S = E.Saved;

	// Time spent near without being heard. Whoever is heard starts again.
	for (int32 I = 0; I < All.Num; ++I)
	{
		if (std::string_view(All.Items[I].Measure) != "Quiet") continue;
		const double Cm = 100.0 * FCStringAnsi::Atoi(All.Items[I].Param);
		bool bWatched = false, bHeard = false;
		for (const AQRCharacter* Person : Players(Colony.World))
		{
			const double Away = FVector::Dist2D(Person->GetActorLocation(), S.Place);
			if (Away > Cm) continue;
			(double(QRNoise::MeterCm(Person)) >= Away ? bHeard : bWatched) = true;
		}
		if (bHeard) S.Quiet = 0.0f;
		else if (bWatched) S.Quiet += Seconds;
	}

	// A piece of work they finished while somebody stood by.
	if (const AQRNPCColonist* Who = Asks(Goal, "Beside") ? QRMissionErrandParts::Ours(E) : nullptr)
	{
		int32 Done = 0;
		for (const int32 Each : Who->Career.JobXP) Done += Each;
		double Away = 0.0;
		if (E.TasksSeen >= 0 && Done > E.TasksSeen && NearestPlayer(Colony.World, Who->GetActorLocation(), Away) && Away <= QRQuest::BesideM * 100.0) ++S.Beside;
		E.TasksSeen = Done;
	}

	int32 Now[4] = {};
	for (int32 I = 0; I < All.Num; ++I)
	{
		if (All.Items[I].How == Mode::Held) continue;
		Now[I] = Read(Colony, E, All.Items[I]);
		if (Now[I] < 0) return FProgress();
	}
	if (S.Best.Num() != All.Num || S.Start.Num() != All.Num)
	{
		QRMissionErrandParts::Fit(S.Best, All.Num);
		QRMissionErrandParts::Fit(S.Start, All.Num);
		for (int32 I = 0; I < All.Num; ++I)
		{
			S.Start[I] = Now[I];
			if (All.Items[I].How == Mode::Gain) S.Best[I] = Now[I];
		}
	}
	bool bHolds = true;
	int32 Clock = INDEX_NONE;
	for (int32 I = 0; I < All.Num; ++I)
	{
		if (All.Items[I].How == Mode::Held) { Clock = I; continue; }
		if (All.Items[I].How != Mode::Level) S.Best[I] = FMath::Max(S.Best[I], Now[I]);
		// They are told once the time is up, so that does not hold the clock.
		if (std::string_view(All.Items[I].Measure) == "Back") continue;
		bHolds = bHolds && QRDirective::Met(All.Items[I], Now[I], S.Best[I], S.Start[I]);
	}
	if (Clock != INDEX_NONE)
	{
		S.Held = QRDirective::HeldHours(S.Held, Hours, bHolds);
		S.Best[Clock] = Now[Clock] = FMath::FloorToInt(S.Held);
	}
	return QRMissionErrandParts::Sum(All, Now, S.Best, S.Start);
}
