#include "QRRouteDirector.h"
#include "QRCampSimComponent.h"
#include "QRCharacter.h"
#include "QRCivilianReactionComponent.h"
#include "QRColonyActorIndex.h"
#include "QRDepotActor.h"
#include "QRDragSled.h"
#include "QRFactionCamp.h"
#include "QRGameMode.h"
#include "QRHaulerComponent.h"
#include "QRInventoryComponent.h"
#include "QRItemDefinition.h"
#include "QRItemInstance.h"
#include "QRMapRules.h"
#include "QRMissionDirector.h"
#include "QRMissionErrand.h"
#include "QRMountHusbandryComponent.h"
#include "QRNPCBrainComponent.h"
#include "QRNPCColonist.h"
#include "Wildlife/QRPenRules.h"
#include "QRRaidPartyAI.h"
#include "QRRouteNote.h"
#include "QRRouteRules.h"
#include "QRSky.h"
#include "QRSurvivalComponent.h"
#include "QRWeatherComponent.h"
#include "QRWeatherRules.h"
#include "QRWildlifeBase.h"
#include "QRWorkRules.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"

namespace QRRoundWork
{
	using QRRoute::EStep;
	using QRRoute::EWith;

	constexpr double SameDepotCm = 300.0;
	constexpr float  StoresCm    = 2500.0f;  // one end of a round is every store this near
	constexpr double GearCm      = 4000.0;   // the sled and the animal wait this near
	constexpr double ReachCm     = 420.0;
	constexpr double PauseSeconds = 6.0;     // loading and unloading
	constexpr double TryHours    = 1.0;      // after something went wrong

	static bool RaidersNear(UWorld* World)
	{
		for (TActorIterator<AQRNPCActor> It(World); It; ++It)
			if (const auto* Raider = It->FindComponentByClass<UQRRaidPartyAI>();
				Raider && Raider->IsRaiding() && !(It->Survival && It->Survival->bIsDead)) return true;
		return false;
	}
	static const TCHAR* Goods(uint8 Kind)
	{
		return QRRoute::IsGood(Kind) ? UTF8_TO_TCHAR(QRDepot::Kinds[Kind].Name) : TEXT("nothing");
	}
	static FString Metres(double Cm)
	{
		return FString::Printf(TEXT("%d m"), QRMap::SpokenMetres(Cm / 100.0));
	}
	static UQRMountHusbandryComponent* CareOf(const AActor* Animal)
	{
		return Animal ? Animal->FindComponentByClass<UQRMountHusbandryComponent>() : nullptr;
	}
	static bool Fit(const AQRNPCColonist& Who)
	{
		return Who.ColonistRole == EQRNPCRole::Hauler && Who.CanWorkJob() && !Who.IsSpent() && !Who.IsHunting()
			&& Who.Survival && Who.Survival->GetHealthPercent() >= 0.5f;
	}
}

UQRRouteDirector::UQRRouteDirector()
{
	PrimaryComponentTick.bCanEverTick = false;
}

UQRRouteDirector* UQRRouteDirector::Get(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	AQRGameMode* Mode = World ? World->GetAuthGameMode<AQRGameMode>() : nullptr;
	if (!Mode) return nullptr;
	UQRRouteDirector* Found = Mode->FindComponentByClass<UQRRouteDirector>();
	if (!Found && !Mode->IsActorBeingDestroyed())
	{
		Found = NewObject<UQRRouteDirector>(Mode, TEXT("RouteDirector"));
		Found->RegisterComponent();
	}
	return Found;
}

AQRGameMode* UQRRouteDirector::Game() const { return Cast<AQRGameMode>(GetOwner()); }

AQRDepotActor* UQRRouteDirector::DepotAt(const FVector& At) const
{
	AQRDepotActor* Best = nullptr;
	double Near = FMath::Square(QRRoundWork::SameDepotCm);
	for (AQRDepotActor* It : UQRColonyActorIndex::Depots(this))
	{
		const double Far = FVector::DistSquared(It->GetActorLocation(), At);
		if (It->TakesDeliveries() && It->Storage && Far <= Near) { Near = Far; Best = It; }
	}
	return Best;
}

// Whoever is on this round. When it takes just anybody, the one who has done
// the job longest among those with nothing else to do.
AQRNPCColonist* UQRRouteDirector::PersonFor(FQRRouteSaveData& Row, bool bLeaving)
{
	AQRNPCColonist* Best = nullptr;
	for (AQRNPCColonist* It : UQRColonyActorIndex::Colonists(this))
	{
		if (!It->bRecruited || It->IsColonistDead()) continue;
		const FString Name = It->DisplayName.ToString();
		if (!Row.Who.IsEmpty())
		{
			if (Name == Row.Who) return It;
			continue;
		}
		if (!bLeaving || !QRRoundWork::Fit(*It) || (Best && Best->TradeXP() >= It->TradeXP())) continue;
		if (!Record.Routes.ContainsByPredicate([&Name](const FQRRouteSaveData& R) { return R.Who == Name; })) Best = It;
	}
	return Best;
}

// ── The beat ────────────────────────────────────────────────────────────

