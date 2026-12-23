#include "QRMissionQuests.h"
#include "QRArrowEffects.h"
#include "QRCampEnvoy.h"
#include "QRCampRules.h"
#include "QRCampSimComponent.h"
#include "QRCapitalOutpost.h"
#include "QRCharacter.h"
#include "QRColonyActorIndex.h"
#include "QRColonyBoardComponent.h"
#include "QRContractRules.h"
#include "QRCrashSiteActor.h"
#include "QRDefenceDirector.h"
#include "QRDepotActor.h"
#include "QRDirectiveRules.h"
#include "QRFactionCamp.h"
#include "QRFoodLore.h"
#include "QRFoodRules.h"
#include "QRGameMode.h"
#include "QRInventoryComponent.h"
#include "QRItemCatalog.h"
#include "QRItemDefinition.h"
#include "QRItemInstance.h"
#include "QRMapRules.h"
#include "QRMissionErrand.h"
#include "QRMissionPlaces.h"
#include "QRMissionStranger.h"
#include "QRMissionTaskRules.h"
#include "QRNPCActor.h"
#include "QRNPCColonist.h"
#include "QRRaidPartyAI.h"
#include "QRRemnantRules.h"
#include "QRRemnantSite.h"
#include "QRSaveSnapshotLibrary.h"
#include "QRSurvivalComponent.h"
#include "QRWorldGenSubsystem.h"
#include "QRWorldItem.h"
#include "Engine/World.h"
#include "EngineUtils.h"

// The contracts of the other camps: when one is due, what they pay with, and
// what is agreed with them for good. What each one says stands in
// QRContractRules.h. Its life, from the talk at the gate to the last word, is
// that of a side quest (QRMissionQuests.cpp).
namespace QRContractCamps
{
	struct FNear
	{
		AQRFactionCamp* Camp = nullptr;
		double Cm = 0.0;
	};

	// Standing camps that pass, nearest first.
	template <typename TestFn>
	static TArray<FNear> Camps(const UWorld* World, const FVector& From, TestFn&& Test)
	{
		TArray<FNear> Out;
		for (TActorIterator<AQRFactionCamp> It(World); It; ++It)
			if (It->Sim && !It->HasFallen() && !It->IsOurOwn() && Test(**It)) Out.Add(FNear{ *It, FVector::Dist2D(It->GetActorLocation(), From) });
		Out.Sort([](const FNear& A, const FNear& B) { return A.Cm < B.Cm; });
		return Out;
	}

	static AQRFactionCamp* Raiders(const UWorld* World, const FVector& From, double MaxM, float Heat = QRContract::FoeHeat)
	{
		const TArray<FNear> All = Camps(World, From, [Heat](const AQRFactionCamp& Camp)
			{ return Camp.Kind() == QRCamp::Kind::Splinter && Camp.Sim->State.Hostility >= Heat && Camp.Sim->State.Population > QRCamp::FallenAt; });
		return !All.IsEmpty() && All[0].Cm <= MaxM * 100.0 ? All[0].Camp : nullptr;
	}

	static AQRCapitalOutpost* Post(const UWorld* World, int32 Tier, const FVector& From)
	{
		AQRCapitalOutpost* Best = nullptr;
		double Nearest = 0.0;
		for (TActorIterator<AQRCapitalOutpost> It(World); It; ++It)
		{
			const double Cm = FVector::Dist2D(It->GetActorLocation(), From);
			if (It->Tier() != Tier || It->bIsDestroyed || It->bEmpty || (Best && Cm >= Nearest)) continue;
			Best = *It;
			Nearest = Cm;
		}
		return Best;
	}

	template <typename TestFn>
	static AQRRemnantSite* Site(const UWorld* World, const FVector& From, double MaxM, TestFn&& Test)
	{
		TArray<AQRRemnantSite*> All;
		AQRRemnantSite::All(World, All);
		AQRRemnantSite* Best = nullptr;
		double Nearest = MaxM * 100.0;
		for (AQRRemnantSite* Each : All)
		{
			const double Cm = Each ? FVector::Dist2D(Each->GetActorLocation(), From) : 0.0;
			if (!Each || Cm > Nearest || Each->GetWake() == QRRemnant::EWake::Dead || Each->GetHold() == QRRemnant::EHold::Burned || !Test(*Each)) continue;
			Best = Each;
			Nearest = Cm;
		}
		return Best;
	}

	// The site a contract speaks of: by its name, for the contract itself may
	// take place round a camp. Then the nearest one.
	static AQRRemnantSite* SiteOf(const UWorld* World, const FQRErrandSaveData& S)
	{
		TArray<AQRRemnantSite*> All;
		AQRRemnantSite::All(World, All);
		AQRRemnantSite* Best = nullptr;
		double Nearest = 0.0;
		for (AQRRemnantSite* Each : All)
		{
			const double Cm = Each ? FVector::Dist2D(Each->GetActorLocation(), S.Place) : 0.0;
			if (!Each || QRMissionErrand::The(Each->GetSiteName()) != S.PlaceName || (Best && Cm >= Nearest)) continue;
			Best = Each;
			Nearest = Cm;
		}
		return Best ? Best : AQRRemnantSite::Nearest(World, S.Place);
	}

	// Between two camps, at the height of the ground there: a ridge may lie
	// between them, and a place is only looked for near the height one asks at.
	static FVector HalfWay(const UWorld* World, const FVector& A, const FVector& B)
	{
		FVector Middle = (A + B) * 0.5, On;
		for (int32 Try = 0; Try < 8; ++Try)
			if (QRMissionErrand::Ground(World, Middle + FRotator(0.0f, 45.0f * Try, 0.0f).Vector() * (1500.0 * Try), On)) { Middle.Z = On.Z; break; }
		return Middle;
	}

	// At the head of a sentence.
	static FString Named(const AQRFactionCamp& Camp)
	{
		FString Out = Camp.DisplayName.ToString();
		if (!Out.IsEmpty()) Out[0] = FChar::ToUpper(Out[0]);
		return Out;
	}

	// What lies loose round a wreck. A loaded world has laid it down again
	// without saying whose it was: then the place decides. The wreck strews its
	// goods up to ten metres round the hull (AQRCrashSiteActor::PopulateLoot).
	static TArray<AQRWorldItem*> LooseAt(const UWorld* World, const AActor* Wreck)
	{
		TArray<AQRWorldItem*> Out;
		if (!Wreck) return Out;
		const FBox Round = Wreck->GetComponentsBoundingBox().ExpandBy(1000.0);
		for (TActorIterator<AQRWorldItem> It(World); It; ++It)
		{
			if (It->Quantity <= 0) continue;
			const AActor* From = It->GetOwner();
			if (From == Wreck || (!From && Round.IsValid && Round.IsInsideOrOn(It->GetActorLocation()))) Out.Add(*It);
		}
		return Out;
	}

