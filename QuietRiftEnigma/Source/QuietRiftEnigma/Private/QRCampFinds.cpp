// People at far wrecks, people who hear of the camp, and how many the crew
// starts with when several play together. The numbers are in QRFindRules.h.
#include "QRCampLife.h"
#include "QRCampRules.h"
#include "QRCharacter.h"
#include "QRColonyActorIndex.h"
#include "QRColonyBoardComponent.h"
#include "QRColonyStateComponent.h"
#include "QRCraftingBench.h"
#include "QRCrashSiteActor.h"
#include "QRCreedRules.h"
#include "QRFindRules.h"
#include "QRGameMode.h"
#include "QRMissionQuests.h"
#include "QRNeighbourDirector.h"
#include "QRNPCBrainComponent.h"
#include "QRNPCColonist.h"
#include "QRPeople.h"
#include "QRSurvivalComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"

namespace QRFindWork
{
	constexpr double LookSeconds = 3.0, SitesSeconds = 30.0, UnseenCm = 6000.0;

	static double NearestPlayer(const UWorld* World, const FVector& At, AQRCharacter** Out = nullptr)
	{
		double Best = TNumericLimits<double>::Max();
		for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
		{
			AQRCharacter* Player = It->Get() ? Cast<AQRCharacter>(It->Get()->GetPawn()) : nullptr;
			const double Away = Player ? FVector::Dist2D(Player->GetActorLocation(), At) : Best;
			if (!Player || Away >= Best) continue;
			Best = Away;
			if (Out) *Out = Player;
		}
		return Best;
	}
	// What somebody from that part of the ship knows how to do.
	static EQRNPCRole CraftOf(FName Wreck, uint32 Seed)
	{
		const FString Name = Wreck.ToString();
		if (Name.Contains(TEXT("MedBay"))) return EQRNPCRole::Medic;
		if (Name.Contains(TEXT("Armory"))) return EQRNPCRole::Guard;
		if (Name.Contains(TEXT("Galley"))) return EQRNPCRole::Cook;
		if (Name.Contains(TEXT("Avionics"))) return EQRNPCRole::Researcher;
		if (Name.Contains(TEXT("Power")) || Name.Contains(TEXT("Engine"))) return EQRNPCRole::Engineer;
		return static_cast<EQRNPCRole>(QRCamp::JobOf(QRCamp::Kind::Scavengers, Seed));
	}
}

// ── Somebody at a wreck ──────────────────────────────────────────────

void UQRCampLife::FindHours()
{
	UWorld* World = GetWorld();
	const AQRGameMode* GM = Mode();
	const double Clock = World->GetTimeSeconds();
	if (Clock < NextFindLook || GM->IsWorldBuildActive()) return;
	NextFindLook = Clock + QRFindWork::LookSeconds;
	MostPlayers = FMath::Max(MostPlayers, World->GetNumPlayerControllers());
	FVector Home;
	if (GM->bCreativeMode || !GM->GetColonyAnchor(Home)) return;

	if (Clock >= NextSites)
	{
		NextSites = Clock + QRFindWork::SitesSeconds;
		Sites.Reset();
		if (FoundAt.Num() < QRFind::AtMost)
			for (TActorIterator<AQRCrashSiteActor> It(World); It; ++It)
				if (FVector::Dist2D(It->GetActorLocation(), GM->GetStartAnchor()) > QRFind::FarCm && QRFind::Somebody(GetTypeHash(It->GetWreckGuid()))
					&& !FoundAt.Contains(It->GetWreckGuid())) Sites.Add(*It);
	}
	for (int32 I = Sites.Num() - 1; I >= 0; --I)
	{
		const AQRCrashSiteActor* Site = Sites[I].Get();
		if (!Site || QRFindWork::NearestPlayer(World, Site->GetActorLocation()) > QRFind::ComesCm + Site->HullCm()) continue;
		if (FoundAt.Num() < QRFind::AtMost && PutSomebodyAt(*Site)) FoundAt.Add(Site->GetWreckGuid());
		Sites.RemoveAt(I);      // the next look at all of them tries again when there was no ground yet
	}

	for (AQRNPCColonist* Person : UQRColonyActorIndex::Colonists(this))
	{
		if (Person->IsColonistDead() || !Person->Brain) continue;
		const FVector At = Person->GetActorLocation();
		if (!Person->bRecruited)
		{
			AQRCharacter* Player = nullptr;
			if (FVector::Dist2D(At, Home) < QRFind::FarCm * 0.7 || Greeted.Contains(Person) || QRFindWork::NearestPlayer(World, At, &Player) > QRFind::SeenCm || !Player) continue;
			Greeted.Add(Person);
			Player->NotifyHUD(FText::FromString(TEXT("Somebody is standing by the wreck.")), EQRNote::Plain);
			continue;
		}
		// Walked home with somebody: this is where they live now.
		if (Person->IsLeaving() || Person->IsOnTrip() || Person->IsHunting() || FVector::Dist2D(Person->Brain->HomePosition, Home) < QRFind::FarCm * 0.7
			|| FVector::Dist2D(At, Home) > QRFind::HomeCm) continue;
		Person->Brain->ClearOrders();
		Person->Brain->HomePosition = Person->Brain->AssignedBed = At;
		Person->RefreshWorkPost();
		Tell(FString::Printf(TEXT("%s has reached the camp. They need a bed and a job."), *Person->DisplayName.ToString()));
		Deed(QRCreed::EDeed::TookIn);
	}
}