void UQRRouteDirector::Look()
{
	const AQRGameMode* Mode = Game();
	UWorld* World = GetWorld();
	if (!Mode || !World || Mode->IsWorldBuildActive()) return;
	const double Clock = World->GetTimeSeconds();
	// By the game's clock, so a night slept through counts for them too.
	const double Hours = Mode->GetTotalGameHours();
	const double Seconds = LastLook >= 0.0 ? FMath::Clamp((Hours - LastLook) * 50.0, 0.0, 72.0 * 50.0) : 0.0;
	LastLook = Hours;
	if (Record.Routes.IsEmpty()) return;
	bSlow = Clock >= NextSlow;
	if (bSlow)
	{
		NextSlow = Clock + 5.0;
		bRaid = QRRoundWork::RaidersNear(World);
	}
	for (int32 I = Record.Routes.Num() - 1; I >= 0; --I)
	{
		FQRRouteSaveData& Row = Record.Routes[I];
		const int32 Id = Row.Id;
		FLive& Now = Live.FindOrAdd(Id);
		if (Think(Row, Now, Seconds)) continue;
		Release(Row, Now);
		Live.Remove(Id);
		Record.Routes.RemoveAt(I);
	}
}

void UQRRouteDirector::Step(FQRRouteSaveData& Row, FLive& Now, uint8 To)
{
	Row.Step = To;
	Now.Since = Now.BestAt = GetWorld()->GetTimeSeconds();
	Now.BestCm = TNumericLimits<double>::Max();
}

bool UQRRouteDirector::Think(FQRRouteSaveData& Row, FLive& Now, double Seconds)
{
	using namespace QRRoundWork;
	const AQRGameMode* Mode = Game();
	const EStep At = EStep(Row.Step);
	if (At == EStep::Home && Row.bEnds) return false;
	AQRDepotActor* Home = DepotAt(Row.From);
	AQRDepotActor* There = DepotAt(Row.To);
	if (!Home || !There)
	{
		if (++Now.Missing < 5) return true;
		if (Mode->MissionDirector) Mode->MissionDirector->TellAll(FText::FromString(FString::Printf(
			TEXT("A supply run is off: %s is gone."), Home ? TEXT("the depot it goes to") : TEXT("the depot it starts from"))));
		return false;
	}
	Now.Missing = 0;
	if (At == EStep::Home)
	{
		Now.Owed = 0.0;
		if (bSlow) AtHome(Row, Now, *Home, *There);
		return true;
	}

	AQRNPCColonist* Who = PersonFor(Row, false);
	if (!Who)
	{
		// Dead, or no longer one of ours. What they had with them stays there.
		Release(Row, Now);
		Row.bAnybody = true;
		Row.NextHour = Mode->GetTotalGameHours() + 24.0;
		Now.Line = TEXT("The last porter did not come back. Somebody else goes tomorrow.");
		Step(Row, Now, uint8(EStep::Home));
		return true;
	}
	if (Now.Who.Get() != Who) Rebind(Row, Now, *Who);
	if (Seconds > 30.0) Now.Owed = Seconds;   // the clock jumped
	if (GetWorld()->GetTimeSeconds() < Now.PauseUntil && Now.Owed <= 0.0) return true;

	if (At == EStep::Hitch) FetchSled(Row, Now, *Who, *Home);
	else if (At == EStep::Load)
	{
		Who->Brain->AssignedWorkPost = Home->GetActorLocation();
		Who->WorkReport = Now.Line = TEXT("Loading at ") + Home->DisplayName.ToString();
		if (FVector::Dist2D(Who->GetActorLocation(), Home->GetActorLocation()) <= ReachCm)
		{
			Fill(Row, Now, *Who, *Home, Row.Takes);
			SetOff(Row, Now, *Who, *Home, *There);
			Step(Row, Now, uint8(EStep::Out));
		}
		else if (GetWorld()->GetTimeSeconds() - Now.Since > 120.0)
		{
			Release(Row, Now);
			Row.NextHour = Mode->GetTotalGameHours() + TryHours;
			Now.Line = TEXT("They could not get to the depot. They try again in an hour.");
			Step(Row, Now, uint8(EStep::Home));
		}
	}
	else Travel(Row, Now, *Who, *Home, *There, Seconds);
	return true;
}

