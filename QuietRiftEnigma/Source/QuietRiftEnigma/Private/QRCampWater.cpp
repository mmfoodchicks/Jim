// Water for the colony. Dew and rain run into the catchers, a porter brings two
// buckets from the creek, the cook boils them, and at the turn of the day
// everybody drinks. The numbers are in QRWellRules.h.
#include "QRCampLife.h"
#include "QRColonyStateComponent.h"
#include "QRCraftingComponent.h"
#include "QRDepotActor.h"
#include "QRColonyActorIndex.h"
#include "QRGameMode.h"
#include "QRInventoryComponent.h"
#include "QRNPCBrainComponent.h"
#include "QRNPCColonist.h"
#include "QRPeople.h"
#include "QRSicknessRules.h"
#include "QRSky.h"
#include "QRSurvivalComponent.h"
#include "QRWaterSource.h"
#include "QRWellRules.h"
#include "Engine/World.h"
#include "EngineUtils.h"

namespace QRWellWork
{
	constexpr double ThereCm = 260.0;
	constexpr double RestSeconds = 20.0;      // between a failed trip and the next try

	static bool Fetches(const AQRNPCColonist& Person)
	{
		return Person.CanWorkJob() && !Person.IsOnTrip() && !Person.IsHunting() && Person.Brain
			&& Person.Brain->State == EQRNPCBrainState::Work;
	}
}

double UQRCampLife::CleanLitres() const
{
	double Sum = 0.0;
	for (const TWeakObjectPtr<AQRCampPiece>& One : Known) if (const AQRCampPiece* Piece = One.Get()) Sum += Piece->GetClean();
	return Sum;
}

double UQRCampLife::RawLitres() const
{
	double Sum = 0.0;
	for (const TWeakObjectPtr<AQRCampPiece>& One : Known) if (const AQRCampPiece* Piece = One.Get()) Sum += Piece->GetRaw();
	return Sum;
}

double UQRCampLife::WaterDays() const { return QRWell::DaysOf(CleanLitres() + Tank, Crew().Num()); }
bool UQRCampLife::IsThirsty() const { return QRWell::Thirsty(DryDays); }
float UQRCampLife::ThirstPace() const { return float(QRWell::Pace(DryDays)); }

// ── The creek ────────────────────────────────────────────────────────

// The nearest dry spot beside fresh water. A creek is one long piece that asks
// its own bed; a pool is as wide as its mesh.
bool UQRCampLife::FindShoreNear(const FVector& From, FVector& Out) const
{
	double Best = FMath::Square(QRWell::PoolCm);
	bool bAny = false;
	for (TActorIterator<AQRWaterSource> It(GetWorld()); It; ++It)
	{
		if (It->bBrine) continue;
		if (const AQRWaterSource_Runoff* Creek = Cast<AQRWaterSource_Runoff>(*It))
		{
			for (double Far = 300.0; Far * Far < Best; Far += 400.0)
			{
				bool bWet = false;
				for (int32 Turn = 0; Turn < 24 && !bWet; ++Turn)
				{
					const double Angle = Turn * UE_DOUBLE_TWO_PI / 24.0;
					FVector At = From + FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.0) * Far;
					// The bed lies lower than the camp: ask at the height of the ground there.
					FHitResult Hit;
					if (!GetWorld()->LineTraceSingleByObjectType(Hit, At + FVector(0, 0, 3000), At - FVector(0, 0, 4000),
						FCollisionObjectQueryParams(ECC_WorldStatic))) continue;
					At = Hit.ImpactPoint;
					if (!Creek->WithinReach(At + FVector(0, 0, 60), 200.0)) continue;
					bWet = bAny = true;
					Out = At;
					Best = Far * Far;
				}
				if (bWet) break;
			}
			continue;
		}
		const FBox Pool = It->GetComponentsBoundingBox(true);
		const double Away = Pool.ComputeSquaredDistanceToPoint(From);
		if (Away >= Best) continue;
		Best = Away;
		bAny = true;
		Out = Pool.GetClosestPointTo(From);
		// The mesh's box has its own height: the feet go on the ground beside it.
		FHitResult Floor;
		if (GetWorld()->LineTraceSingleByObjectType(Floor, Out + FVector(0, 0, 1500), Out - FVector(0, 0, 3000),
			FCollisionObjectQueryParams(ECC_WorldStatic))) Out = Floor.ImpactPoint;
	}
	return bAny;
}