	// A wild food that lies in our stores or packs and that nobody has tested.
	static FName Untested(const UWorld* World)
	{
		const UQRColonyBoardComponent* Board = UQRColonyBoardComponent::Get(World);
		TMap<FName, int32> Found;
		const auto Count = [&](const UQRInventoryComponent* From)
		{
			if (!From || !Board) return;
			for (const TObjectPtr<UQRItemInstance>& Entry : From->Items)
			{
				const UQRItemInstance* Item = Entry.Get();
				if (!Item || !Item->IsValid() || Item->Definition->Category != EQRItemCategory::Food) continue;
				const FName Food = Item->Definition->ItemId;
				const FTCHARToUTF8 Key(*Food.ToString());
				if (QRFood::OriginOf(std::string_view(Key.Get(), size_t(Key.Length()))) != QRFood::EOrigin::Alien) continue;
				const FQRFoodNote* Note = Board->Foods.FindByPredicate([Food](const FQRFoodNote& Each) { return Each.Food == Food; });
				if (!Note || Note->Known < uint8(QRFood::EKnown::Tested)) Found.FindOrAdd(Food) += Item->Quantity;
			}
		};
		for (const AQRDepotActor* Store : UQRColonyActorIndex::Depots(World)) Count(Store ? Store->Storage.Get() : nullptr);
		for (const AQRCharacter* Person : QRMissionErrand::Players(World)) Count(Person->Inventory);
		FName Most;
		for (const TPair<FName, int32>& Each : Found)
			if (Most.IsNone() || Each.Value > Found[Most]) Most = Each.Key;
		return Most;
	}

	static FString ItemName(FName Id) { return FQRItemCatalog::DisplayNameOf(Id).ToString(); }

	// "Bandage x 2, Splint x 1 and Scalpel x 1"
	static FString ListOf(const TMap<FName, int32>& Goods)
	{
		TArray<FString> Words;
		for (const TPair<FName, int32>& Each : Goods)
		{
			// A long list says the first few.
			if (Words.Num() == 6) { Words.Add(TEXT("some more")); break; }
			Words.Add(FString::Printf(TEXT("%s x %d"), *ItemName(Each.Key), Each.Value));
		}
		return QRMissionPlaces::Joined(Words);
	}

	// A pack nobody wears, to carry a pile from one place to another.
	static UQRInventoryComponent* Sack(AActor& Bearer)
	{
		UQRInventoryComponent* Out = NewObject<UQRInventoryComponent>(&Bearer);
		Out->MaxSlots = Out->BaseSlots = 40;
		Out->InventoryGridW = Out->InventoryGridH = 24;
		Out->MaxCarryWeightKg = Out->BaseCarryWeightKg = 1000.0f;
		Out->MaxVolumeLiters = Out->BaseVolumeLiters = 10000.0f;
		Out->PrimaryComponentTick.bCanEverTick = false;
		Out->RegisterComponent();
		return Out;
	}

	static bool KindNamed(std::string_view Word, QRCamp::Kind& Out)
	{
		struct FKind { std::string_view Name; QRCamp::Kind Kind; };
		static constexpr FKind All[] = {
			{ "Commonwealth", QRCamp::Kind::Commonwealth }, { "Science", QRCamp::Kind::Science }, { "Engineers", QRCamp::Kind::Engineers },
			{ "Scavengers", QRCamp::Kind::Scavengers }, { "Splinter", QRCamp::Kind::Splinter }, { "Concordat", QRCamp::Kind::Concordat } };
		for (const FKind& Each : All) if (Each.Name == Word) { Out = Each.Kind; return true; }
		return false;
	}
}

// ── When one is due ──────────────────────────────────────────

int32 UQRMissionQuests::CountContracts() const
{
	int32 Num = 0;
	for (const TSharedPtr<FQRErrand>& Each : Open)
		Num += Each && !Each->bOver && QRContract::Find(TCHAR_TO_UTF8(*Each->Saved.Id.ToString())) >= 0;
	return Num;
}

void UQRMissionQuests::SeekContract()
{
	const AQRGameMode* Mode = Game();
	QRMissionMeasure::FColony Colony;
	if (!Mode || !QRMissionMeasure::FromCamp(this, Colony)) return;
	const double Now = Mode->GetTotalGameHours();
	if (!QRContract::MayBegin(CountContracts(), Now, float(FMath::Min(Now - Kept.LastContractHour, 10000.0)))) return;

	// What nobody has asked us yet comes first, then by chance.
	struct FCandidate { int32 Row; int32 Rank; };
	TArray<FCandidate> List;
	for (int32 I = 0; I < QRContract::Count; ++I)
	{
		const QRQuest::Quest& Quest = QRContract::Table[I].Rule;
		const FName Id(ANSI_TO_TCHAR(Quest.Id));
		if (!QRQuest::Ready(Quest) || Open.ContainsByPredicate([Id](const TSharedPtr<FQRErrand>& Each) { return Each && Each->Saved.Id == Id; })) continue;
		const FQRErrandPastSaveData* Was = PastOf(Id);
		const int32 Times = Was ? Was->Times : 0;
		if (!QRQuest::Rested(Quest, Times, Was ? float(Now - Was->EndedHour) : 0.0f)) continue;
		List.Add(FCandidate{ I, Times * 100 + FMath::RandRange(0, 99) });
	}
	List.Sort([](const FCandidate& A, const FCandidate& B) { return A.Rank < B.Rank; });
	for (const FCandidate& Each : List)
	{
		const QRContract::Case& Case = QRContract::Table[Each.Row];
		if (*Case.Rule.Needs && !QRMissionMeasure::Holds(Colony, Case.Rule.Needs)) continue;
		const TSharedRef<FQRErrand> Mine = MakeShared<FQRErrand>();
		if (!StageContract(Case, *Mine)) continue;
		Begin(Mine);
		return;
	}
}