// Waiting for the next round: why nobody goes, or off they go.
void UQRRouteDirector::AtHome(FQRRouteSaveData& Row, FLive& Now, AQRDepotActor& Home, AQRDepotActor& There)
{
	using namespace QRRoundWork;
	const AQRGameMode* Mode = Game();
	const double Hour = Mode->GetTotalGameHours();
	if (Hour < Row.NextHour)
	{
		if (Now.Line.IsEmpty() || Row.Rounds > 0) Now.Line = TEXT("Between two runs.");
		return;
	}
	const double Far = FVector::Dist2D(Row.From, Row.To) / 100.0;
	if (Row.bAnybody) Row.Who.Reset();
	AQRNPCColonist* Who = PersonFor(Row, true);
	if (!Who)
	{
		if (!Row.Who.IsEmpty()) { Row.Who.Reset(); Row.bAnybody = true; }   // the one who did it is gone
		Now.Line = TEXT("Waits for a porter who is free. Give somebody the hauler's job, or let them rest.");
		return;
	}
	const FString Name = Who->DisplayName.ToString();
	if (Who->ColonistRole != EQRNPCRole::Hauler) { Now.Line = Name + TEXT(" has another job now."); return; }
	if (Who->IsSpent()) { Now.Line = Name + TEXT(" is worn out and sleeps first."); return; }
	if (!Fit(*Who)) { Now.Line = Name + TEXT(" is busy, hurt or away."); return; }
	if (Mode->Weather && Mode->Weather->KeepsPeopleIn()) { Now.Line = TEXT("The weather is too bad, or a storm is close. They set out when it clears."); return; }
	if (bRaid) { Now.Line = TEXT("They stay in until the raiders are gone."); return; }
	if (Who->Brain->State != EQRNPCBrainState::Work || (Far >= QRRoute::LongM && !QRMap::CanLeave(Mode->GetDayProgress())))
	{
		Now.Line = TEXT("They set out in the morning.");
		return;
	}
	if (Far >= QRRoute::SafeM && Who->RefusesTrip()) { Now.Line = Name + TEXT(" won't go out there today."); return; }
	if (!Anything(Home, Row.Takes) && !Anything(There, Row.Brings)) { Now.Line = TEXT("There is nothing to carry."); return; }

	const EWith With = EWith(Row.With);
	AQRDragSled* Sled = nullptr;
	AQRWildlifeBase* Beast = nullptr;
	if (QRRoute::UsesSled(With) && !(Sled = FreeSled(Home.GetActorLocation(), GearCm)))
	{
		Now.Line = TEXT("Needs a sled or cart that nobody uses, set down within 40 m of ") + Home.DisplayName.ToString() + TEXT(".");
		return;
	}
	if (QRRoute::UsesBeast(With) && !(Beast = FreeBeast(Home.GetActorLocation(), GearCm, With == EWith::Team)))
	{
		Now.Line = With == EWith::Team ? TEXT("Needs a tame, grown animal in harness within 40 m of the depot.")
			: TEXT("Needs a tame, grown animal with a pack frame, or a Tetherback, within 40 m of the depot.");
		return;
	}

	Row.Who = Name;
	Now = FLive();
	Now.Who = Who;
	Now.Sled = Sled;
	Now.Beast = Beast;
	Who->RoutePace = QRRoute::WalkScale;
	if (Beast) CareOf(Beast)->SetDrover(Who);
	Step(Row, Now, uint8(Sled ? EStep::Hitch : EStep::Load));
}

void UQRRouteDirector::FetchSled(FQRRouteSaveData& Row, FLive& Now, AQRNPCColonist& Who, AQRDepotActor& Home)
{
	using namespace QRRoundWork;
	AQRDragSled* Sled = Now.Sled.Get();
	const double Waited = GetWorld()->GetTimeSeconds() - Now.Since;
	if (!Sled || Sled->IsActorBeingDestroyed() || !Sled->IsFree() || Waited > 120.0)
	{
		Release(Row, Now);
		Row.NextHour = Game()->GetTotalGameHours() + TryHours;
		Now.Line = TEXT("Somebody else has the sled. They try again in an hour.");
		Step(Row, Now, uint8(EStep::Home));
		return;
	}
	Who.Brain->AssignedWorkPost = Sled->GetActorLocation();
	Who.WorkReport = Now.Line = TEXT("Fetching the ") + Sled->Title().ToString();
	if (FVector::Dist2D(Who.GetActorLocation(), Sled->GetActorLocation()) > ReachCm) return;
	AActor* Puller = &Who;
	if (EWith(Row.With) == EWith::Team)
	{
		Puller = Now.Beast.Get();
		if (!Puller || (Waited < 30.0 && FVector::Dist2D(Puller->GetActorLocation(), Sled->GetActorLocation()) > 600.0)) return;
	}
	if (!Sled->Hitch(Puller))
	{
		// It lies the wrong way round: they turn it about.
		const FVector Off = (Puller->GetActorLocation() - Home.GetActorLocation()).GetSafeNormal2D();
		Sled->CarryTo(Puller->GetActorLocation() + Off * 260.0, (-Off).Rotation().Yaw);
		if (!Sled->Hitch(Puller)) return;
	}
	Step(Row, Now, uint8(EStep::Load));
}

// ── The way ─────────────────────────────────────────────────────────────

void UQRRouteDirector::SetOff(FQRRouteSaveData& Row, FLive& Now, AQRNPCColonist& Who, const AQRDepotActor& From, const AQRDepotActor& To)
{
	Now.Walked = Now.Guarded = 0.0;
	const FVector A = From.GetActorLocation(), B = To.GetActorLocation();
	bool bHostile = false;
	double Anger = 0.0;
	for (TActorIterator<AQRFactionCamp> It(GetWorld()); It; ++It)
	{
		if (It->OnGoodTerms() || It->IsActorBeingDestroyed() || !It->Sim) continue;
		if (FMath::PointDistToSegment(FVector(It->GetActorLocation().X, It->GetActorLocation().Y, 0.0), FVector(A.X, A.Y, 0.0),
			FVector(B.X, B.Y, 0.0)) > QRRoute::NearCampM * 100.0) continue;
		bHostile = true;
		Anger = FMath::Max(Anger, double(It->Sim->State.Hostility));
	}
	const double Risk = Game()->bCreativeMode ? 0.0
		: QRRoute::Chance(FVector::Dist2D(A, B) / 100.0, bHostile, Anger, QRWork::Level(Who.TradeXP()));
	Row.TroubleAt = FMath::FRand() < Risk ? float(QRRoute::TroubleAt(FMath::FRand())) : -1.0f;
	Now.PauseUntil = GetWorld()->GetTimeSeconds() + QRRoundWork::PauseSeconds;
}