// Pools far from every player are not loaded, so one that was seen once is
// remembered: it does not go away. Each cask has its own way to the water.
const FVector* UQRCampLife::ShoreFor(const FVector& Cask) const
{
	const FVector* Best = nullptr;
	double Least = FMath::Square(QRWell::PoolCm);
	for (const FVector& One : Shores)
	{
		const double Away = FVector::DistSquared2D(One, Cask);
		if (Away >= Least) continue;
		Least = Away;
		Best = &One;
	}
	return Best;
}

void UQRCampLife::LookForShore()
{
	const double Clock = GetWorld()->GetTimeSeconds();
	if (Clock < NextShoreLook) return;
	NextShoreLook = Clock + (Shores.IsEmpty() ? 20.0 : 60.0);
	TArray<FVector> From;
	for (const AQRCampPiece* Cask : Things(EQRCampThing::Cask)) From.Add(Cask->GetActorLocation());
	if (From.IsEmpty())
		for (const AQRDepotActor* Depot : UQRColonyActorIndex::Depots(this)) { From.Add(Depot->GetActorLocation()); break; }
	if (From.IsEmpty()) return;
	// The camp moved away from one it knew.
	Shores.RemoveAll([&From](const FVector& One)
	{
		return !From.ContainsByPredicate([&One](const FVector& Camp) { return FVector::DistSquared2D(One, Camp) < FMath::Square(QRWell::PoolCm); });
	});
	// One cask a look: feeling along a creek takes a while.
	for (int32 I = 0; I < From.Num(); ++I)
	{
		const FVector& Camp = From[(ShoreTurn + I) % From.Num()];
		if (ShoreFor(Camp)) continue;
		ShoreTurn = (ShoreTurn + I + 1) % From.Num();
		FVector Found;
		if (FindShoreNear(Camp, Found)) Shores.Add(Found);
		return;
	}
}

// ── Hours and days ───────────────────────────────────────────────────

void UQRCampLife::WaterHours(double Hours)
{
	if (!bTankKnown)
	{
		// The first time: older saves, and the first of the crew in a new world.
		const int32 Heads = Crew().Num();
		if (Heads <= 0) return;
		bTankKnown = true;
		Tank = QRWell::TankFor(Heads);
	}
	LookForShore();
	float Strength = 0.0f;
	const bool bRain = QRSky::Now(this, Strength) == QRWeather::ESky::AcidRain;
	for (AQRCampPiece* Catcher : Things(EQRCampThing::Catcher))
	{
		if (Catcher->GetRoom() <= 0.0) continue;
		const double Cover = QRSky::Cover(GetWorld(), Catcher->GetActorLocation() + FVector(0, 0, 200), Catcher);
		Catcher->Pour(QRWell::CatchPerHour(bRain ? FMath::Max(0.05f, Strength) : 0.0, Cover) * Hours, !bRain);
	}
}