bool UQRMissionQuests::StageContract(const QRContract::Case& Case, FQRErrand& E)
{
	using namespace QRContractCamps;
	using QRCamp::Kind;
	using QRMissionPlaces::OpenGround;
	UWorld* World = GetWorld();
	const AQRGameMode* Mode = Game();
	FVector Home;
	if (!World || !Mode || !Mode->GetColonyAnchor(Home)) return false;
	const QRQuest::Quest& Quest = Case.Rule;
	const std::string_view Id(Quest.Id);
	FQRErrandSaveData& S = E.Saved;
	S.Id = FName(ANSI_TO_TCHAR(Quest.Id));
	const double Now = Mode->GetTotalGameHours();
	const UQRWorldGenSubsystem* Grid = World->GetSubsystem<UQRWorldGenSubsystem>();
	const double HalfM = Grid && Grid->WorldMapSizeKm > 0.0f ? Grid->WorldMapSizeKm * 500.0 : 8000.0;
	// qr.Quest FQ_001 takes the nearest camp of the right kind in whatever
	// state it is, so that every row can be tried out.
	const bool bAny = bForced;
	const double NearM = bAny ? HalfM * 4.0 : QRContract::NearCamp * HalfM;
	const float FoeHeat = bAny ? 0.0f : QRContract::FoeHeat;

	// One at a time with one camp, and some rest between two.
	const auto Free = [&](const AQRFactionCamp& Camp)
	{
		const FName Theirs = Camp.Sim->CampId;
		const double* Was = Kept.CampRests.Find(Theirs);
		return (bAny || !Was || QRContract::CampRested(float(Now - *Was)))
			&& !Open.ContainsByPredicate([Theirs](const TSharedPtr<FQRErrand>& Each) { return Each && !Each->bOver && Each->Saved.CampId == Theirs; });
	};
	// A word that was not kept: nobody of that kind signs anything again.
	bool bSigns = false;
	for (int32 I = 0; I < Quest.WayCount; ++I) bSigns |= QRQuest::Mentions(Quest.Ways[I].Effects, "Pact ");
	const auto Broke = [&](Kind Whose)
	{
		return Kept.Pacts.ContainsByPredicate([&](const FQRPactSaveData& Each)
		{
			const AQRFactionCamp* Theirs = Each.Kind == uint8(QRContract::Pact::Broken) ? QRMissionErrand::CampNamed(World, Each.CampId) : nullptr;
			return Theirs && Theirs->Kind() == Whose;
		});
	};
	// They know us, they do not hate us, and somebody stands at their gate.
	const auto Talks = [&](const AQRFactionCamp& Camp, Kind Want)
	{
		return Camp.Kind() == Want && (bAny || (Camp.HasMet() && Camp.Trust() >= QRContract::MinTrust)) && Free(Camp) && !(bSigns && Broke(Want));
	};
	const auto Wary = [&](const AQRFactionCamp& Camp)
	{
		return (bAny || Camp.Trust() < QRContract::FriendTrust) && (Talks(Camp, Kind::Science) || Talks(Camp, Kind::Commonwealth));
	};
	const auto With = [&](AQRFactionCamp* Camp) { E.Camp = Camp; S.CampId = Camp->Sim->CampId; return true; };
	const auto Against = [&](AQRFactionCamp* Foe) { E.Foe = Foe; S.FoeId = Foe ? Foe->Sim->CampId : NAME_None; return Foe != nullptr; };
	const auto DaysLeft = [](const AQRFactionCamp& Camp, int32 What) { return FMath::Max(1, FMath::CeilToInt(Camp.Sim->StoredDays(What))); };
	const auto At = [&](AActor* Thing, const FString& Name) { S.Place = Thing->GetActorLocation(); S.PlaceName = QRMissionErrand::The(Name); return true; };
	const auto Quiet = [](const AQRFactionCamp& Camp) { return Camp.Sim->GetMarchingRaidCount() == 0 && Camp.Sim->State.DeployedMilitary == 0; };
	const auto Stranger = [&]() { S.Subject = QRMissionPlaces::FreeName(World, Mode->ColonyState); return true; };
	const auto Speaker = [&](EQRNPCRole First)
	{
		AQRNPCColonist* Who = SomebodyElse(FString(), First);
		E.Teller = Who;
		S.Teller = Who ? Who->DisplayName.ToString() : FString();
		return Who != nullptr;
	};

	// ── The Commonwealth ─────────────────────────────────────────
	if (Id == "FQ_001")
	{
		for (const FNear& Each : Camps(World, Home, [&](const AQRFactionCamp& Camp) { return Talks(Camp, Kind::Commonwealth) && (bAny || Camp.Sim->StoredDays(QRCamp::Water) < QRContract::WaterLow); }))
		{
			if (!OpenGround(World, Each.Camp->GetActorLocation(), 120.0, 320.0, S.Place)) continue;
			S.Number = DaysLeft(*Each.Camp, QRCamp::Water);
			return With(Each.Camp);
		}
		return false;
	}
	if (Id == "FQ_002")
	{
		for (const FNear& Each : Camps(World, Home, [&](const AQRFactionCamp& Camp) { return Talks(Camp, Kind::Commonwealth); }))
		{
			for (TActorIterator<AQRFactionCamp> It(World); It; ++It)
			{
				AQRFactionCamp* Left = *It;
				// Our own leavers go nowhere but home: their camp has names, not numbers.
				if (Left == Each.Camp || !Left->Sim || Left->IsOurOwn() || Left->Kind() == Kind::Concordat || (bAny && Left->HasFallen())) continue;
				const QRCamp::Why Reason = bAny ? QRCamp::Why::Hunger : Left->WantsOut();
				if (Reason == QRCamp::Why::Count) continue;
				const FQRCampState& Theirs = Left->Sim->State;
				// How many LetGo can choose from. One alone is no group, and once it has
				// answered they are gone.
				const int32 Ready = Reason == QRCamp::Why::Hunger && Theirs.HungerLeft > 0 ? Theirs.HungerLeft : Theirs.Population - Theirs.DeployedMilitary;
				if (Ready < 2) continue;
				if (!OpenGround(World, Each.Camp->GetActorLocation(), 500.0, 900.0, S.Place)) continue;
				// They really go: from the one list to the other.
				S.Number = Left->LetGo(Reason, uint32(FMath::Rand()));
				if (S.Number < 2) continue;
				FQRCampState& Here = Each.Camp->Sim->State;
				Here.Population = QRContract::PeopleAfter(Here.Population, S.Number - 1, Here.DeployedMilitary, Each.Camp->Sim->PopulationCap);
				Against(Left);
				Stranger();
				return With(Each.Camp);
			}
		}
		return false;
	}
	if (Id == "FQ_003")
	{
		for (const FNear& Each : Camps(World, Home, [&](const AQRFactionCamp& Camp) { return Talks(Camp, Kind::Commonwealth) && !HasPact(Camp.Sim->CampId, uint8(QRContract::Pact::Bell)); }))
		{
			const FVector There = Each.Camp->GetActorLocation();
			if (!Against(Raiders(World, There, NearM, FoeHeat)) || !OpenGround(World, HalfWay(World, Home, There), 0.0, 160.0, S.Place)) continue;
			S.PlaceName = Each.Camp->DisplayName.ToString();
			return With(Each.Camp);
		}
		return false;
	}

	// ── The Concordat, and what stands for the capital ──────────────────
	if (Case.With == QRContract::Side::Concordat || Id == "FQ_024")
	{
		const TArray<FNear> All = Camps(World, Home, [&](const AQRFactionCamp& Camp) { return Camp.Kind() == Kind::Concordat && Free(Camp) && Quiet(Camp); });
		if (All.IsEmpty()) return false;
		AQRFactionCamp* Capital = All[0].Camp;
		// Without a working post nobody would know where we are.
		AQRCapitalOutpost* Post = QRContractCamps::Post(World, Id == "FQ_006" ? 1 : Id == "FQ_005" ? 2 : 0, Home);
		if (Id == "FQ_004")
		{
			S.Place = Capital->GetActorLocation();
			S.PlaceName = TEXT("the capital");
			Stranger();
			return With(Capital);
		}
		if (!Post) return false;
		if (Id == "FQ_005")
			return Against(Raiders(World, Home, HalfM * 4.0, FoeHeat)) && OpenGround(World, Home, 900.0, 1600.0, S.Place) && Stranger() && With(Capital);
		At(Post, ANSI_TO_TCHAR(QROutpost::Of(Post->Tier()).Name));
		if (Id == "FQ_006") return Stranger() && With(Capital);
		return (bAny || Capital->Sim->State.Hostility >= QRContract::MarchSoonHeat) && Speaker(EQRNPCRole::Researcher) && With(Capital);
	}

	// ── The Science Directorate ──────────────────────────────────
	if (Id == "FQ_007")
	{
		S.Item = Untested(World);
		if (S.Item.IsNone()) return false;
		for (const FNear& Each : Camps(World, Home, [&](const AQRFactionCamp& Camp) { return Talks(Camp, Kind::Science); }))
		{
			S.What = ItemName(S.Item);
			S.Number = QRContract::SamplePieces;
			At(Each.Camp, Each.Camp->Title());
			return With(Each.Camp);
		}
		return false;
	}
	if (Id == "FQ_008" || Id == "FQ_012")
	{
		const bool bLab = Id == "FQ_008";
		for (const FNear& Each : Camps(World, Home, [&](const AQRFactionCamp& Camp) { return Talks(Camp, bLab ? Kind::Science : Kind::Engineers); }))
		{
			// It has to be awake to give anything, or they have to be short of
			// medicine already: somebody there is ill.
			const bool bIll = bAny || (bLab && Each.Camp->Sim->StoredDays(QRCamp::Medicine) < QRCamp::ShortDays);
			AQRRemnantSite* From = Site(World, Each.Camp->GetActorLocation(), NearM, [bIll](const AQRRemnantSite& Place) { return bIll || Place.GetWake() != QRRemnant::EWake::Dormant; });
			if (!From || !OpenGround(World, Each.Camp->GetActorLocation(), 45.0, 130.0, S.Place)) continue;
			S.PlaceName = QRMissionErrand::The(From->GetSiteName());
			return With(Each.Camp);
		}
		return false;
	}
	if (Id == "FQ_009")
	{
		for (const FNear& Each : Camps(World, Home, [&](const AQRFactionCamp& Camp) { return Talks(Camp, Kind::Science) && !HasPact(Camp.Sim->CampId, uint8(QRContract::Pact::Treaty)); }))
			if (AQRRemnantSite* Seen = Site(World, Each.Camp->GetActorLocation(), NearM, [bAny](const AQRRemnantSite& Place) { return bAny || Place.GetVisited() > 0; }))
				return At(Seen, Seen->GetSiteName()) && With(Each.Camp);
		return false;
	}

	// ── The Engineer Compact ─────────────────────────────────────
	if (Id == "FQ_010")
	{
		for (const FNear& Each : Camps(World, Home, [&](const AQRFactionCamp& Camp) { return Talks(Camp, Kind::Engineers) && (bAny || Camp.Sim->StoredDays(QRCamp::Food) < QRContract::FoodLow); }))
		{
			if (!OpenGround(World, Each.Camp->GetActorLocation(), 400.0, 800.0, S.Place)) continue;
			S.Number = DaysLeft(*Each.Camp, QRCamp::Food);
			// Whoever would like those sacks, too. There need not be any.
			Against(Raiders(World, Each.Camp->GetActorLocation(), NearM, FoeHeat));
			Stranger();
			return With(Each.Camp);
		}
		return false;
	}
	if (Id == "FQ_011")
	{
		for (const FNear& Each : Camps(World, Home, [&](const AQRFactionCamp& Camp) { return Talks(Camp, Kind::Engineers); }))
		{
			const FVector Half = HalfWay(World, Home, Each.Camp->GetActorLocation());
			const bool bHave = Kept.Roads.ContainsByPredicate([&Half](const FVector& Road) { return FVector::Dist2D(Road, Half) < 40000.0; });
			if (Each.Cm < QRContract::ApartM * 100.0 || bHave || !OpenGround(World, Half, 0.0, 160.0, S.Place)) continue;
			S.PlaceName = Each.Camp->DisplayName.ToString();
			return With(Each.Camp);
		}
		return false;
	}

	// ── The Free Scavengers ──────────────────────────────────────
	if (Id == "FQ_013" || Id == "FQ_014")
	{
		const bool bNew = Id == "FQ_013";
		for (const FNear& Each : Camps(World, Home, [&](const AQRFactionCamp& Camp) { return Talks(Camp, Kind::Scavengers) && (bAny || bNew || Camp.Trust() >= QRContract::FriendTrust); }))
			for (const QRMissionPlaces::FPlace& Wreck : QRMissionPlaces::Places(World, Home, 150.0, QRContract::NearUs * HalfM, QRMissionPlaces::Wrecks))
			{
				if (QRMissionErrand::Known(World, Wreck.At) == bNew || Taken(S.Id, Wreck.At) || LooseAt(World, Wreck.Actor).Num() < (bNew ? 2 : 3)) continue;
				E.Thing = Wreck.Actor;
				S.Number = int32(Wreck.Kind);
				return At(Wreck.Actor, Wreck.Name) && With(Each.Camp);
			}
		return false;
	}
	if (Id == "FQ_015")
	{
		for (const FNear& Each : Camps(World, Home, [&](const AQRFactionCamp& Camp) { return Talks(Camp, Kind::Scavengers) && (bAny || Camp.Sim->StoredDays(QRCamp::Food) < QRCamp::EnoughDays); }))
			if (Against(Raiders(World, Each.Camp->GetActorLocation(), NearM, FoeHeat))) return With(Each.Camp);
		return false;
	}

	// ── A camp that is afraid ────────────────────────────────────
	if (Id == "FQ_016" || Id == "FQ_017")
	{
		QRMissionMeasure::FColony Colony;
		if (!QRMissionMeasure::FromCamp(this, Colony)) return false;
		const bool bSick = QRMissionMeasure::Holds(Colony, "Sick >= 1"), bTurned = QRMissionMeasure::Holds(Colony, "Beds:Mutated >= 1");
		const bool bFear = Id == "FQ_016";
		if (!bAny && !bSick && !(bFear ? bTurned : QRMissionMeasure::Holds(Colony, "Wounded >= 1"))) return false;
		for (const FNear& Each : Camps(World, Home, [&](const AQRFactionCamp& Camp) { return Wary(Camp) && (bAny || bFear || Camp.Sim->StoredDays(QRCamp::Medicine) >= QRCamp::ShortDays); }))
		{
			S.What = bSick && bTurned ? TEXT("sick people and turned plants") : bTurned ? TEXT("plants that have turned") : TEXT("sick people");
			At(Each.Camp, Each.Camp->Title());
			return With(Each.Camp);
		}
		return false;
	}
	if (Id == "FQ_018")
	{
		for (const FNear& Each : Camps(World, Home, [&](const AQRFactionCamp& Camp) { return Wary(Camp) && !HasPact(Camp.Sim->CampId, uint8(QRContract::Pact::Border)); }))
		{
			const double* Seen = NightVisits.Find(Each.Camp->Sim->CampId);
			if (bAny || (Seen && Now - *Seen <= QRContract::NightHours)) return At(Each.Camp, Each.Camp->Title()) && With(Each.Camp);
		}
		return false;
	}

	// ── The raiders ─────────────────────────────────────────
	if (Case.With == QRContract::Side::Splinter)
	{
		const auto Due = [&](const AQRFactionCamp& Camp)
		{
			const FQRCampState& Theirs = Camp.Sim->State;
			if (Camp.Kind() != Kind::Splinter || !Free(Camp) || !Quiet(Camp) || Theirs.Population <= QRCamp::FallenAt) return false;
			if (Id == "FQ_019") return bAny || Camp.Sim->StoredDays(QRCamp::Food) < QRContract::HungryRaiders;
			if (Id == "FQ_020") return bAny || Theirs.MilitaryStrength >= QRContract::FoeSoldiers && Theirs.Hostility >= QRContract::FoeReady;
			return Camp.IsLeaderAlive() && (bAny || Theirs.NextRaidSerial > QRContract::RaidsBefore);
		};
		const TArray<FNear> All = Camps(World, Home, Due);
		if (All.IsEmpty()) return false;
		if (Id == "FQ_019")
		{
			S.Place = All[0].Camp->GetActorLocation();
			return Stranger() && With(All[0].Camp);
		}
		if (Id == "FQ_020") return Speaker(EQRNPCRole::Hunter) && OpenGround(World, Home, 500.0, 900.0, S.Place) && With(All[0].Camp);
		return Speaker(EQRNPCRole::Guard) && With(All[0].Camp);
	}

	// ── The Remnant-touched ──────────────────────────────────────
	if (Id == "FQ_022" || Id == "FQ_023")
	{
		const bool bHeld = Id == "FQ_023";
		AQRRemnantSite* There = Site(World, Home, HalfM * 2.0, [bHeld](const AQRRemnantSite& Place) { return QRRemnant::Garrisoned(Place.GetHold()) == bHeld; });
		return There && At(There, There->GetSiteName()) && Stranger();
	}
	return false;
}