void UQRRouteDirector::Travel(FQRRouteSaveData& Row, FLive& Now, AQRNPCColonist& Who, AQRDepotActor& Home, AQRDepotActor& There, double Seconds)
{
	using namespace QRRoundWork;
	const AQRGameMode* Mode = Game();
	UWorld* World = GetWorld();
	const double Clock = World->GetTimeSeconds();
	if (Row.bEnds && EStep(Row.Step) == EStep::Out)
	{
		// Called off: they turn round where they are.
		Row.TroubleAt = -1.0f;
		Step(Row, Now, uint8(EStep::Back));
	}
	const bool bOut = EStep(Row.Step) == EStep::Out;
	AQRDepotActor& Goal = bOut ? There : Home;
	const AQRDepotActor& Behind = bOut ? Home : There;
	const FVector To = Goal.GetActorLocation();
	const double Whole = FMath::Max(1.0, FVector::Dist2D(To, Behind.GetActorLocation()));

	if (Now.Beast.IsValid() && Now.Beast->IsDead()) Now.Beast.Reset();
	double PlayerCm = TNumericLimits<double>::Max();
	QRMissionErrand::NearestPlayer(World, Who.GetActorLocation(), PlayerCm);
	Now.Walked += Seconds;
	if (PlayerCm <= QRRoute::GuardedM * 100.0) Now.Guarded += Seconds;
	const bool bShow = QRRoute::Shown(Now.bShown, PlayerCm / 100.0);
	if (bShow != Now.bShown)
	{
		if (bShow) Reveal(Now, Who, To);
		else Hide(Now, Who);
		Now.BestCm = TNumericLimits<double>::Max();
		Now.BestAt = Clock;
	}

	const FString Way = TEXT("On the way to ") + Goal.DisplayName.ToString();
	float Kg = 0.0f;
	const float Slow = QRRoute::Slow(EWith(Row.With), LoadShare(Holds(Row, Now, Who), Kg));
	const double Walk = FMath::Max(Seconds, Now.Owed);
	if (Now.bShown && Now.Owed <= 0.0)
	{
		if (Who.Brain->IsFollowing() || Who.Brain->IsHolding())
		{
			Now.Line = TEXT("They have stopped, by your order.");
			Now.BestAt = Clock;
			return;
		}
		Who.Brain->AssignedWorkPost = To;
		Who.RoutePace = QRRoute::WalkScale * Slow;
		if (Who.Brain->StormWords().IsEmpty()) Who.WorkReport = Way;
		// The rope slips off when something blocks the way.
		if (AQRDragSled* Sled = Now.Sled.Get(); Sled && Sled->IsFree())
		{
			AActor* Puller = EWith(Row.With) == EWith::Team && Now.Beast.IsValid() ? static_cast<AActor*>(Now.Beast.Get()) : &Who;
			if (!Sled->Hitch(Puller) && Clock - Now.BestAt > 5.0)
			{
				const FVector Back = (Puller->GetActorLocation() - To).GetSafeNormal2D();
				Sled->CarryTo(Puller->GetActorLocation() + Back * 260.0, (-Back).Rotation().Yaw);
				Sled->Hitch(Puller);
			}
		}
		const double Left = FVector::Dist2D(Who.GetActorLocation(), To);
		const auto* Alarm = Who.FindComponentByClass<UQRCivilianReactionComponent>();
		const bool bScared = Alarm && Alarm->Mode != EQRCivilianMode::Normal && Alarm->Mode != EQRCivilianMode::AlertCalm;
		if (Left < Now.BestCm - 100.0 || bScared || !Who.Brain->StormWords().IsEmpty())
		{
			Now.BestCm = FMath::Min(Now.BestCm, Left);
			Now.BestAt = Clock;
		}
		else if (Clock - Now.BestAt > QRRoute::StuckSeconds && Left > ReachCm)
		{
			// Something the way finder can't get round: a few steps on.
			FVector Spot;
			if (QRMissionErrand::Ground(World, Who.GetActorLocation() + (To - Who.GetActorLocation()).GetSafeNormal2D()
				* FMath::Min(QRRoute::StepM * 100.0, Left - 200.0), Spot, &Goal))
				Who.TeleportTo(Spot + FVector(0.0, 0.0, Who.GetSimpleCollisionHalfHeight() + 5.0), Who.GetActorRotation());
			Now.BestCm = TNumericLimits<double>::Max();
			Now.BestAt = Clock;
		}
	}
	else
	{
		float Strength = 0.0f;
		const QRWeather::ESky Sky = QRSky::Now(this, Strength);
		if (QRWeather::HoldsUp(Sky, Strength))
		{
			Now.Owed = 0.0;
			Who.WorkReport = Now.Line = FString::Printf(TEXT("%s, held up by the %s"), *Way, ANSI_TO_TCHAR(QRWeather::Name(Sky)));
			return;
		}
		FVector Here = Who.GetActorLocation();
		const double Left = FVector::Dist2D(Here, To);
		const double Go = FMath::Min(Left, QRRoute::ClockMps * Slow * 100.0 * Walk);
		// What is left of the night goes into the next stretch.
		Now.Owed = Now.Owed > 0.0 ? FMath::Max(0.0, Now.Owed - Go / FMath::Max(1.0, QRRoute::ClockMps * Slow * 100.0)) : 0.0;
		if (Left - Go > ReachCm) Now.Owed = 0.0;
		const FVector Dir = (To - Here).GetSafeNormal2D();
		Here += Dir * Go;
		FVector Floor;
		Here.Z = QRMissionErrand::Ground(World, Here, Floor) ? Floor.Z + Who.GetSimpleCollisionHalfHeight() + 5.0
			: FMath::Lerp(To.Z, Behind.GetActorLocation().Z, FMath::Clamp((Left - Go) / Whole, 0.0, 1.0));
		Who.SetActorLocation(Here, false, nullptr, ETeleportType::TeleportPhysics);
		if (AQRDragSled* Sled = Now.Sled.Get()) Sled->CarryTo(Here - Dir * 260.0, Dir.Rotation().Yaw);
		if (AQRWildlifeBase* Beast = Now.Beast.Get()) Beast->SetActorLocation(Here - Dir * 250.0, false, nullptr, ETeleportType::TeleportPhysics);
		Who.WorkReport = Way;
		if (Row.TroubleAt >= 0.0f && 1.0 - Left / Whole >= Row.TroubleAt)
		{
			Row.TroubleAt = -1.0f;
			if (PlayerCm > QRRoute::GuardedM * 100.0) Robbed(Row, Now, Who, Goal.DisplayName.ToString());
		}
	}

	const double Left = FVector::Dist2D(Who.GetActorLocation(), To);
	Now.Line = FString::Printf(TEXT("%s, %s to go"), *Way, *Metres(Left));
	if (Kg >= 1.0f) Now.Line += FString::Printf(TEXT(", with %d kg"), FMath::RoundToInt32(Kg));
	if (Left > ReachCm) return;

	const float Brought = Empty(Row, Now, Who, Goal);
	if (QRRoute::Escorted(Whole / 100.0, Now.Guarded, Now.Walked)) UQRMissionDirector::Note(this, "Convoys");
	if (bOut)
	{
		Fill(Row, Now, Who, Goal, Row.Brings);
		SetOff(Row, Now, Who, There, Home);
		Step(Row, Now, uint8(EStep::Back));
		return;
	}
	++Row.Rounds;
	UQRMissionDirector::Note(this, "RunsDone");
	Row.LastKg = Brought;
	Row.NextHour = Mode->GetTotalGameHours() + QRRoute::RestHours;
	Release(Row, Now);
	Step(Row, Now, uint8(EStep::Home));
}