void UQRCampLife::WaterDay(int32 Days)
{
	const AQRGameMode* GM = Mode();
	const TArray<AQRNPCColonist*> People = Crew();
	if (!bTankKnown || People.IsEmpty() || GM->bCreativeMode) { DryDays = 0.0; return; }
	const QRWell::FDay Day = QRWell::Drink({Tank, CleanLitres(), RawLitres(), !Shores.IsEmpty()}, People.Num(), Days);
	Tank = FMath::Max(0.0, Tank - Day.Tank);
	const auto Empty = [this](double Litres, bool bBoiled)
	{
		// The catchers first: they fill themselves again.
		for (const EQRCampThing What : { EQRCampThing::Catcher, EQRCampThing::Cask })
			for (AQRCampPiece* Piece : Things(What)) Litres -= Litres > 0.0 ? Piece->Draw(Litres, bBoiled) : 0.0;
	};
	Empty(Day.Clean, true);
	Empty(Day.Raw, false);

	// Raw water, turn by turn, starting with somebody else each day.
	int32 Ill = 0;
	const int32 First = FMath::RandRange(0, People.Num() - 1);
	for (int32 I = 0; I < Day.Risky; ++I)
	{
		UQRSurvivalComponent* Body = People[(First + I) % People.Num()]->Survival;
		if (!Body || Body->IsIll()) continue;
		if (FMath::FRand() >= QRWell::RawSickChance * FMath::Min(Days, 3) * QRPeople::Of(*People[(First + I) % People.Num()]).Ill) continue;
		FQRMeal Gulp;
		Gulp.Sickness = uint8(QRSick::EKind::Queasy);
		Gulp.Dose = 1.0f;
		Gulp.HoursLeft = QRSick::FeltAfter(QRSick::EKind::Queasy);
		Body->Swallow(Gulp);
		++Ill;
	}
	if (Day.Risky > 0 && (Ill > 0 || !bToldRaw))
	{
		bToldRaw = true;
		Tell(FString::Printf(TEXT("%d people drank raw water. With a Water Cask, a cook boils it at the fire."), Day.Risky));
	}
	if (Day.Risky == 0) bToldRaw = false;

	const bool bWasDry = IsThirsty();
	DryDays = QRWell::DryAfter(DryDays, Day.Dry, Days);
	if (IsThirsty())
	{
		if (GM->ColonyState) GM->ColonyState->ApplyColonyMoraleEvent(float(QRWell::MoralePerDay * Day.Dry * FMath::Min(Days, 3)));
		const float Cost = float(QRWell::HealthPerDay(DryDays) * Day.Dry);
		for (AQRNPCColonist* Person : People)
			if (UQRSurvivalComponent* Body = Person->Survival; Body && Cost > 0.0f)
				Body->DrainHealth(FMath::Min(Cost, Body->Health - float(QRWell::HealthFloor)));
		Tell(FString::Printf(TEXT("The camp is thirsty: %.0f of %.0f L missing. Fill a Water Cask or build a Rain Catcher."),
			Day.Missing, QRWell::PerHead * People.Num() * Days));
	}
	else if (bWasDry) Tell(TEXT("Everybody has enough to drink again."));
	else if (Tank > 0.0 && !bToldLow && QRWell::DaysOf(Tank, People.Num()) <= 2.0 && Things(EQRCampThing::Cask).IsEmpty() && Things(EQRCampThing::Catcher).IsEmpty())
	{
		bToldLow = true;
		Tell(TEXT("The wreck's water tank is nearly empty. Build a Water Cask or a Rain Catcher before it runs dry."));
	}
	UE_LOG(LogTemp, Log, TEXT("[QR Water] day %d: %.0f L clean, %.0f tank, %.0f raw, %.0f from the pool, %.0f missing, %d risky, %d ill"),
		GM->DayNumber, Day.Clean, Day.Tank, Day.Raw, Day.Pool, Day.Missing, Day.Risky, Ill);
}