// ── Who and what it is about ───────────────────────────────────

AQRFactionCamp* UQRMissionQuests::RaidersOf(const FQRErrand& E) const
{
	if (AQRFactionCamp* Named = E.Foe.Get()) return Named->HasFallen() ? nullptr : Named;
	const QRContract::Case* Case = QRContract::CaseOf(TCHAR_TO_UTF8(*E.Saved.Id.ToString()));
	AQRFactionCamp* Camp = Case && QRContract::IsOwnFoe(Case->With) ? E.Camp.Get() : nullptr;
	return Camp && !Camp->HasFallen() ? Camp : nullptr;
}

AActor* UQRMissionQuests::AtTheGate(const FQRErrand& E) const
{
	const AQRFactionCamp* Camp = E.Camp.Get();
	if (Camp)
		for (TActorIterator<AQRCampEnvoy> It(GetWorld()); It; ++It)
			if (It->Camp.Get() == Camp && It->CanTalk()) return *It;
	return nullptr;
}

float UQRMissionQuests::LimitOf(const FQRErrand& E) const
{
	const QRQuest::Quest* Rule = RuleOf(E);
	const float Work = Rule ? QRQuest::LimitOf(*Rule) : 0.0f;
	const QRQuest::Way* Way = WayOf(E);
	const bool bTakes = Way && QRContract::TakesThere(*Way);
	if (!Rule || (!QRContract::Is(*Rule) && !bTakes)) return Work;
	const FQRErrandSaveData& S = E.Saved;
	const AQRGameMode* Mode = Game();
	FVector Home;
	// Right after a load nobody knows yet how far it is.
	if (!Mode || !Mode->GetColonyAnchor(Home)) return Work + QRContract::MostTravelHours;
	if (!QRContract::Is(*Rule))
		return Work + (E.Camp.IsValid() ? QRContract::TravelHours(FVector::Dist2D(QRTask::OutThere(*Rule) ? S.Place : Home, E.Camp->GetActorLocation()) / 100.0) : QRContract::MostTravelHours);
	const double ToCamp = Rule->Holder == QRQuest::Voice::Gate && E.Camp.IsValid() ? FVector::Dist2D(Home, E.Camp->GetActorLocation()) / 100.0 : 0.0;
	const double ToPlace = S.Place.IsZero() ? 0.0 : FVector::Dist2D(Home, S.Place) / 100.0;
	if (!Way) return Work + QRContract::TravelHours(*Rule->Goal ? ToPlace : ToCamp);   // one clock for both steps before the answer
	return QRContract::Travels(*Way) ? Work + QRContract::TravelHours(2.0 * FMath::Max(ToCamp, ToPlace)) : Work;
}