int32 UQRRouteDirector::Standing(double LegM) const
{
	int32 Found = 0;
	for (const FQRRouteSaveData& Row : Record.Routes) Found += !Row.bEnds && FVector::Dist2D(Row.From, Row.To) >= LegM * 100.0;
	return Found;
}

void UQRRouteDirector::Hide(FLive& Now, AQRNPCColonist& Who)
{
	Now.bShown = false;
	Who.SetAway(true, Who.WorkReport);
	if (AQRDragSled* Sled = Now.Sled.Get()) Sled->SetGone(true);
	if (AQRWildlifeBase* Beast = Now.Beast.Get())
	{
		Beast->SetDormant(true);
		if (UCharacterMovementComponent* Legs = Beast->GetCharacterMovement()) Legs->DisableMovement();
		Beast->SetActorHiddenInGame(true);
		Beast->SetActorEnableCollision(false);
	}
}

void UQRRouteDirector::Reveal(FLive& Now, AQRNPCColonist& Who, const FVector& Goal)
{
	using namespace QRRoundWork;
	Now.bShown = true;
	const FVector Dir = (Goal - Who.GetActorLocation()).GetSafeNormal2D();
	const auto Stand = [this](AActor& Body, const FVector& Where, const FRotator& Facing)
	{
		FVector Floor;
		const FVector At = QRMissionErrand::Ground(GetWorld(), Where, Floor) ? Floor : Where;
		const FVector Up(0.0, 0.0, Body.GetSimpleCollisionHalfHeight() + 5.0);
		if (!Body.TeleportTo(At + Up, Facing)) Body.SetActorLocation(At + Up, false, nullptr, ETeleportType::TeleportPhysics);
	};
	const FString Report = Who.WorkReport;
	Who.SetAway(false, Report);
	Stand(Who, Who.GetActorLocation(), Dir.Rotation());
	const FVector Here = Who.GetActorLocation();
	AQRWildlifeBase* Beast = Now.Beast.Get();
	if (Beast)
	{
		Beast->SetActorHiddenInGame(false);
		Beast->SetActorEnableCollision(true);
		Stand(*Beast, Here - Dir * 280.0, Dir.Rotation());
		if (Beast->IsDormant()) Beast->SetDormant(false);
		else if (UCharacterMovementComponent* Legs = Beast->GetCharacterMovement()) Legs->SetMovementMode(MOVE_Walking);
	}
	if (AQRDragSled* Sled = Now.Sled.Get())
	{
		// Free sleds are taken up again on the next beat (Travel).
		const FVector Ahead = Beast ? Beast->GetActorLocation() : Here;
		Sled->SetGone(false);
		Sled->CarryTo(Ahead - Dir * 260.0, Dir.Rotation().Yaw);
	}
}

// After a load, or when somebody new has the round: hold on to what is there.
void UQRRouteDirector::Rebind(FQRRouteSaveData& Row, FLive& Now, AQRNPCColonist& Who)
{
	using namespace QRRoundWork;
	const EWith With = EWith(Row.With);
	Now.Who = &Who;
	Now.bShown = !Who.bAway;
	Who.RoutePace = QRRoute::WalkScale;
	if (QRRoute::UsesSled(With)) Now.Sled = FreeSled(Who.GetActorLocation(), 2000.0);
	if (QRRoute::UsesBeast(With)) Now.Beast = FreeBeast(Who.GetActorLocation(), 3000.0, With == EWith::Team);
	if (AQRWildlifeBase* Beast = Now.Beast.Get()) CareOf(Beast)->SetDrover(&Who);
	Now.BestAt = GetWorld()->GetTimeSeconds();
	Now.BestCm = TNumericLimits<double>::Max();
}