FQRCampLine UQRCampLife::WaterLine() const
{
	const int32 Heads = Crew().Num();
	const double Clean = CleanLitres(), Raw = RawLitres(), Days = WaterDays();
	FQRCampLine Out;
	Out.Head = TEXT("WATER");
	if (!bTankKnown) { Out.Text = TEXT("Nobody has asked yet"); return Out; }
	TArray<FString> Parts;
	if (IsThirsty()) Parts.Add(TEXT("The camp is thirsty"));
	Parts.Add(Days >= 1.0 ? FString::Printf(TEXT("%d day%s for %d people"), FMath::FloorToInt32(Days), Days < 2.0 ? TEXT("") : TEXT("s"), Heads)
		: !Shores.IsEmpty() ? FString(TEXT("Nothing clean for tomorrow, they drink from the pool")) : FString(TEXT("Not enough for tomorrow")));
	if (Raw >= 1.0) Parts.Add(FString::Printf(TEXT("%.0f L not boiled"), Raw));
	if (Tank >= 1.0) Parts.Add(FString::Printf(TEXT("%.0f L of it in the wreck's tank"), Tank));
	if (Clean + Raw < 1.0 && Things(EQRCampThing::Cask).IsEmpty() && Things(EQRCampThing::Catcher).IsEmpty())
		Parts.Add(TEXT("Build a Water Cask or a Rain Catcher"));
	else if (Shores.IsEmpty() && !Things(EQRCampThing::Cask).IsEmpty()) Parts.Add(TEXT("No creek or pool within 200 m to fill the cask from"));
	Out.Text = FString::Join(Parts, TEXT("    /    "));
	Out.bWorry = IsThirsty() || Days < QRWell::UrgentDays;
	return Out;
}

// ── Who fetches it ───────────────────────────────────────────────────

bool UQRCampLife::IsFetching(const AQRNPCColonist& Who) const
{
	const FTrip* Trip = Trips.Find(const_cast<AQRNPCColonist*>(&Who));
	return Trip && GetWorld()->GetTimeSeconds() < Trip->Until;
}

void UQRCampLife::SetLeg(FTrip& Trip, const AQRNPCColonist& Who, const FVector& Goal) const
{
	const double Clock = GetWorld()->GetTimeSeconds();
	Trip.Nearest = FVector::Dist2D(Who.GetActorLocation(), Goal);
	Trip.NearestAt = Clock;
	Trip.Until = Clock + QRWell::LegSeconds(Trip.Nearest, double(Who.TravelRate));
}