// ── What follows ──────────────────────────────────────────

bool UQRMissionQuests::DoDeal(FQRErrand& E, const QRQuest::Effect& Effect)
{
	using namespace QRContractCamps;
	UWorld* World = GetWorld();
	const AQRGameMode* Mode = Game();
	FQRErrandSaveData& S = E.Saved;
	const std::string_view Word = QRQuest::WordOf(Effect);
	const std::string_view Param(Effect.Param);
	const int32 N = Effect.Value;
	AQRFactionCamp* Camp = E.Camp.Get();
	if (Camp && (!Camp->Sim || Camp->HasFallen())) Camp = nullptr;
	AQRFactionCamp* Foe = RaidersOf(E);
	if (Foe && !Foe->Sim) Foe = nullptr;

	if (Word == "Pay") PayOut(E, Param, N);
	else if (Word == "Arms")
	{
		// The capital keeps no shelf: what it has over is what it would have
		// armed soldiers with.
		const int32 Rounds = Camp ? QRContract::RoundsFrom(Camp->Sim->State.Resources, Camp->Sim->ResourcesPerSoldier, N) : 0;
		static const FName Round(TEXT("AMO_RIFLE"));
		const UQRItemDefinition* Def = FQRSaveSnapshot::ResolveItemDefinition(Round);
		double Away = 0.0;
		const AActor* Bearer = E.Stranger.Get();
		AQRCharacter* To = Actor.IsValid() ? Actor.Get() : Bearer ? QRMissionErrand::NearestPlayer(World, Bearer->GetActorLocation(), Away) : nullptr;
		if (Rounds <= 0 || !Def || (!To && !Bearer)) { S.Purpose = TEXT("There was nothing over in the capital's stock, and they owe you for it."); if (Camp) Camp->ChangeTrust(QRContract::OwedTrust); return true; }
		Camp->Sim->State.Resources = FMath::Max(0.0f, Camp->Sim->State.Resources - QRContract::CostOf(Rounds, Camp->Sim->ResourcesPerSoldier));
		int32 Left = Rounds;
		const bool bHand = To && Away <= 3000.0;
		if (bHand && To->Inventory) To->Inventory->TryAddByDefinition(Def, Rounds, Left);
		if (Left > 0) UQRArrowEffects::DropOnGround(World, Round, Left, bHand || !Bearer ? To->GetActorLocation() + To->GetActorForwardVector() * 70.0 : Bearer->GetActorLocation() + FVector(90.0, 0.0, 0.0), bHand || !Bearer ? static_cast<const AActor*>(To) : Bearer);
		S.Purpose = FString::Printf(TEXT("They leave %s x %d%s."), *ItemName(Round), Rounds, Left > 0 ? (bHand ? TEXT(", what your pack will not hold lies at your feet") : TEXT(", they lie at the fence")) : TEXT(""));
	}
	else if (Word == "Folk")
	{
		if (!Camp) return true;
		FQRCampState& Theirs = Camp->Sim->State;
		Theirs.Population = QRContract::PeopleAfter(Theirs.Population, N, Theirs.DeployedMilitary, Camp->Sim->PopulationCap);
		Theirs.MilitaryStrength = FMath::Clamp(Theirs.MilitaryStrength, 0, FMath::Max(0, Theirs.Population - Theirs.DeployedMilitary));
	}
	else if (Word == "Raid") { if (Camp) Camp->Sim->ForceLaunchRaid(false); }
	else if (Word == "March") { if (Foe) Foe->Sim->ForceLaunchRaid(false); }
	else if (Word == "Heat") { if (Foe) Foe->Sim->ModifyHostility(float(N) * QRContract::HeatPerPoint); }
	else if (Word == "Hush")
	{
		// A raid starts some hours after the last one: this puts it back.
		if (Foe) Foe->Sim->State.HoursSinceLastRaid = FMath::Min(Foe->Sim->State.HoursSinceLastRaid, -float(N));
	}
	else if (Word == "Feed") { if (Foe) Foe->Sim->AddToStore(QRCamp::Food, float(N)); }
	else if (Word == "Blunt")
	{
		if (!Foe) return true;
		FQRCampState& Theirs = Foe->Sim->State;
		Theirs.MilitaryStrength = QRContract::SoldiersAfter(Theirs.MilitaryStrength, N, Theirs.Population, Theirs.DeployedMilitary);
	}
	else if (Word == "Headless") { if (Foe && Foe->IsLeaderAlive()) Foe->OnLeaderDied(); }
	else if (Word == "MarkFoe") { if (Foe) QRMissionErrand::Draw(World, QRMap::EMark::Camp, Foe->GetActorLocation(), Foe->Title()); }
	else if (Word == "Heard")
	{
		QRCamp::Kind Whose = QRCamp::Kind::Commonwealth;
		if (!KindNamed(Param, Whose)) return true;
		for (TActorIterator<AQRFactionCamp> It(World); It; ++It)
		{
			if (*It == Camp || It->Kind() != Whose || !It->Sim || It->HasFallen()) continue;
			// Who has never spoken with us has only heard a story.
			if (QRCamp::Talks(Whose)) { if (It->HasMet()) It->ChangeTrust(float(N)); }
			else It->Sim->ModifyHostility(-float(N) * QRContract::HeatPerPoint);
		}
	}
	else if (Word == "Pact")
	{
		const QRContract::Pact What = QRContract::PactOf(Param);
		if (!Camp || What == QRContract::Pact::None) return true;
		const FName Theirs = Camp->Sim->CampId;
		// A broken word takes everything else with it.
		Kept.Pacts.RemoveAll([&](const FQRPactSaveData& Each) { return Each.CampId == Theirs && (What == QRContract::Pact::Broken || Each.Kind == uint8(What)); });
		FQRPactSaveData& New = Kept.Pacts.AddDefaulted_GetRef();
		New.CampId = Theirs;
		New.Kind = uint8(What);
	}
	else if (Word == "Drill")
	{
		constexpr int32 Trade = int32(EQRNPCRole::Guard);
		for (AQRNPCColonist* Person : UQRColonyActorIndex::Colonists(World))
		{
			if (!QRMissionPlaces::Working(Person) || Person->ColonistRole != EQRNPCRole::Guard) continue;
			if (Person->Career.JobXP.Num() <= Trade) Person->Career.JobXP.SetNumZeroed(Trade + 1);
			Person->Career.JobXP[Trade] += N;
		}
	}
	else if (Word == "Service")
	{
		double Away = 0.0;
		AQRCharacter* By = Actor.IsValid() ? Actor.Get() : Camp ? QRMissionErrand::NearestPlayer(World, Camp->GetActorLocation(), Away) : nullptr;
		if (!By || !By->Inventory || Away > QRContract::PayCm) return true;
		for (const TObjectPtr<UQRItemInstance>& Entry : By->Inventory->Items)
		{
			UQRItemInstance* Item = Entry.Get();
			if (Item && Item->IsValid() && Item->Definition->MaxDurability > 0.0f) Item->Durability = FMath::Max(Item->Durability, Item->Definition->MaxDurability);
		}
		By->Inventory->OnInventoryChanged.Broadcast();
	}
	else if (Word == "Stir")
	{
		if (AQRRemnantSite* Near = SiteOf(World, S)) Near->Stir(QRRemnant::ECause::Itself, float(N));
	}
	else if (Word == "Settle")
	{
		AQRRemnantSite* Near = SiteOf(World, S);
		if (!Near) return true;
		switch (Near->GetWake())
		{
		case QRRemnant::EWake::Overclock: Near->SetWakeState(EQRRemnantWakeState::Active); break;
		case QRRemnant::EWake::Active:    Near->SetWakeState(EQRRemnantWakeState::Stirring); break;
		case QRRemnant::EWake::Warm:      Near->SetWakeState(EQRRemnantWakeState::Dormant); break;
		default: break;
		}
	}
	else if (Word == "Haul" || Word == "Crew") ShareWreck(E, N, Word == "Crew");
	else return false;
	return Mode != nullptr;
}