void UQRRouteDirector::Release(FQRRouteSaveData& Row, FLive& Now)
{
	AQRNPCColonist* Who = Now.Who.Get();
	if (Who && !Now.bShown)
	{
		Reveal(Now, *Who, Row.From);
	}
	else if (!Now.bShown)
	{
		// Nobody left to bring them out of hiding: they stand where they were.
		if (AQRDragSled* Sled = Now.Sled.Get()) Sled->SetGone(false);
		if (AQRWildlifeBase* Beast = Now.Beast.Get())
		{
			Beast->SetActorHiddenInGame(false);
			Beast->SetActorEnableCollision(true);
			if (Beast->IsDormant()) Beast->SetDormant(false);
			else if (UCharacterMovementComponent* Legs = Beast->GetCharacterMovement()) Legs->SetMovementMode(MOVE_Walking);
		}
	}
	if (AQRDragSled* Sled = Now.Sled.Get(); Sled && Sled->GetTeam() && (Sled->GetTeam() == Who || (Now.Beast.IsValid() && Sled->GetTeam() == Now.Beast.Get()))) Sled->LetGo();
	if (AQRWildlifeBase* Beast = Now.Beast.Get())
		if (UQRMountHusbandryComponent* Care = QRRoundWork::CareOf(Beast)) Care->SetDrover(nullptr);
	if (Who)
	{
		Who->RoutePace = 0.0f;
		Who->WorkReport.Reset();
		Who->RefreshWorkPost();
	}
	const FString Line = Now.Line;
	Now = FLive();
	Now.Line = Line;
}

// ── Robbers ─────────────────────────────────────────────────────────────

void UQRRouteDirector::Robbed(FQRRouteSaveData& Row, FLive& Now, AQRNPCColonist& Who, const FString& Goal)
{
	const TArray<UQRInventoryComponent*> Hold = Holds(Row, Now, Who);
	float Kg = 0.0f;
	LoadShare(Hold, Kg);
	if (!QRRoute::Worthwhile(Kg)) return;   // nothing to take
	const double Share = QRRoute::Loses(FMath::FRand());
	double Gone = 0.0;
	for (UQRInventoryComponent* Bag : Hold)
		for (UQRItemInstance* Item : Bag->GetLooseGoods())
		{
			if (AQRDepotActor::IsCrewTool(Item->Definition)) continue;
			const double Each = Item->Definition->MassKg;
			const int32 Count = QRRoute::Lost(Item->Quantity, Share);
			if (Bag->ConsumeInstance(Item, Count)) Gone += Each * Count;
		}
	++Row.Robberies;
	if (Who.Survival)
	{
		const float Keep = Who.Survival->MaxHealth * 0.6f;   // knocked about, never dead
		if (Who.Survival->Health > Keep) Who.Survival->ApplyDamage(Who.Survival->Health - Keep, EQRInjuryType::Concussion);
	}
	// The nearest camp that has something against us is the better for it.
	AQRFactionCamp* Theirs = nullptr;
	double Near = FMath::Square(QRRoute::NearCampM * 100.0 * 1.5);
	for (TActorIterator<AQRFactionCamp> It(GetWorld()); It; ++It)
	{
		const double Far = FVector::DistSquared2D(It->GetActorLocation(), Who.GetActorLocation());
		if (It->Sim && !It->OnGoodTerms() && Far < Near) { Near = Far; Theirs = *It; }
	}
	if (Theirs) Theirs->Sim->State.Resources += float(QRRoute::Worth(Gone));
	if (UQRMissionDirector* Board = Game()->MissionDirector)
		Board->TellAll(FText::FromString(FString::Printf(TEXT("%s was robbed on the way to %s and lost %d kg."),
			*Who.DisplayName.ToString(), *Goal, FMath::RoundToInt32(Gone))));
}

// ── Goods ───────────────────────────────────────────────────────────────

AQRDragSled* UQRRouteDirector::FreeSled(const FVector& Near, double Cm) const
{
	AQRDragSled* Best = nullptr;
	double Reach = FMath::Square(Cm);
	for (AQRDragSled* It : AQRDragSled::All(GetWorld()))
	{
		const double Far = FVector::DistSquared(It->GetActorLocation(), Near);
		if (Far > Reach || !It->IsFree() || It->IsHidden() || It->IsActorBeingDestroyed()) continue;
		bool bTaken = false;
		for (const TPair<int32, FLive>& Other : Live) bTaken |= Other.Value.Sled.Get() == It;
		if (bTaken) continue;
		Reach = Far;
		Best = It;
	}
	return Best;
}

AQRWildlifeBase* UQRRouteDirector::FreeBeast(const FVector& Near, double Cm, bool bHarness) const
{
	AQRWildlifeBase* Best = nullptr;
	double Reach = FMath::Square(Cm);
	for (TActorIterator<AQRWildlifeBase> It(GetWorld()); It; ++It)
	{
		const double Far = FVector::DistSquared(It->GetActorLocation(), Near);
		if (Far > Reach || It->IsHidden()) continue;
		const UQRMountHusbandryComponent* Care = QRRoundWork::CareOf(*It);
		if (!Care || !Care->FreeForWork()) continue;
		if (bHarness ? Care->Wears(QRPen::EPlace::Back) != QRPen::EGear::Harness : Care->PackKg() <= 0.0f) continue;
		Reach = Far;
		Best = *It;
	}
	return Best;
}