bool UQRCampLife::PutSomebodyAt(const AQRCrashSiteActor& Site)
{
	UWorld* World = GetWorld();
	const uint32 Seed = GetTypeHash(Site.GetWreckGuid());
	for (int32 Try = 0; Try < 10; ++Try)
	{
		const double Angle = FMath::DegreesToRadians(double(QRFind::Mix(Seed, 5u) % 360u) + 36.0 * Try);
		FVector At;
		if (!UQRNeighbourDirector::Ground(World, Site.GetActorLocation() + FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.0) * (Site.HullCm() + 350.0), At)) continue;
		At.Z += 95.0;
		if (World->OverlapBlockingTestByChannel(At, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeCapsule(45.f, 88.f))) continue;
		const FTransform Pose(FRotator(0.0f, float(FMath::RadiansToDegrees(Angle)), 0.0f), At);
		AQRNPCColonist* Person = World->SpawnActorDeferred<AQRNPCColonist>(AQRNPCColonist::StaticClass(), Pose, nullptr, nullptr,
			ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
		if (!Person) return false;
		Person->DisplayName = FText::FromString(UQRNeighbourDirector::FreshName(this, Seed));
		Person->bRecruited = false;
		Person->ColonistRole = QRFindWork::CraftOf(Site.ArchetypeId, Seed);
		Person->FinishSpawning(Pose);
		if (Person->Survival) Person->Survival->DrainHealth(Person->Survival->MaxHealth * (1.0f - QRFind::Health));
		UE_LOG(LogTemp, Log, TEXT("[QR Finds] somebody waits at %s"), *Site.GetSiteName().ToString());
		return true;
	}
	return false;
}

// ── Those who heard of the camp ──────────────────────────────────────

QRFind::FCamp UQRCampLife::HowItLooks() const
{
	const AQRGameMode* GM = Mode();
	QRFind::FCamp Out;
	Out.FoodDays = GM->GetColonyFoodDays();
	Out.WaterDays = WaterDays();
	Out.Morale = GM->ColonyState ? GM->ColonyState->ColonyMorale : 0.0f;
	for (const AQRNPCColonist* Person : Crew())
	{
		++Out.Heads;
		Out.bCook |= Person->ColonistRole == EQRNPCRole::Cook;
		Out.Guards += Person->ColonistRole == EQRNPCRole::Guard;
	}
	for (const AActor* Table : UQRColonyActorIndex::Benches(this))
		if (const AQRCraftingBench* Bench = Cast<AQRCraftingBench>(Table); Bench && Bench->HasOpenFire()) { Out.bFire = true; break; }
	if (const UQRColonyBoardComponent* Board = UQRColonyBoardComponent::Get(this))
		for (const FQRRaidReport& Raid : Board->Raids) Out.RaidsLately += GM->DayNumber - Raid.Day < 5;
	return Out;
}

void UQRCampLife::FindDay(int32 Days)
{
	const AQRGameMode* GM = Mode();
	if (GM->bCreativeMode) return;
	// Days can be skipped, also this one.
	if (GM->DayNumber >= 2 && GM->DayNumber - Days < 2) PartWays();
	UQRNeighbourDirector* Gate = UQRNeighbourDirector::Get(this);
	if (Gate && FMath::FRand() < QRFind::PerDay(HowItLooks()) * FMath::Min(Days, 2)) Gate->DrawnHere(QRFind::Together);
}

// The end of the first day: a big group of players begins with fewer hands.
void UQRCampLife::PartWays()
{
	const int32 Keep = QRFind::Starters(MostPlayers);
	const UQRMissionQuests* Quests = UQRMissionQuests::Get(this);
	TArray<AQRNPCColonist*> Strangers;
	int32 All = 0;
	for (AQRNPCColonist* Person : UQRColonyActorIndex::Colonists(this))
	{
		if (Person->IsColonistDead() || Person->Career.bVeteran) continue;
		++All;
		if (!Person->bRecruited && !Person->bNeedMet && Person->Rapport <= 20.0f && !(Quests && Quests->Concerns(Person->DisplayName.ToString()))
			&& QRFindWork::NearestPlayer(GetWorld(), Person->GetActorLocation()) > QRFindWork::UnseenCm) Strangers.Add(Person);
	}
	int32 Gone = 0;
	for (AQRNPCColonist* Person : Strangers)
	{
		if (All - Gone <= Keep) break;
		Person->Destroy();
		++Gone;
	}
	if (Gone > 0) Tell(Gone > 1 ? FString::Printf(TEXT("%d of the survivors you hadn't talked to left in the night."), Gone) :
		FString(TEXT("One of the survivors you hadn't talked to left in the night.")));
}

FQRCampLine UQRCampLife::FindsLine() const
{
	FQRCampLine Out;
	const QRFind::FCamp Camp = HowItLooks();
	if (Camp.Heads >= QRFind::Full) return Out;
	Out.Head = TEXT("NEWCOMERS");
	const uint32 Lacks = QRFind::Lacks(Camp);
	TArray<FString> Missing;
	for (const QRFind::FNeed& One : QRFind::Needs)
		if (Lacks & One.Bit) Missing.Add(QRPeople::Wide(One.Name));
	Out.Text = QRFind::PerDay(Camp) > 0.0f ? TEXT("Strangers may turn up here by themselves") : TEXT("No strangers turn up here yet");
	if (!Missing.IsEmpty()) Out.Text += TEXT("    /    Missing: ") + FString::Join(Missing, TEXT(", "));
	return Out;
}