void UQRMissionQuests::PayOut(FQRErrand& E, std::string_view Ids, int32 Pieces)
{
	using namespace QRContractCamps;
	UWorld* World = GetWorld();
	AQRFactionCamp* Camp = E.Camp.Get();
	FQRErrandSaveData& S = E.Saved;
	double Away = 0.0;
	AQRCharacter* To = Actor.IsValid() ? Actor.Get() : Camp ? QRMissionErrand::NearestPlayer(World, Camp->GetActorLocation(), Away) : nullptr;
	if (Away > QRContract::PayCm) To = nullptr;
	TMap<FName, int32> Got;
	bool bOver = false;
	if (Camp && Camp->Goods && To && To->Inventory)
	{
		int32 Left = Pieces;
		// Not all of one kind while there is something else.
		for (int32 Pass = 0; Pass < 2; ++Pass)
		{
			const TArray<TObjectPtr<UQRItemInstance>> Shelf = Camp->Goods->Items;
			for (const TObjectPtr<UQRItemInstance>& Entry : Shelf)
			{
				UQRItemInstance* Item = Entry.Get();
				if (Left <= 0 || !Item || !Item->IsValid() || !Item->Definition) continue;
				const FName Id = Item->Definition->ItemId;
				const FTCHARToUTF8 Key(*Id.ToString());
				const std::string_view Name(Key.Get(), size_t(Key.Length()));
				if (!QRDirective::Match(Ids, Name)) continue;
				const int32 Each = QRContract::PieceOf(Name);
				const int32 Most = Pass == 0 ? (Pieces + 1) / 2 * Each - Got.FindRef(Id) : Left * Each;
				const int32 Count = FMath::Min3(Item->Quantity, Most, Left * Each);
				if (Count <= 0) continue;
				Left -= FMath::DivideAndRoundUp(Count, Each);
				const int32 Stays = Count - Camp->Goods->TransferStackTo(To->Inventory, Item, Count);
				if (Stays > 0)
				{
					AQRWorldItem* Drop = UQRArrowEffects::DropOnGround(World, Id, Stays, To->GetActorLocation() + To->GetActorForwardVector() * 70.0, To);
					if (!Drop) continue;
					Drop->CaptureInstanceState(Item);
					Camp->Goods->ConsumeInstance(Item, Stays);
					bOver = true;
				}
				Got.FindOrAdd(Id) += Count;
			}
		}
	}
	if (Got.IsEmpty())
	{
		S.Purpose = TEXT("Their shelf is bare today, and they owe you for it.");
		if (Camp) Camp->ChangeTrust(QRContract::OwedTrust);
		return;
	}
	S.Purpose = FString::Printf(TEXT("You get %s%s."), *ListOf(Got), bOver ? TEXT("; what your pack will not hold lies at your feet") : TEXT(""));
}