TArray<UQRInventoryComponent*> UQRRouteDirector::Holds(const FQRRouteSaveData& Row, const FLive& Now, AQRNPCColonist& Who) const
{
	TArray<UQRInventoryComponent*> Out;
	if (const AQRDragSled* Sled = Now.Sled.Get()) Out.Add(Sled->Storage);
	if (const UQRMountHusbandryComponent* Care = QRRoundWork::CareOf(Now.Beast.Get()); Care && Care->Packs && Care->PackKg() > 0.0f) Out.Add(Care->Packs);
	if (QRRoute::EWith(Row.With) != QRRoute::EWith::Sled)
		if (UQRInventoryComponent* Pack = Who.FindComponentByClass<UQRInventoryComponent>()) Out.Add(Pack);
	Out.Remove(nullptr);
	return Out;
}

float UQRRouteDirector::LoadShare(const TArray<UQRInventoryComponent*>& Hold, float& OutKg)
{
	float Room = 0.0f;
	OutKg = 0.0f;
	for (const UQRInventoryComponent* Bag : Hold)
	{
		OutKg += Bag->GetCurrentWeightKg();
		Room += Bag->MaxCarryWeightKg;
	}
	return Room > 0.0f ? OutKg / Room : 0.0f;
}

bool UQRRouteDirector::Anything(const AQRDepotActor& At, uint8 Kind) const
{
	if (!QRRoute::IsGood(Kind)) return false;
	for (const AQRDepotActor* Store : AQRDepotActor::Within(this, At.GetActorLocation(), QRRoundWork::StoresCm))
	{
		if (!Store->TakesDeliveries()) continue;
		for (const UQRItemInstance* Item : Store->Storage->GetLooseGoods())
			if (uint8(AQRDepotActor::HomeOf(Item->Definition)) == Kind && !AQRDepotActor::IsCrewTool(Item->Definition)
				&& QRRoute::MayTake(Kind, Item->Quantity) > 0) return true;
	}
	return false;
}

void UQRRouteDirector::Fill(const FQRRouteSaveData& Row, const FLive& Now, AQRNPCColonist& Who, const AQRDepotActor& At, uint8 Kind) const
{
	if (!QRRoute::IsGood(Kind)) return;
	const TArray<UQRInventoryComponent*> Hold = Holds(Row, Now, Who);
	const UQRInventoryComponent* Pack = Who.FindComponentByClass<UQRInventoryComponent>();
	const UQRHaulerComponent* Back = Who.FindComponentByClass<UQRHaulerComponent>();
	int32 Hands = Back ? Back->CarryCapacity : 0;   // pieces, as on any other errand
	for (AQRDepotActor* Store : AQRDepotActor::Within(this, At.GetActorLocation(), QRRoundWork::StoresCm))
	{
		if (!Store->TakesDeliveries()) continue;
		for (UQRItemInstance* Item : Store->Storage->GetLooseGoods())
		{
			if (uint8(AQRDepotActor::HomeOf(Item->Definition)) != Kind || AQRDepotActor::IsCrewTool(Item->Definition)) continue;
			int32 May = QRRoute::MayTake(Kind, Item->Quantity);
			for (UQRInventoryComponent* Bag : Hold)
			{
				const int32 Most = Bag == Pack ? FMath::Min(May, Hands) : May;
				if (Most <= 0) continue;
				const int32 Moved = Store->Storage->TransferStackTo(Bag, Item, Most);
				May -= Moved;
				if (Bag == Pack) Hands -= Moved;
			}
		}
	}
}

float UQRRouteDirector::Empty(const FQRRouteSaveData& Row, const FLive& Now, AQRNPCColonist& Who, const AQRDepotActor& At) const
{
	const TArray<AQRDepotActor*> Stores = AQRDepotActor::Within(this, At.GetActorLocation(), QRRoundWork::StoresCm);
	float Kg = 0.0f;
	for (UQRInventoryComponent* Bag : Holds(Row, Now, Who))
		for (UQRItemInstance* Item : Bag->GetLooseGoods())
		{
			if (AQRDepotActor::IsCrewTool(Item->Definition)) continue;
			const float Each = Item->Definition->MassKg;
			// A stack can go to two stores when the first gets full.
			for (int32 Try = 0; Try < 3 && Item->IsValid() && Item->Quantity > 0 && Bag->Items.Contains(Item); ++Try)
			{
				AQRDepotActor* Store = AQRDepotActor::StoreFor(Stores, Item->Definition, At.GetActorLocation());
				const int32 Moved = Store ? Bag->TransferStackTo(Store->Storage, Item) : 0;
				if (!Moved) break;
				Kg += Each * Moved;
			}
		}
	return Kg;
}

// ── Orders, board and save ──────────────────────────────────────────────