bool UQRCampLife::FetchWater(AQRNPCColonist& Who)
{
	const double Clock = GetWorld()->GetTimeSeconds();
	FTrip* Trip = Trips.Find(&Who);
	if (!Trip)
	{
		if (Shores.IsEmpty() || Clock < NoTripBefore || !QRWellWork::Fetches(Who)) return false;
		const UQRInventoryComponent* Pack = Who.FindComponentByClass<UQRInventoryComponent>();
		if (Pack && !Pack->Items.IsEmpty()) return false;       // it carries something home first
		// The porters. Without one, somebody who gathers, or the cook themself.
		bool bPorter = false, bGatherer = false;
		const TArray<AQRNPCColonist*> People = Crew();
		for (const AQRNPCColonist* Person : People)
		{
			const bool bFree = Person->CanWorkJob() && !Person->IsOnTrip();
			bPorter |= bFree && Person->ColonistRole == EQRNPCRole::Hauler;
			bGatherer |= bFree && Person->ColonistRole == EQRNPCRole::Gatherer;
		}
		const EQRNPCRole Whose = bPorter ? EQRNPCRole::Hauler : bGatherer ? EQRNPCRole::Gatherer : EQRNPCRole::Cook;
		if (Who.ColonistRole != Whose) return false;
		AQRCampPiece* Cask = nullptr;
		double Room = 0.0;
		for (AQRCampPiece* Piece : Things(EQRCampThing::Cask))
		{
			if (FVector::DistSquared(Piece->GetActorLocation(), Who.Brain->HomePosition) > FMath::Square(QRWell::PoolCm)) continue;
			if (!ShoreFor(Piece->GetActorLocation())) continue;
			Room += Piece->GetRoom();
			if (!Cask || Piece->GetRoom() > Cask->GetRoom()) Cask = Piece;
		}
		if (!Cask) return false;
		// Those already on the way count as poured in, whoever died or was
		// sent off on the way does not.
		for (auto It = Trips.CreateIterator(); It; ++It)
			if (!It.Key().IsValid() || Clock > It.Value().Until + 5.0) It.RemoveCurrent();
		const double Coming = Trips.Num() * QRWell::TripLitres;
		const QRWell::FWish Wish = QRWell::Wanted({Tank, CleanLitres(), RawLitres() + Coming, true}, Room - Coming, People.Num());
		if (Wish.Litres <= 0.0) return false;
		// Not at once: a porter with a wall to supply goes there first, a few
		// times out of ten water wins all the same.
		if (!Wish.bNow && Whose == EQRNPCRole::Hauler && FMath::FRand() < 0.7f) return false;
		Trip = &Trips.Add(&Who);
		Trip->To = Cask;
		Trip->From = *ShoreFor(Cask->GetActorLocation());
		SetLeg(*Trip, Who, Trip->From);
	}

	AQRCampPiece* Cask = Trip->To.Get();
	if (!Cask || Clock > Trip->Until || !QRWellWork::Fetches(Who))
	{
		// Called away with full buckets at the cask's side: that much they do.
		if (Cask && Trip->bFull && Who.GetDistanceTo(Cask) < 1500.0f) Cask->Pour(QRWell::TripLitres, false);
		Trips.Remove(&Who);
		NoTripBefore = Clock + QRWellWork::RestSeconds;
		Who.RefreshWorkPost();
		return false;
	}
	const FVector Goal = Trip->bFull ? Cask->StandAt(Who.GetActorLocation()) : Trip->From;
	Who.WorkBlocker = NAME_None;
	Who.WorkReport = Trip->bFull ? TEXT("Carrying two buckets of water home") : TEXT("Going for water");
	Who.Brain->AssignedWorkPost = Goal;
	Who.Brain->CurrentTarget = Goal;
	const double Left = FVector::Dist2D(Who.GetActorLocation(), Goal);
	if (Left < Trip->Nearest - 30.0)
	{
		Trip->Nearest = Left;
		Trip->NearestAt = Clock;
	}
	// A pool in a hollow may have an edge nobody can stand on.
	const bool bAsNearAsItGets = Left < 900.0 && Clock - Trip->NearestAt > 5.0;
	if (Left > QRWellWork::ThereCm && !bAsNearAsItGets) return true;
	if (!Trip->bFull)
	{
		Trip->bFull = true;
		SetLeg(*Trip, Who, Cask->GetActorLocation());
		return true;
	}
	Cask->Pour(QRWell::TripLitres, false);
	Trips.Remove(&Who);
	Who.CreditTask(Who.ColonistRole, TEXT("Water"));
	Who.WorkReport = TEXT("Filled the water cask");
	Who.RefreshWorkPost();
	return true;
}

bool UQRCampLife::BoilWater(AQRNPCColonist& Cook, UQRCraftingComponent& Fire)
{
	const FVector Hearth = Cook.GetActorLocation();
	AQRCampPiece* Pot = nullptr;
	for (const TWeakObjectPtr<AQRCampPiece>& One : Known)
		if (AQRCampPiece* Piece = One.Get(); Piece && Piece->GetRaw() >= 0.5
			&& FVector::DistSquared(Piece->GetActorLocation(), Hearth) < FMath::Square(Cook.MaxClaimRangeCm)
			&& (!Pot || Piece->GetRaw() > Pot->GetRaw())) Pot = Piece;
	if (!Pot) return false;
	if (!Fire.Stoke()) return false;
	Pot->MakeSafe(QRWell::BoilLitres);
	if (Fire.NeedsFuel()) Fire.SetFuel(FMath::Max(0.0f, Fire.GetFuelSeconds() - float(QRWell::BoilFuel)));
	Cook.WorkBlocker = NAME_None;
	Cook.WorkReport = TEXT("At the fire    /    Boiling water");
	return true;
}