void UQRMissionQuests::ShareWreck(FQRErrand& E, int32 Percent, bool bOurs)
{
	using namespace QRContractCamps;
	UWorld* World = GetWorld();
	const AQRGameMode* Mode = Game();
	AQRFactionCamp* Camp = E.Camp.Get();
	FVector Home;
	if (!World || !Mode || !Camp || Camp->HasFallen() || !Mode->GetColonyAnchor(Home)) return;
	const TArray<AQRWorldItem*> Loose = LooseAt(World, E.Thing.Get());
	const TArray<AQRDepotActor*> Stores = AQRDepotActor::Within(World, Home, 8000.0f);
	UQRInventoryComponent* Pile = Sack(*Camp);
	TMap<FName, int32> Got;
	bool bOver = false;
	for (int32 I = 0; I < Loose.Num(); ++I)
	{
		AQRWorldItem* Each = Loose[I];
		const UQRItemDefinition* Def = FQRSaveSnapshot::ResolveItemDefinition(Each->ItemId);
		if (!Def) continue;
		const int32 First = QRContract::ShareOf(Each->Quantity, Percent, I);
		int32 Theirs = bOurs ? Each->Quantity - First : First;
		if (bOurs && First > 0)
		{
			int32 Left = First;
			for (int32 Try = 0; Try <= Stores.Num() && Left > 0; ++Try)
			{
				AQRDepotActor* Store = Try == 0 ? AQRDepotActor::StoreFor(Stores, Def, Home) : Stores[Try - 1];
				const int32 Now = Left;
				if (Store && Store->Storage && Store->TakesDeliveries()) Store->Storage->TryAddByDefinition(Def, Now, Left);
			}
			if (Left > 0) bOver |= UQRArrowEffects::DropOnGround(World, Each->ItemId, Left, (Stores.IsEmpty() ? Home : Stores[0]->GetActorLocation()) + FVector(220.0, 40.0 * I, 0.0)) != nullptr;
			Got.FindOrAdd(Each->ItemId) += First;
		}
		int32 Unmoved = Theirs;
		if (Theirs > 0) Pile->TryAddByDefinition(Def, Theirs, Unmoved);
		const int32 Rest = Each->Quantity - (bOurs ? First : 0) - (Theirs - Unmoved);
		if (Rest > 0) Each->Quantity = Rest;
		else Each->Destroy();
	}
	Camp->TakeIn(*Pile);
	Pile->DestroyComponent();
	if (bOurs) E.Saved.Purpose = Got.IsEmpty() ? FString(TEXT("Somebody else had been there first. There was nothing left to share."))
		: FString::Printf(TEXT("In your stores: %s%s."), *ListOf(Got), bOver ? TEXT("; what did not fit lies beside them") : TEXT(""));
}