FString UQRRouteDirector::Start(const AQRDepotActor& From, const FString& Spec, bool& bDone)
{
	using namespace QRRoundWork;
	TArray<FString> Part;
	Spec.ParseIntoArray(Part, TEXT(" "));
	if (Part.Num() < 5) return TEXT("Say where the run goes first.");
	const FVector Place(FCString::Atod(*Part[0]), FCString::Atod(*Part[1]), 0.0);
	const int32 Takes = FCString::Atoi(*Part[2]), Brings = FCString::Atoi(*Part[3]), With = FCString::Atoi(*Part[4]);
	const AQRDepotActor* To = nullptr;
	for (const AQRDepotActor* It : UQRColonyActorIndex::Depots(this))
		if (It->TakesDeliveries() && FVector::DistSquared2D(It->GetActorLocation(), Place) < FMath::Square(SameDepotCm)) To = It;
	if (!To || !From.TakesDeliveries()) return TEXT("That depot is gone.");
	if (Record.Routes.Num() >= QRRoute::Most) return FString::Printf(TEXT("There are %d supply runs already. End one first."), QRRoute::Most);
	const double Far = FVector::Dist2D(From.GetActorLocation(), To->GetActorLocation()) / 100.0;
	if (Far < QRRoute::MinM) return TEXT("That is so near that the porters see to it anyway.");
	if (Far > QRRoute::MaxM) return TEXT("That is too far with a load. The most is three kilometres.");
	if (!QRRoute::IsGood(Takes) && !QRRoute::IsGood(Brings)) return TEXT("Say what they carry, there or back.");
	if (With < 0 || With >= QRRoute::WithCount) return TEXT("Say how they carry it.");
	FQRRouteSaveData Row;
	Row.Id = ++Record.Serial;
	Row.From = From.GetActorLocation();
	Row.To = To->GetActorLocation();
	Row.Takes = QRRoute::IsGood(Takes) ? uint8(Takes) : QRRoute::Nothing;
	Row.Brings = QRRoute::IsGood(Brings) ? uint8(Brings) : QRRoute::Nothing;
	Row.With = uint8(With);
	if (Part.Num() > 5)
	{
		Part.RemoveAt(0, 5);
		const FString Asked = FString::Join(Part, TEXT(" "));
		for (const AQRNPCColonist* It : UQRColonyActorIndex::Colonists(this))
			if (It->bRecruited && !It->IsColonistDead() && It->DisplayName.ToString().Equals(Asked, ESearchCase::IgnoreCase)) Row.Who = It->DisplayName.ToString();
		if (Row.Who.IsEmpty()) return TEXT("They are no longer one of us.");
		if (Record.Routes.ContainsByPredicate([&Row](const FQRRouteSaveData& R) { return !R.bAnybody && R.Who == Row.Who; }))
			return Row.Who + TEXT(" has a supply run already.");
		Row.bAnybody = false;
	}
	Record.Routes.Add(Row);
	NextSlow = 0.0;
	bDone = true;
	return FString::Printf(TEXT("A supply run to %s, %s from here. They set out as soon as they can."), *To->DisplayName.ToString(), *Metres(Far * 100.0));
}

FString UQRRouteDirector::Stop(const AQRDepotActor& At, int32 Id, bool& bDone)
{
	FQRRouteSaveData* Row = Record.Routes.FindByPredicate([Id](const FQRRouteSaveData& R) { return R.Id == Id; });
	if (!Row || (FVector::DistSquared2D(Row->From, At.GetActorLocation()) > 90000.0 && FVector::DistSquared2D(Row->To, At.GetActorLocation()) > 90000.0))
		return TEXT("That run is over already.");
	bDone = true;
	Row->bEnds = true;
	if (QRRoute::Underway(QRRoute::EStep(Row->Step))) return TEXT("They come home with what they have, and that was the last run.");
	FLive& Now = Live.FindOrAdd(Id);
	Release(*Row, Now);
	Step(*Row, Now, uint8(QRRoute::EStep::Home));
	return TEXT("The supply run is off.");
}

void UQRRouteDirector::Publish(TArray<FQRRouteNote>& Routes, TArray<FQRStoreNote>& Stores) const
{
	using namespace QRRoundWork;
	TArray<FQRStoreNote> Places;
	for (const AQRDepotActor* It : UQRColonyActorIndex::Depots(this))
	{
		if (!It->TakesDeliveries()) continue;
		FQRStoreNote& Note = Places.AddDefaulted_GetRef();
		Note.At = It->GetActorLocation();
		Note.Name = It->DisplayName.ToString();
	}
	if (Stores != Places) Stores = MoveTemp(Places);

	TArray<FQRRouteNote> Fresh;
	for (const FQRRouteSaveData& Row : Record.Routes)
	{
		FQRRouteNote& Note = Fresh.AddDefaulted_GetRef();
		Note.Id = Row.Id;
		Note.From = Row.From;
		Note.To = Row.To;
		const FLive* Now = Live.Find(Row.Id);
		Note.Text = FString::Printf(TEXT("Out: %s, back: %s. %s %s.\n%s"), Goods(Row.Takes), Goods(Row.Brings),
			Row.Who.IsEmpty() ? TEXT("Whoever is free") : *Row.Who, ANSI_TO_TCHAR(QRRoute::WithWords(EWith(Row.With))),
			Now && !Now->Line.IsEmpty() ? *Now->Line : TEXT("Getting ready."));
		if (Row.Rounds > 0) Note.Text += FString::Printf(TEXT("\nRuns so far: %d. The last one brought back %d kg"), Row.Rounds, FMath::RoundToInt32(Row.LastKg));
		if (Row.Robberies > 0) Note.Text += FString::Printf(TEXT(", robbed %d time(s)"), Row.Robberies);
		if (Row.bEnds) Note.Text += TEXT("\nEnds when they are home.");
	}
	if (Routes != Fresh) Routes = MoveTemp(Fresh);
}

void UQRRouteDirector::Restore(const FQRRoutesSaveData& In)
{
	for (FQRRouteSaveData& Row : Record.Routes)
		if (FLive* Now = Live.Find(Row.Id)) Release(Row, *Now);
	Live.Reset();
	Record = In;
	LastLook = -1.0;
	NextSlow = 0.0;
	for (FQRRouteSaveData& Row : Record.Routes)
	{
		// Still getting ready when it was saved: they begin again.
		if (!QRRoute::Underway(QRRoute::EStep(Row.Step))) Row.Step = uint8(QRRoute::EStep::Home);
		if (Row.bAnybody && Row.Step == uint8(QRRoute::EStep::Home)) Row.Who.Reset();
	}
}