// ── What is agreed ────────────────────────────────────────

bool UQRMissionQuests::HasPact(FName CampId, uint8 Kind) const
{
	return Kept.Pacts.ContainsByPredicate([&](const FQRPactSaveData& Each) { return Each.CampId == CampId && Each.Kind == Kind; });
}

void UQRMissionQuests::KeepPacts()
{
	UWorld* World = GetWorld();
	const AQRGameMode* Mode = Game();
	FVector Home;
	if (!World || !Mode || !Mode->GetColonyAnchor(Home)) return;
	const double Now = Mode->GetTotalGameHours();
	const bool bDark = QRContract::IsDark(Mode->GetDayProgress());
	if (bDark)
		for (TActorIterator<AQRFactionCamp> It(World); It; ++It)
		{
			double Away = 0.0;
			if (!It->Sim || It->HasFallen() || !QRCamp::Talks(It->Kind())) continue;
			if (QRMissionErrand::NearestPlayer(World, It->GetActorLocation(), Away) && Away <= QRContract::NightCm) NightVisits.Add(It->Sim->CampId, Now);
		}
	for (int32 I = Kept.Pacts.Num() - 1; I >= 0; --I)
	{
		FQRPactSaveData& Each = Kept.Pacts[I];
		const QRContract::Pact What = QRContract::Pact(Each.Kind);
		AQRFactionCamp* Camp = QRMissionErrand::CampNamed(World, Each.CampId);
		if (!Camp || What == QRContract::Pact::Broken) continue;
		if (Camp->HasFallen()) { Kept.Pacts.RemoveAt(I); continue; }
		if (Camp->Trust() < QRContract::MinTrust)
		{
			Tell(FString::Printf(TEXT("%s does not hold to what was agreed with you any more. You know why."), *QRContractCamps::Named(*Camp)));
			Kept.Pacts.RemoveAt(I);
			continue;
		}
		const bool bRested = Now - Each.LastHour >= double(What == QRContract::Pact::Bell ? QRContract::BellHours : QRContract::BorderRestHours);
		if (What == QRContract::Pact::Treaty) Camp->NoteContact();   // somebody goes to and fro, so nobody forgets
		else if (What == QRContract::Pact::Bell)
		{
			const UQRDefenceDirector* Defence = bRested ? UQRDefenceDirector::Get(World) : nullptr;
			if (!Defence || !Defence->UnderAttack()) continue;
			int32 Hit = 0;
			for (TActorIterator<AQRNPCActor> It(World); It && Hit < QRContract::BellWounds; ++It)
			{
				const UQRRaidPartyAI* Will = It->FindComponentByClass<UQRRaidPartyAI>();
				if (!Will || !Will->IsRaiding() || Will->SourceCamp.Get() == Camp || !It->Survival || It->Survival->bIsDead || FVector::Dist2D(It->GetActorLocation(), Home) > QRContract::BellCm) continue;
				It->Survival->DrainHealth(It->Survival->Health * QRContract::BellHarm);
				++Hit;
			}
			if (Hit == 0) continue;
			Each.LastHour = Now;
			Tell(FString::Printf(TEXT("The bell at %s has answered. %s"), *Camp->DisplayName.ToString(),
				Hit > 1 ? TEXT("Two of the raiders come limping.") : TEXT("One of the raiders comes limping.")));
		}
		else if (What == QRContract::Pact::Border)
		{
			// They stay on their side, and see to it that we do.
			Camp->Sim->State.HoursSinceLastRaid = FMath::Min(Camp->Sim->State.HoursSinceLastRaid, 0.0f);
			double Away = 0.0;
			if (!bDark || !bRested || !QRMissionErrand::NearestPlayer(World, Camp->GetActorLocation(), Away) || Away > QRContract::BorderCm) continue;
			Each.LastHour = Now;
			Camp->ChangeTrust(QRContract::BorderTrust);
			Tell(FString::Printf(TEXT("Somebody at %s shouts: \"The lights are there for a reason!\" They write down that you came past them after dark."), *Camp->DisplayName.ToString()));
		}
	}
}

FString UQRMissionQuests::DescribeContracts()
{
	const AQRGameMode* Mode = Game();
	QRMissionMeasure::FColony Colony;
	if (!Mode || !QRMissionMeasure::FromCamp(this, Colony)) return TEXT("There is no camp yet.");
	const double Now = Mode->GetTotalGameHours();
	FString Out = FString::Printf(TEXT("%d of %d open, the last one began %.1f hours ago, %d agreements"), CountContracts(), QRContract::MaxOpen, Now - Kept.LastContractHour, Kept.Pacts.Num());
	for (const QRContract::Case& Case : QRContract::Table)
	{
		const FName Id(ANSI_TO_TCHAR(Case.Rule.Id));
		const TSharedPtr<FQRErrand>* Mine = Open.FindByPredicate([Id](const TSharedPtr<FQRErrand>& Each) { return Each && Each->Saved.Id == Id; });
		const FQRErrandPastSaveData* Was = PastOf(Id);
		FString State;
		if (Mine) State = FString::Printf(TEXT("OPEN  %s"), *LineOf(**Mine));
		else if (!QRQuest::Ready(Case.Rule)) State = TEXT("left out");
		else if (!QRQuest::Rested(Case.Rule, Was ? Was->Times : 0, Was ? float(Now - Was->EndedHour) : 0.0f)) State = TEXT("resting");
		else if (*Case.Rule.Needs && !QRMissionMeasure::Holds(Colony, Case.Rule.Needs)) State = FString::Printf(TEXT("waits for: %s"), UTF8_TO_TCHAR(Case.Rule.Needs));
		else State = TEXT("waits for its reason or its camp");
		Out += FString::Printf(TEXT("\n%s \"%s\" x%d  %s"), *Id.ToString(), UTF8_TO_TCHAR(Case.Rule.Name), Was ? Was->Times : 0, *State);
	}
	for (const FQRPactSaveData& Each : Kept.Pacts)
	{
		const AQRFactionCamp* Camp = QRMissionErrand::CampNamed(GetWorld(), Each.CampId);
		Out += FString::Printf(TEXT("\nagreed with %s: %s"), Camp ? *Camp->DisplayName.ToString() : *Each.CampId.ToString(), ANSI_TO_TCHAR(QRContract::PactNames[FMath::Clamp(int32(Each.Kind), 0, 4)].data()));
	}
	return Out;
}
