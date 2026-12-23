#include "QRRemnantSite.h"
#include "QRFieldEffects.h"
#include "QRCharacter.h"
#include "QRCodexSubsystem.h"
#include "QRExposureComponent.h"
#include "QRGameMode.h"
#include "QRInventoryComponent.h"
#include "QRItemCatalog.h"
#include "QRItemDefinition.h"
#include "QRNPCActor.h"
#include "QRPowerPiece.h"
#include "QRRemnantLayout.h"
#include "QRResearchComponent.h"
#include "QRSaveTypes.h"
#include "QRSurvivalComponent.h"
#include "QRWildlifeAIController.h"
#include "QRWorldItem.h"
#include "QRWreckRules.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DamageEvents.h"
#include "Engine/HitResult.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Net/UnrealNetwork.h"

// What a Remnant site is and does. How it is built and what it looks and
// sounds like is in QRRemnantSiteLook.cpp.

namespace QRRemnantPlace
{
	using namespace QRRemnant;

	constexpr float FeelSeconds = 0.75f;          // a danger holds this long without a new beat
	constexpr float SkippedSeconds = 5.0f;        // more than this at once: people slept, nobody stirred it
	constexpr double MiddleCm = 420.0;            // from the thing in the middle: study, read, speak
	constexpr double GreetAgain = 600.0, WarnAgain = 40.0;
	constexpr double DayWaterMl = 2500.0;
	// How far animals notice it coming up, cm.
	constexpr float AwakeCarries = 6000.0f, OverCarries = 15000.0f;

	static_assert(int(EDesign::Choir) == int(EQRRemnantStructureType::SignalSpire)
		&& int(EDesign::Engine) == int(EQRRemnantStructureType::PowerCore)
		&& int(EDesign::Archive) == int(EQRRemnantStructureType::DataArchive)
		&& int(EDesign::Chamber) == int(EQRRemnantStructureType::ResonanceChamber), "designs follow the structure types");
	static_assert(SavedOf(EWake::Warm) == int(EQRRemnantWakeState::Stirring)
		&& SavedOf(EWake::Overclock) == int(EQRRemnantWakeState::Hostile)
		&& SavedOf(EWake::Dead) == int(EQRRemnantWakeState::Dead), "states keep their numbers");

	// Every site of every world of this process: the editor can run a host and a
	// guest side by side.
	static TArray<TWeakObjectPtr<AQRRemnantSite>> Everywhere;
	using FSites = TArray<AQRRemnantSite*, TInlineAllocator<8>>;
	static FSites In(const UWorld* World)
	{
		FSites Out;
		for (const TWeakObjectPtr<AQRRemnantSite>& Entry : Everywhere)
			if (AQRRemnantSite* Site = Entry.Get(); Site && World && Site->GetWorld() == World) Out.Add(Site);
		return Out;
	}

	static FString Said(const char* Ansi) { return FString(ANSI_TO_TCHAR(Ansi)); }
	static FName Named(const char* Ansi) { return FName(ANSI_TO_TCHAR(Ansi)); }
	static uint8 BitOf(ESpot S) { return static_cast<uint8>(1u << uint32(S)); }

	static FString ItemName(const char* Id)
	{
		const UQRItemDefinition* Def = UQRItemDefinition::FindById(Named(Id));
		return Def && !Def->DisplayName.IsEmpty() ? Def->DisplayName.ToString() : Said(Id);
	}

	static FString DangerWords(const FPull& P)
	{
		TArray<FString> Out;
		if (P.Air > 0.0f)   Out.Add(TEXT("bad air"));
		if (P.Taint > 0.0f) Out.Add(TEXT("contaminated"));
		if (P.Cold > 0.0f)  Out.Add(TEXT("freezing"));
		if (P.Heat > 0.0f)  Out.Add(TEXT("great heat"));
		if (P.Rad > 0.0f)   Out.Add(TEXT("radiation"));
		return FString::Join(Out, TEXT(", "));
	}

	static const TCHAR* Doing(EJob J)
	{
		return J == EJob::Search ? TEXT("Searching") : J == EJob::Feed ? TEXT("Feeding the slab") :
			J == EJob::Read ? TEXT("Reading") : J == EJob::Speak ? TEXT("Speaking") : J == EJob::Relay ? TEXT("Setting it up") :
			J == EJob::Burn ? TEXT("Cutting") : J == EJob::Tray ? TEXT("Emptying it") : J == EJob::Papers ? TEXT("Going through it") :
			J == EJob::Core || J == EJob::Steady || J == EJob::Part ? TEXT("Working on the relay") :
			J == EJob::Start ? TEXT("Beginning") : J == EJob::Answer ? TEXT("Answering") : TEXT("Studying");
	}
}

// ── What it is ───────────────────────────────────────────────────

QRRemnant::EDesign AQRRemnantSite::GetDesign() const
{
	return QRRemnant::EDesign(FMath::Clamp(int32(Kind), 0, int32(QRRemnant::EDesign::Count) - 1));
}

QRRemnant::EWake AQRRemnantSite::GetWake() const { return QRRemnant::WakeOf(int32(WakeState)); }
FString AQRRemnantSite::GetSiteName() const { return QRRemnantPlace::Said(QRRemnant::Of(GetDesign()).Name); }
FName AQRRemnantSite::GetCodexId() const { return QRRemnantPlace::Named(QRRemnant::Of(GetDesign()).Id); }

FString AQRRemnantSite::StateWords() const
{
	FString Said = GetSiteName() + TEXT(": ") + QRRemnantPlace::Said(QRRemnant::Of(GetWake()).Word);
	if (HeldFor != 0) Said += Grip > 0 ? FString::Printf(TEXT(", held %d %%"), int32(Grip)) : FString(TEXT(", got away from you"));
	else if (Gauge > 0 && GetWake() != QRRemnant::EWake::Dead) Said += FString::Printf(TEXT(", stirred %d %%"), int32(Gauge) - 1);
	const FString Hold = HoldWords();
	return Hold.IsEmpty() ? Said : Said + TEXT(", ") + Hold;
}

// "Remnant Signal Suppression" (micro-research) makes everything wake it slower.
float AQRRemnantSite::Muffled() const
{
	return UQRResearchComponent::ColonyBonus(this, FName(TEXT("RemnantWakeChanceReduction")));
}

FString AQRRemnantSite::ThingName(QRRemnant::ESpot Spot) const
{
	return QRRemnantPlace::ItemName(QRRemnant::LootOf(GetDesign(), Spot).Things[0].Item);
}

FVector AQRRemnantSite::Local(const FVector& World) const
{
	return GetActorTransform().InverseTransformPositionNoScale(World);
}

bool AQRRemnantSite::WhereIs(QRRemnant::ESpot Spot, FVector& Out) const
{
	const QRRemnant::FPlan* P = Plan.Get();
	if (!P || !bStanding || Spot >= QRRemnant::ESpot::Count || !P->Spots[int32(Spot)].bThere) return false;
	const QRRemnant::FSpotAt& S = P->Spots[int32(Spot)];
	Out = GetActorTransform().TransformPositionNoScale(FVector(S.X, S.Y, S.Z + GroundAt(S.Foot)));
	return true;
}

const AQRGameMode* AQRRemnantSite::Game() const
{
	return GetWorld() ? GetWorld()->GetAuthGameMode<AQRGameMode>() : nullptr;
}

void AQRRemnantSite::Register(bool bHere)
{
	QRRemnantPlace::Everywhere.RemoveAll([this](const TWeakObjectPtr<AQRRemnantSite>& Entry) { return !Entry.IsValid() || Entry.Get() == this; });
	if (bHere) QRRemnantPlace::Everywhere.Add(this);
}

void AQRRemnantSite::PlayersWithin(double Cm, TArray<AQRCharacter*>& Out) const
{
	Out.Reset();
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		const APlayerController* PC = It->Get();
		AQRCharacter* Who = PC ? Cast<AQRCharacter>(PC->GetPawn()) : nullptr;
		if (Who && Who->Survival && !Who->Survival->bIsDead
			&& FVector::DistSquared2D(Who->GetActorLocation(), GetActorLocation()) <= FMath::Square(Cm))
			Out.Add(Who);
	}
}

void AQRRemnantSite::TellNear(const FString& Line, double WithinCm) const
{
	TArray<AQRCharacter*> Near;
	PlayersWithin(WithinCm, Near);
	for (AQRCharacter* Who : Near) Who->NotifyHUD(FText::FromString(Line));
}

AQRRemnantSite* AQRRemnantSite::Nearest(const UWorld* World, const FVector& To)
{
	AQRRemnantSite* Best = nullptr;
	double BestSquared = 0.0;
	for (AQRRemnantSite* Site : QRRemnantPlace::In(World))
	{
		const double Squared = FVector::DistSquared2D(Site->GetActorLocation(), To);
		if (!Best || Squared < BestSquared) { Best = Site; BestSquared = Squared; }
	}
	return Best;
}

bool AQRRemnantSite::Covers(const UWorld* World, const FVector& Where)
{
	const AQRRemnantSite* Site = Nearest(World, Where);
	return Site && FVector::DistSquared2D(Site->GetActorLocation(), Where) < FMath::Square(3200.0);
}

void AQRRemnantSite::All(const UWorld* World, TArray<AQRRemnantSite*>& Out)
{
	Out.Reset();
	for (AQRRemnantSite* Site : QRRemnantPlace::In(World)) Out.Add(Site);
}

int32 AQRRemnantSite::TallyOf(const UWorld* World, QRRemnant::ETally What)
{
	int32 Sum = 0;
	for (const AQRRemnantSite* Site : QRRemnantPlace::In(World)) if (Site->Tally.IsValidIndex(int32(What))) Sum += Site->Tally[int32(What)];
	return Sum;
}

void AQRRemnantSite::Note(QRRemnant::ETally What)
{
	Tally.SetNumZeroed(int32(QRRemnant::ETally::Count));
	++Tally[int32(What)];
}

int32 AQRRemnantSite::WordsKnown(const UWorld* World)
{
	int32 Most = 0;
	for (const AQRRemnantSite* Site : QRRemnantPlace::In(World)) Most = FMath::Max(Most, int32(Site->Words));
	return Most;
}

int32 AQRRemnantSite::BurnedElsewhere() const
{
	int32 Count = 0;
	for (const AQRRemnantSite* Site : QRRemnantPlace::In(GetWorld()))
		if (Site != this && Site->GetHold() == QRRemnant::EHold::Burned) ++Count;
	return Count;
}

// Live pieces of the colony's power near a point.
int32 AQRRemnantSite::PowerWithin(double Cm, const FVector& Of) const
{
	const UQRPowerGridSubsystem* Grid = UQRPowerGridSubsystem::Get(this);
	int32 Count = 0;
	if (Grid)
		for (const TWeakObjectPtr<AQRPowerPiece>& Entry : Grid->GetPieces())
		{
			const AQRPowerPiece* Piece = Entry.Get();
			if (Piece && Piece->bLive && FVector::DistSquared(Piece->GetActorLocation(), Of) <= FMath::Square(Cm)) ++Count;
		}
	return Count;
}

// ── Waking and calming ───────────────────────────────────────────

void AQRRemnantSite::Stir(QRRemnant::ECause Why, float Amount)
{
	if (!HasAuthority()) return;
	if (HeldFor != 0)
	{
		// People hold it: noise tells on them, nothing else moves it.
		if (Why == QRRemnant::ECause::Noise) NoiseOwed += Amount;
		return;
	}
	Amount *= QRRoot::StirShare(GetSettled());
	if (Amount <= 0.0f) return;
	LastCause = Why;
	if (QRRemnant::Kick(Machine, QRRemnant::Of(GetDesign()), Why, Amount * Muffled(), bAsked, bRelayStabilizer)) Changed(Why);
}

void AQRRemnantSite::Heard(const UWorld* World, const AActor* Source, const FVector& Where, float RadiusCm)
{
	if (!World || World->GetNetMode() == NM_Client || Cast<AQRRemnantSite>(Source)) return;
	for (AQRRemnantSite* Site : QRRemnantPlace::In(World))
	{
		const double Away = FVector::Dist(Site->GetActorLocation(), Where);
		if (Away <= RadiusCm) Site->Stir(QRRemnant::ECause::Noise, QRRemnant::KickNoise(RadiusCm, float(Away)));
	}
}

void AQRRemnantSite::SetWakeState(EQRRemnantWakeState NewState)
{
	if (!HasAuthority()) return;
	using namespace QRRemnant;
	const FDesign& D = Of(GetDesign());
	const EWake Want = WakeOf(int32(NewState));
	Machine.State = Want;
	Machine.Level = Want == EWake::Warm ? D.Warm + 5.0f : Want == EWake::Active ? D.Active + 5.0f :
		Want == EWake::Overclock ? 100.0f : 0.0f;
	Machine.OverLeft = Want == EWake::Overclock ? D.OverSeconds : 0.0f;
	if (SavedOf(Want) != int32(WakeState)) Changed(ECause::Itself);
}

// The clock is game time: a site calms down while people sleep, too.
void AQRRemnantSite::PassTime(float Rate)
{
	const AQRGameMode* Mode = Game();
	if (!Mode) return;
	using namespace QRRemnant;
	const FDesign& D = Of(GetDesign());
	const double Now = Mode->GetTotalGameHours();
	if (LastHours < 0.0 || LastHours > Now) LastHours = Now;
	const double Hours = Now - LastHours;
	LastHours = Now;
	const float Seconds = float(Hours * Mode->DayLengthRealSeconds / 24.0);
	Machine.SpentHours = FMath::Max(0.0f, Machine.SpentHours - float(Hours));
	if (HeldFor != 0) return;
	if (Seconds > QRRemnantPlace::SkippedSeconds) Rate = 0.0f;
	ECause Why = Rate > 0.0f ? ECause::Close : ECause::Itself;
	if (bPowerNear)
	{
		Rate += PowerRate * D.Power;
		if (Why == ECause::Itself) Why = ECause::Power;
	}
	Rate *= Muffled() * (bAsked ? SlowShare : 1.0f) * QRRoot::StirShare(GetSettled());
	const float Rest = QRRoot::RestAfter(GetSettled(), D, RestOf(D, GetHold(), bRelayCore, bRelayStabilizer, BurnedElsewhere(),
		OwnDay(Seed, FMath::FloorToInt32(Now / 24.0) + 1)));
	if (Pass(Machine, D, Seconds, Rate, Rest, bRelayStabilizer))
	{
		if (bBurning && Machine.State != EWake::Overclock) BlowUp();
		else Changed(Why);
	}
	Gauge = bGauged ? static_cast<uint8>(1 + FMath::Clamp(FMath::FloorToInt32(Machine.Level), 0, 100)) : 0;
}

void AQRRemnantSite::Changed(QRRemnant::ECause Why)
{
	using namespace QRRemnant;
	const EWake Was = GetWake(), Now = Machine.State;
	WakeState = EQRRemnantWakeState(SavedOf(Now));
	EyeInto = 0.0f;
	UpdateOpen();
	OnRep_State();
	ForceNetUpdate();
	if (!HasActorBegunPlay()) return;

	const FString Name = GetSiteName(), Cause = TEXT(" ") + QRRemnantPlace::Said(CauseText[int32(Why)]);
	FString Line;
	switch (Now)
	{
	case EWake::Dormant:   Line = Name + TEXT(" sleeps again."); break;
	case EWake::Warm:      Line = Was == EWake::Dormant ? Name + TEXT(" stirs.") + Cause : Name + TEXT(" calms down."); break;
	case EWake::Active:    Line = Name + TEXT(" is awake.") + Cause + TEXT(" Its heart lies open, and something above it looks for you."); break;
	case EWake::Overclock: Line = Name + TEXT(" runs away with itself. Everything in it is open, for a short while."); break;
	default:               Line = Name + TEXT(" is dead. Nothing in it moves any more."); break;
	}
	// A relay tells the whole colony what matters.
	const bool bRelay = GetHold() == EHold::Claimed;
	if (bRelay && (Awake(Now) || Now == EWake::Overclock)) TellAll(TEXT("The relay reports: ") + Line);
	else TellNear(Line);
	if (Now == EWake::Overclock && !bBurning)
	{
		Note(ETally::Provoked);
		// Seen for miles: somebody will come and look.
		const float Before = Clock.Hours;
		QRRemnant::Attract(Clock, Seed, GetHold());
		if (Clock.Hours != Before && !bRelay) TellNear(TEXT("That light can be seen a long way off. Somebody will come and look."));
	}
	if (bRelay) NoteOnMaps();
	UE_LOG(LogTemp, Log, TEXT("[QRRemnant] %s: %s (level %.0f)"), *SiteId.ToString(),
		ANSI_TO_TCHAR(Of(Now).Word), Machine.Level);
	if ((Awake(Now) && !Awake(Was)) || Now == EWake::Overclock)
		AQRWildlifeAIController::ReportDisturbance(GetWorld(), this, GetActorLocation(),
			Now == EWake::Overclock ? QRRemnantPlace::OverCarries : QRRemnantPlace::AwakeCarries, false);
}

// What is open follows the state, but nothing shuts on somebody beside it.
void AQRRemnantSite::UpdateOpen()
{
	using namespace QRRemnant;
	uint8 Want = 0;
	TArray<AQRCharacter*> Near;
	PlayersWithin(LiveCm, Near);
	for (int32 I = 0; I < int32(ESpot::Count); ++I)
	{
		const ESpot S = ESpot(I);
		const uint8 Bit = QRRemnantPlace::BitOf(S);
		if (!Has(GetDesign(), S)) continue;
		bool bOpen = OpenIn(S, Machine.State, (FedBits & Bit) != 0) || (QRRoot::StandsOpen(GetSettled()) && Machine.State != EWake::Dead);
		FVector At;
		if (!bOpen && (OpenBits & Bit) && WhereIs(S, At))
			for (const AQRCharacter* Who : Near)
				bOpen = bOpen || FVector::Dist(Who->GetActorLocation(), At) < KeepOpenCm;
		if (bOpen) Want |= Bit;
	}
	if (Want == OpenBits) return;
	OpenBits = Want;
	OnRep_Look();
	ForceNetUpdate();
}

// ── While people are there ───────────────────────────────────────

void AQRRemnantSite::LiveBeat(float Seconds)
{
	using namespace QRRemnant;
	TArray<AQRCharacter*> Near;
	PlayersWithin(LiveCm, Near);
	float Rate = 0.0f;
	const double Now = GetWorld()->GetTimeSeconds();
	for (AQRCharacter* Who : Near)
	{
		const FVector At = Local(Who->GetActorLocation());
		if (FMath::Abs(At.Z) > 4000.0) continue;
		const double Away = At.Size2D();
		Rate += CloseRate(float(Away), Who->bIsCrouched);
		if (Away < KnownCm)
		{
			const double* Last = InsideAt.Find(Who);
			if (!Last || Now - *Last > QRRemnantPlace::GreetAgain) Greet(*Who);
			InsideAt.Add(Who, Now);
		}
		Feel(*Who, At, Away, Seconds);
	}
	PassTime(FMath::Min(Rate, MostCloseRate) * Of(GetDesign()).Close);
	UpdateOpen();
	RunEye(Seconds);
}

void AQRRemnantSite::Greet(AQRCharacter& Who)
{
	const QRRemnant::FDesign& D = QRRemnant::Of(GetDesign());
	const FString State = QRRemnantPlace::Said(QRRemnant::Of(GetWake()).Word);
	UQRCodexSubsystem* Journal = GetWorld()->GetSubsystem<UQRCodexSubsystem>();
	const bool bNew = Journal && !Journal->HasEntry(GetCodexId());
	if (bNew) Journal->Record(GetCodexId(), TEXT("Remnant"), FText::FromString(GetSiteName()), EQRCodexDiscoveryState::Observed);
	const FString Hold = HoldWords(), Now = Hold.IsEmpty() ? State : State + TEXT(", ") + Hold;
	Who.NotifyHUD(FText::FromString(bNew
		? FString::Printf(TEXT("%s. %s It is %s."), *GetSiteName(), ANSI_TO_TCHAR(D.About), *Now)
		: FString::Printf(TEXT("%s. It is %s."), *GetSiteName(), *Now)), bNew ? EQRNote::Good : EQRNote::Plain);
	Visited = FMath::Max(Visited, uint8(1));
	if (QRRemnant::Garrisoned(GetHold()) && (Tally.IsEmpty() || Tally[int32(QRRemnant::ETally::SeenHeld)] == 0)) Note(QRRemnant::ETally::SeenHeld);
	NoteOnMaps(&Who);
}

void AQRRemnantSite::Feel(AQRCharacter& Who, const FVector& At, double Away, float Seconds)
{
	using namespace QRRemnant;
	const float Share = Of(Machine.State).Danger;
	const FPlan* P = Plan.Get();
	if (Share <= 0.0f || !P) return;
	const FDesign& D = Of(GetDesign());
	FPull All;
	const auto Add = [&All](const FPull& More, float By)
	{
		All.Air = FMath::Max(All.Air, More.Air * By);
		All.Taint = FMath::Max(All.Taint, More.Taint * By);
		All.Cold = FMath::Max(All.Cold, More.Cold * By);
		All.Rad = FMath::Max(All.Rad, More.Rad * By);
		All.Heat = FMath::Max(All.Heat, More.Heat * By);
	};
	const float X = float(At.X), Y = float(At.Y);
	const auto Level = [&](int32 Foot) { return FMath::Abs(At.Z - GroundAt(Foot)) < 340.0; };
	if (Away < DeepCm) Add(D.Heart, Share);
	const FSpotAt& Cell = P->Spots[int32(ESpot::Cell)];
	const FSpotAt& Pit = P->Spots[int32(ESpot::Pit)];
	if (Cell.bThere && Level(Cell.Foot) && InRoom(Cell, X, Y)) Add(D.Cell, Share);
	if (Pit.bThere && Level(Pit.Foot) && std::hypot(X - Pit.X, Y - Pit.Y) < PitReach) Add(D.Pit, Share);
	if (Awake(Machine.State))
		for (int32 I = 0; I < P->VentCount; ++I)
			if (VentBlowing(float(SharedClock()), I) && Level(P->Vents[I].Foot)
				&& std::hypot(X - P->Vents[I].X, Y - P->Vents[I].Y) < VentReach)
				All.Heat = FMath::Max(All.Heat, VentHeat);

	FQRDangers What;
	What.Air = All.Air; What.Taint = All.Taint; What.Cold = All.Cold; What.Rad = All.Rad;
	if (Who.Exposure && What.Any()) Who.Exposure->Feel(What, QRRemnantPlace::FeelSeconds);
	if (All.Heat <= 0.0f) return;

	// Heat is felt nowhere else in the game, so it is paid here.
	const bool bEven = Who.Inventory && Who.Inventory->CountItem(TEXT("TEC_THERMAL_STABILIZER")) > 0;
	const float Much = All.Heat * (bEven ? HeatWithStabilizer : 1.0f);
	Who.Survival->DrainHealth(HeatHealth * Much * Seconds);
	Who.Survival->Thirst = FMath::Max(0.0f, Who.Survival->Thirst
		- float(HeatWaterMl * Much * Seconds / QRRemnantPlace::DayWaterMl) * Who.Survival->MaxThirst);
	const double Now = GetWorld()->GetTimeSeconds();
	double& Told = HeatTold.FindOrAdd(&Who, -1000.0);
	if (Much > 0.3f && Now - Told > QRRemnantPlace::WarnAgain)
	{
		Told = Now;
		Who.NotifyHUD(NSLOCTEXT("QR", "RemnantHeat", "The heat here burns you and dries you out. Do not stay long."), EQRNote::Refused);
	}
}

// ── The eye ──────────────────────────────────────────────────────

FVector AQRRemnantSite::EyeWorld() const
{
	const QRRemnant::FPlan* P = Plan.Get();
	return GetActorLocation() + FVector(0.0, 0.0, P ? P->EyeUp + GroundAt(0) : 600.0);
}

bool AQRRemnantSite::EyeSees(const AActor& Who) const
{
	FCollisionQueryParams Query(SCENE_QUERY_STAT(QRRemnantEye), /*bTraceComplex*/ false, &Who);
	Query.AddIgnoredComponent(EyeBall.Get());
	Query.AddIgnoredComponent(StructureMesh.Get());
	if (Core) Query.AddIgnoredComponent(Core.Get());
	FHitResult Hit;
	return !UQRFieldEffects::SmokeBetween(this, EyeWorld(), Who.GetActorLocation()) &&
		!GetWorld()->LineTraceSingleByChannel(Hit, EyeWorld(), Who.GetActorLocation() + FVector(0.0, 0.0, 30.0), ECC_Visibility, Query);
}

void AQRRemnantSite::RunEye(float Seconds)
{
	using namespace QRRemnant;
	const FEye E = QRRoot::EyesRest(GetSettled()) ? FEye{0.0f, 0.0f, 0.0f, 0.0f} : EyeOf(Machine.State);
	const AQRGameMode* Mode = Game();
	const bool bBlind = (Mode && Mode->GetTotalGameHours() < EyeBlindUntil) || UQRFieldEffects::IsDark(this, EyeWorld());
	TArray<AQRCharacter*> Near;
	if (E.Every > 0.0f && !bBlind) PlayersWithin(E.ReachCm, Near);
	if (Near.IsEmpty()) EyeInto = 0.0f;
	else EyeInto += Seconds;
	bool bOpen = !Near.IsEmpty() && EyeIsOpen(E, EyeInto);
	if (bOpen && EyeInto >= E.Every)
	{
		Strike(E.Harm, E.ReachCm);
		EyeInto = 0.0f;
		bOpen = false;
	}
	if (bOpen == bEyeOpen && bBlind == bEyeBlind) return;
	bEyeOpen = bOpen;
	bEyeBlind = bBlind;
	OnRep_Look();
	ForceNetUpdate();
}

void AQRRemnantSite::Strike(float Harm, float ReachCm)
{
	TArray<AQRCharacter*> Near;
	PlayersWithin(ReachCm, Near);
	for (AQRCharacter* Who : Near)
		if (EyeSees(*Who)) Who->Survival->ApplyDamage(Harm, EQRInjuryType::Burn, this);
	// It does not ask whose people they are: awake, a site thins out its garrison.
	for (const TWeakObjectPtr<AQRNPCActor>& Entry : Guards)
	{
		const AQRNPCActor* Guard = Entry.Get();
		if (Guard && Guard->Survival && !Guard->Survival->bIsDead
			&& FVector::DistSquared2D(Guard->GetActorLocation(), GetActorLocation()) <= FMath::Square(ReachCm) && EyeSees(*Guard))
			Guard->Survival->ApplyDamage(Harm, EQRInjuryType::Burn, this);
	}
	++Strikes;
	OnRep_Strikes();
}

float AQRRemnantSite::TakeDamage(float DamageAmount, const FDamageEvent& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
	const float Dealt = Super::TakeDamage(DamageAmount, DamageEvent, EventInstigator, DamageCauser);
	if (!HasAuthority() || DamageAmount <= 0.0f || DamageCauser == this) return Dealt;
	const double Now = GetWorld()->GetTimeSeconds();
	if (Now - HurtAt > 0.3)
	{
		HurtAt = Now;
		Stir(QRRemnant::ECause::Hurt, QRRemnant::KickHurt);
	}
	// Open, the eye can be hurt.
	if (!bEyeOpen || !DamageEvent.IsOfType(FPointDamageEvent::ClassID)) return Dealt;
	const FPointDamageEvent& Point = static_cast<const FPointDamageEvent&>(DamageEvent);
	if (FVector::Dist(Point.HitInfo.ImpactPoint, EyeWorld()) > 130.0) return Dealt;
	EyeHealth -= DamageAmount;
	if (EyeHealth <= 0.0f)
	{
		EyeHealth = QRRemnant::EyeHealth;
		if (const AQRGameMode* Mode = Game()) EyeBlindUntil = Mode->GetTotalGameHours() + QRRemnant::EyeBlindHours;
		TellNear(TEXT("The eye goes dark. It will be hours before it sees again."));
	}
	return Dealt;
}

// ── F ────────────────────────────────────────────────────────────

// In the vault with its slab down: a load does not know what stood open only
// because somebody was beside it. Nobody pays to get out.
bool AQRRemnantSite::ShutIn(QRRemnant::ESpot Spot, const AQRCharacter& By) const
{
	const QRRemnant::FPlan* P = Plan.Get();
	if (Spot != QRRemnant::ESpot::Vault || !P || IsOpen(Spot)) return false;
	const QRRemnant::FSpotAt& S = P->Spots[int32(Spot)];
	const FVector At = Local(By.GetActorLocation());
	return FMath::Abs(At.Z - GroundAt(S.Foot)) < 340.0 && QRRemnant::InRoom(S, float(At.X), float(At.Y));
}

AQRRemnantSite::FOffer AQRRemnantSite::SpotOffer(QRRemnant::ESpot Spot, const AQRCharacter& By) const
{
	using namespace QRRemnant;
	const FString Gap = TEXT("   /   ");
	const FString Name = QRRemnantPlace::Said(SpotName[int32(Spot)]);
	const FDesign& D = Of(GetDesign());
	FOffer Out;
	Out.Spot = Spot;
	if (ShutIn(Spot, By))
	{
		Out.Job = EJob::Feed;
		Out.Text = TEXT("Push the slab up from inside");
		return Out;
	}
	if (IsTaken(Spot)) { Out.Text = Name + TEXT(": empty"); return Out; }
	if (IsOpen(Spot))
	{
		if (Spot == ESpot::Heart && !bAsked)
		{
			Out.Text = TEXT("Heart: open, but nobody knows how to draw out the ") + ThingName(Spot) + TEXT(" (Remnant Interface Protocol)");
			return Out;
		}
		Out.Job = EJob::Search;
		Out.Text = Spot == ESpot::Heart ? TEXT("Draw out the ") + ThingName(Spot) : TEXT("Search the ") + Name;
		const FString Risk = QRRemnantPlace::DangerWords(Spot == ESpot::Cell ? D.Cell : Spot == ESpot::Pit ? D.Pit : FPull());
		if (!Risk.IsEmpty() && Of(GetWake()).Danger > 0.0f) Out.Text += Gap + Risk;
		return Out;
	}
	if (Spot == ESpot::Vault)
	{
		FVector At = GetActorLocation();
		WhereIs(Spot, At);
		const bool bGrid = PowerWithin(CellReachCm, At) > 0;
		bool bCell = false;
		for (const char* Cell : QRWreck::Cells)
			bCell = bCell || (By.Inventory && By.Inventory->CountItem(QRRemnantPlace::Named(Cell)) > 0);
		if (bGrid || bCell)
		{
			Out.Job = EJob::Feed;
			Out.Text = bGrid ? TEXT("Lead power to the slab") : TEXT("Give the slab a battery cell");
			Out.Text += Gap + Name + TEXT(": shut");
		}
		else Out.Text = Name + TEXT(": shut, wants a battery cell or running power close by");
		return Out;
	}
	Out.Text = Spot == ESpot::Heart ? TEXT("Heart: closed. It opens when the site is awake")
		: Name + TEXT(": sealed. It opens only when the site is overclocked");
	return Out;
}

AQRRemnantSite::FOffer AQRRemnantSite::OfferTo(const AQRCharacter* By) const
{
	using namespace QRRemnant;
	FOffer Out;
	Out.Text = StateWords();
	const FPlan* P = Plan.Get();
	if (!By || !P || !bStanding || Raised < P->StoneCount) return Out;
	const FVector At = Local(By->GetActorLocation()), Eyes = Local(By->GetPawnViewLocation());
	const float X = float(At.X), Y = float(At.Y);

	// The spot within reach. Rooms count from inside: not through the wall.
	int32 Best = INDEX_NONE;
	double BestAway = 0.0;
	for (int32 I = 0; I < int32(ESpot::Count); ++I)
	{
		const FSpotAt& S = P->Spots[I];
		if (!S.bThere) continue;
		const double Up = GroundAt(S.Foot), Away = FVector::Dist(Eyes, FVector(S.X, S.Y, S.Z + Up));
		const bool bLevel = FMath::Abs(At.Z - Up) < 340.0;
		const bool bVault = ESpot(I) == ESpot::Vault, bRoom = bVault || ESpot(I) == ESpot::Cell;
		const bool bReach = !bRoom ? Away <= ReachCm : bLevel && (InRoom(S, X, Y) || (bVault && !IsOpen(ESpot::Vault) && AtDoor(S, X, Y)));
		if (bReach && (Best == INDEX_NONE || Away < BestAway)) { Best = I; BestAway = Away; }
	}
	if (NearRelay(*By))
	{
		FVector Relay;
		RelaySpot(Relay);
		if (Best == INDEX_NONE || FVector::Dist(Eyes, Relay) < BestAway) return RelayOffer(*By);
	}
	if (Best != INDEX_NONE)
	{
		Out = SpotOffer(ESpot(Best), *By);
		if (Out.Job != EJob::None || ESpot(Best) != ESpot::Heart) return Out;
	}

	// The thing in the middle.
	if (At.Size2D() > P->BodyReach + QRRemnantPlace::MiddleCm || FMath::Abs(At.Z - GroundAt(0)) > 500.0) return Out;
	const FString Gap = TEXT("   /   ");
	const FString Name = TEXT("the") + GetSiteName().Mid(3);
	const EWake W = GetWake();
	const int32 Known = WordsKnown(GetWorld());
	const int32 Carried = By->Inventory ? By->Inventory->CountItem(TEXT("TEC_LANGUAGE_FRAGMENT")) : 0;
	const bool bSpeak = Known >= WordsToSpeak && SpeakWaits == 0 && (W == EWake::Warm || W == EWake::Active);
	const auto Offer = [&](EJob What, const FString& Text) { FOffer Mine; Mine.Job = What; Mine.Text = Text; return Mine; };
	FOffer Held;
	const bool bHeld = HoldOffer(*By, Held);
	if (bHeld && Held.Job == EJob::Burn) return Held;   // the torch is in the hand
	FOffer Root;
	if (RootOffer(*By, Root)) return Root;
	if (Carried > Known) return Offer(EJob::Read, TEXT("Read the language fragments") + Gap + StateWords());
	// Studying comes first, but what stands in the way of a relay is said all the
	// same, and somebody who crouches with everything for one sets it up at once.
	const bool bRelay = bHeld && Held.Job != EJob::None;
	const FString Next = !bHeld ? FString() : Gap + (!bRelay ? Held.Text : FString(bSpeak ? TEXT("after that a relay can be set up here") : TEXT("crouch to set up a relay")));
	if (bSpeak && (By->bIsCrouched || StudyWaits > 0))
		return Offer(EJob::Speak, TEXT("Speak to ") + Name + Gap + TEXT("it may calm down") + Next);
	if (bRelay && By->bIsCrouched) return Held;
	if (StudyWaits == 0 && W != EWake::Overclock)
		return Offer(EJob::Study, TEXT("Study ") + Name + Gap + QRRemnantPlace::Said(Of(W).Word) + (bSpeak ? Gap + TEXT("crouch to speak to it") : FString()) + Next);
	if (bRelay) return Held;
	if (Best != INDEX_NONE) return Out;   // what the heart says
	if (W == EWake::Overclock) Out.Text = StateWords() + TEXT(", too much goes on to study it");
	else Out.Text = StateWords() + FString::Printf(TEXT(", nothing new to study for %d h"), int32(StudyWaits));
	if (bHeld) Out.Text += Gap + Held.Text;
	return Out;
}

const FQRRemnantWork* AQRRemnantSite::WorkOf(const AQRCharacter* By) const
{
	return Busy.FindByPredicate([By](const FQRRemnantWork& Task) { return Task.Who.Get() == By; });
}

const FQRRemnantWork* AQRRemnantSite::SomebodyAt(const FOffer& What) const
{
	return What.Job == QRRemnant::EJob::None ? nullptr : Busy.FindByPredicate([&What](const FQRRemnantWork& Task)
		{ return Task.Job == uint8(What.Job) && Task.Spot == uint8(What.Spot); });
}

bool AQRRemnantSite::CanInteract_Implementation(AQRCharacter* By) const
{
	if (!By) return false;
	if (WorkOf(By)) return true;
	const FOffer What = OfferTo(By);
	return What.Job != QRRemnant::EJob::None && !SomebodyAt(What);
}

FText AQRRemnantSite::GetInteractPrompt_Implementation(AQRCharacter* By) const
{
	const FQRRemnantWork* Mine = WorkOf(By);
	const FOffer What = Mine ? FOffer() : OfferTo(By);
	const FQRRemnantWork* Task = Mine ? Mine : SomebodyAt(What);
	if (!Task) return FText::FromString(What.Text);
	return FText::FromString((Mine ? FString(TEXT("Stop")) : What.Text) + FString::Printf(TEXT("   /   %s %d %%"),
		QRRemnantPlace::Doing(QRRemnant::EJob(Task->Job)), int32(Task->Percent)));
}

void AQRRemnantSite::Interact_Implementation(AQRCharacter* By)
{
	if (!HasAuthority() || !By) return;
	if (WorkOf(By)) { Stop(By); return; }
	const FOffer What = OfferTo(By);
	if (What.Job != QRRemnant::EJob::None && !SomebodyAt(What)) Begin(By, What);
}

bool AQRRemnantSite::TryStudy(AActor* By, FText& OutMessage)
{
	OutMessage = FText::FromString(OfferTo(Cast<AQRCharacter>(By)).Text);
	return false;
}

void AQRRemnantSite::Begin(AQRCharacter* By, const FOffer& What)
{
	// Two hands, one site.
	for (AQRRemnantSite* Site : QRRemnantPlace::In(GetWorld())) Site->Stop(By);
	FQRRemnantWork& Task = Busy.AddDefaulted_GetRef();
	Task.Who = By;
	Task.Job = static_cast<uint8>(What.Job);
	Task.Spot = static_cast<uint8>(What.Spot);
	Task.HealthThen = By->Survival ? By->Survival->Health : 0.0f;
	ForceNetUpdate();
}

void AQRRemnantSite::Stop(const AQRCharacter* By)
{
	if (Busy.RemoveAll([By](const FQRRemnantWork& Task) { return Task.Who.Get() == By; }) > 0) ForceNetUpdate();
}

// Still there, still whole, and the thing still to be had?
bool AQRRemnantSite::KeepsAt(FQRRemnantWork& Task, const QRRemnant::FPlan& P) const
{
	using namespace QRRemnant;
	const UQRSurvivalComponent* Life = IsValid(Task.Who) ? Task.Who->Survival.Get() : nullptr;
	if (!Life || Life->bIsDead) return false;
	const EJob What = EJob(Task.Job);
	const ESpot Spot = ESpot(Task.Spot);
	const bool bStruck = Task.HealthThen - Life->Health > BlowStops;
	Task.HealthThen = Life->Health;
	if (bStruck) return false;
	const FVector Body = Task.Who->GetActorLocation();
	if (AtRelay(What))
	{
		FVector Relay;
		return RelaySpot(Relay) && FVector::Dist2D(Local(Body), Relay) <= WorkCm;
	}
	if (What == EJob::Answer && !bPushes) return false;
	if (What != EJob::Search && What != EJob::Feed)
		return FVector::Dist2D(Body, GetActorLocation()) <= P.BodyReach + WorkCm + 100.0;
	FVector At;
	if (!WhereIs(Spot, At) || (IsTaken(Spot) && !ShutIn(Spot, *Task.Who)) || (What == EJob::Search) != IsOpen(Spot)) return false;
	return FVector::Dist(Body, At) <= (What == EJob::Feed ? WorkCm + DoorAhead : WorkCm);
}

void AQRRemnantSite::WorkOn(float DeltaTime)
{
	using namespace QRRemnant;
	const FPlan* P = Plan.Get();
	if (!P) { Busy.Reset(); return; }
	for (int32 I = Busy.Num() - 1; I >= 0; --I)
	{
		if (!Busy.IsValidIndex(I)) continue;   // finishing one can end another
		FQRRemnantWork& Task = Busy[I];
		if (!KeepsAt(Task, *P)) { Busy.RemoveAt(I); continue; }
		const EJob What = EJob(Task.Job);
		const ESpot Spot = ESpot(Task.Spot);
		const float Whole = SecondsFor(What, Spot);
		Task.Done += DeltaTime;
		Task.Percent = static_cast<uint8>(FMath::Clamp(FMath::FloorToInt32(Task.Done / Whole * 100.0f), 0, 99));
		if (Task.Done < Whole) continue;
		AQRCharacter* By = Task.Who;
		Busy.RemoveAt(I);
		if (By && By->Inventory) Finish(*By, What, Spot);
	}
}

void AQRRemnantSite::Finish(AQRCharacter& By, QRRemnant::EJob What, QRRemnant::ESpot Spot)
{
	using namespace QRRemnant;
	const AQRGameMode* Mode = Game();
	switch (What)
	{
	case EJob::Search:
	{
		FDrop Drops[MostThings];
		const int32 Count = Fill(GetDesign(), Spot, Seed, Drops);
		TArray<FString> Got;
		for (int32 I = 0; I < Count; ++I)
		{
			if (!Give(By, QRRemnantPlace::Named(Drops[I].Item), Drops[I].Count)) continue;
			const FString Name = QRRemnantPlace::ItemName(Drops[I].Item);
			Got.Add(Drops[I].Count > 1 ? FString::Printf(TEXT("%s x%d"), *Name, Drops[I].Count) : Name);
		}
		if (Got.IsEmpty()) break;
		TakenBits |= QRRemnantPlace::BitOf(Spot);
		OnRep_Look();
		ForceNetUpdate();
		By.NotifyHUD(FText::FromString(TEXT("Taken: ") + FString::Join(Got, TEXT(", ")) + TEXT(".")), EQRNote::Good);
		Stir(ECause::Taken, Spot == ESpot::Heart ? KickHeart : KickSpot);
		break;
	}
	case EJob::Feed:
	{
		FVector At = GetActorLocation();
		WhereIs(Spot, At);
		bool bPaid = ShutIn(Spot, By) || PowerWithin(CellReachCm, At) > 0;
		for (const char* Cell : QRWreck::Cells)
			bPaid = bPaid || By.Inventory->TryRemoveItem(QRRemnantPlace::Named(Cell), 1);
		if (!bPaid) break;
		FedBits |= QRRemnantPlace::BitOf(Spot);
		UpdateOpen();
		By.NotifyHUD(NSLOCTEXT("QR", "RemnantFed", "The slab lifts by itself and stays up."), EQRNote::Good);
		Stir(ECause::Power, KickFed);
		break;
	}
	case EJob::Read:
	{
		const int32 Known = WordsKnown(GetWorld());
		const int32 Carried = By.Inventory->CountItem(TEXT("TEC_LANGUAGE_FRAGMENT"));
		if (Carried <= Known) break;
		Words = static_cast<uint8>(FMath::Min(Carried, 255));
		const float Points = ReadPoints * float(Carried - Known);
		if (Mode && Mode->Research) Mode->Research->AddResearchPoints(Points, EQRResearchFamily::Remnant);
		By.NotifyHUD(FText::FromString(FString::Printf(TEXT("%s (+%d Remnant research)"),
			Carried >= WordsToSpeak ? TEXT("Side by side the marks make sense. You can speak to a site that is awake, to calm it.")
				: TEXT("The marks repeat, but there are too few of them. More fragments, read together, would help."),
			FMath::RoundToInt32(Points))), EQRNote::Good);
		Stir(ECause::Read, KickRead);
		break;
	}
	case EJob::Speak:
	{
		SpokenHours = Mode ? Mode->GetTotalGameHours() : 0.0;
		SpeakWaits = static_cast<uint8>(SpeakEveryHours);
		By.NotifyHUD(FText::FromString(TEXT("You say the marks aloud. ") + GetSiteName() + TEXT(" listens.")), EQRNote::Good);
		Machine.Level = FMath::Max(0.0f, Machine.Level - SpeakCalms);
		Note(ETally::Quieted);
		if (Settle(Machine, Of(GetDesign()))) Changed(ECause::Itself);
		break;
	}
	case EJob::Study: Study(By); break;
	default: FinishHold(By, What); break;
	}
}

bool AQRRemnantSite::Give(AQRCharacter& To, FName ItemId, int32 Count) const
{
	const UQRItemDefinition* Def = UQRItemDefinition::FindById(ItemId);
	if (!Def)
	{
		UE_LOG(LogTemp, Warning, TEXT("[QRRemnant] %s has no item definition: run qr_update"), *ItemId.ToString());
		return false;
	}
	int32 Left = Count;
	if (To.Inventory) To.Inventory->TryAddByDefinition(Def, Count, Left);
	if (Left <= 0) return true;
	FActorSpawnParameters How;
	How.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	if (AQRWorldItem* Drop = GetWorld()->SpawnActor<AQRWorldItem>(AQRWorldItem::StaticClass(),
		To.GetActorLocation() + To.GetActorForwardVector() * 45.0, FRotator::ZeroRotator, How))
		Drop->InitializeFrom(Def, Left);
	return true;
}

void AQRRemnantSite::Study(AQRCharacter& By)
{
	const AQRGameMode* Mode = Game();
	if (!Mode || !Mode->Research) return;
	UQRResearchComponent& Research = *Mode->Research;
	const QRRemnant::EWake W = GetWake();
	const float Points = BaseStudyPoints * QRRemnant::Of(W).Study;
	Research.AddResearchPoints(Points, EQRResearchFamily::Remnant);
	LastStudyGameHour = float(Mode->GetTotalGameHours());
	StudyWaits = static_cast<uint8>(FMath::Clamp(FMath::CeilToInt32(StudyCooldownGameHours), 0, 255));
	if (UQRCodexSubsystem* Journal = GetWorld()->GetSubsystem<UQRCodexSubsystem>())
		Journal->RecordRemnant(GetCodexId(), FText::FromString(GetSiteName()),
			FText::FromString(QRRemnantPlace::Said(QRRemnant::Of(GetDesign()).About)));
	FString Line = FString::Printf(TEXT("Studied %s (+%d Remnant research)."), *GetSiteName(), FMath::RoundToInt32(Points));

	// Studies of a site that is awake walk a fixed ladder (S6-9, slice 6 diff
	// review F6D-2). Each rung is learned as it is handed over, so it comes
	// once a world; after them every such study yields a Proof Token (T1
	// trials spend them), a Data Core (T4 research spends two) and a
	// Voidfilament Strand (sniper rounds).
	if (QRRemnant::Awake(W))
	{
		Note(QRRemnant::ETally::Understood);
		const auto Rung = [&](const TCHAR* Id, const TCHAR* Found) -> bool
		{
			if (Research.IsReferenceKnown(FName(Id))) return false;
			Research.LearnReference(FName(Id));
			Give(By, FName(Id), 1);
			Line += TEXT(" ") + FString(Found);
			return true;
		};
		if (!Rung(TEXT("REF_REMNANT_PRINTHEAD"), TEXT("It lets go of a Remnant Printhead."))
			&& !Rung(TEXT("REF_ENCRYPTED_CORE_CAPSULE"), TEXT("It lets go of an Encrypted Core Capsule."))
			&& !Rung(TEXT("LDR_PROOF_TOKEN"), TEXT("It lets go of a Proof Token.")))
		{
			for (const TCHAR* Id : {TEXT("LDR_PROOF_TOKEN"), TEXT("TEC_DATA_CORE"), TEXT("MAT_VOIDFILAMENT_STRAND")}) Give(By, FName(Id), 1);
			Line += TEXT(" It lets go of a Proof Token, a Data Core and a Voidfilament Strand.");
		}
	}
	By.NotifyHUD(FText::FromString(Line), EQRNote::Good);
	Stir(QRRemnant::ECause::Read, QRRemnant::KickRead);
}

// ── Saved ────────────────────────────────────────────────────────

void AQRRemnantSite::Capture(FQRRemnantSaveData& Out) const
{
	Out.Id = SiteId;
	Out.Wake = static_cast<uint8>(QRRemnant::SavedOf(Machine.State));
	Out.Level = Machine.Level;
	Out.OverLeft = Machine.OverLeft;
	Out.SpentHours = Machine.SpentHours;
	Out.LastHours = LastHours;
	Out.Taken = TakenBits;
	Out.Fed = FedBits;
	Out.Words = Words;
	Out.SpokenHours = SpokenHours;
	Out.EyeHealth = QRRemnant::EyeHealth - EyeHealth;
	Out.EyeBlindUntil = EyeBlindUntil;
	Out.Hold = HeldBy;
	Out.HolderCamp = HolderCamp;
	Out.HolderName = HolderName;
	Out.Guards = GuardsLeft;
	Out.GuardsFull = GuardsFull;
	Out.Relief = Relief;
	Out.ClockHours = Clock.Hours;
	Out.ClockTimes = Clock.Times;
	Out.bWarned = Clock.bWarned;
	Out.Party = Party;
	Out.PartyHours = PartyFor;
	Out.bCore = bRelayCore;
	Out.bStabilizer = bRelayStabilizer;
	Out.bPapers = bPapers;
	Out.bBossGone = bBossGone;
	Out.bBurning = bBurning;
	Out.Tray = Tray;
	Out.TrayHours = TrayInto;
	Out.Tally = Tally;
	Out.RootPart = RootPart;
}

void AQRRemnantSite::Restore(const FQRRemnantSaveData& In)
{
	if (!HasAuthority()) return;
	Busy.Reset();
	Machine.State = QRRemnant::WakeOf(In.Wake);
	Machine.Level = FMath::Clamp(In.Level, 0.0f, 100.0f);
	Machine.OverLeft = FMath::Clamp(In.OverLeft, 0.0f, FMath::Max(QRRemnant::Of(GetDesign()).OverSeconds, QRRemnant::BurnRun));
	Machine.SpentHours = FMath::Clamp(In.SpentHours, 0.0f, QRRemnant::SpentAfter);
	LastHours = In.LastHours;
	TakenBits = In.Taken;
	FedBits = In.Fed;
	Words = In.Words;
	SpokenHours = In.SpokenHours;
	EyeHealth = FMath::Clamp(QRRemnant::EyeHealth - In.EyeHealth, 1.0f, QRRemnant::EyeHealth);
	EyeBlindUntil = In.EyeBlindUntil;
	HeldBy = static_cast<uint8>(FMath::Clamp(int32(In.Hold), 0, int32(QRRemnant::EHold::Count) - 1));
	HolderCamp = In.HolderCamp;
	HolderName = In.HolderName;
	GuardsLeft = FMath::Clamp(In.Guards, 0, QRRemnant::MostGuards);
	GuardsFull = FMath::Clamp(In.GuardsFull, 0, QRRemnant::MostGuards);
	Relief = In.Relief;
	Clock.Hours = FMath::Max(0.0f, In.ClockHours);
	Clock.Times = In.ClockTimes;
	Clock.bWarned = In.bWarned;
	Party = FMath::Clamp(In.Party, 0, QRRemnant::MostGuards);
	PartyFor = In.PartyHours;
	bPartyHere = Party > 0 && !QRRemnant::Garrisoned(GetHold());
	bRelayCore = In.bCore;
	bRelayStabilizer = In.bStabilizer;
	bPapers = In.bPapers;
	bBossGone = In.bBossGone;
	bBurning = In.bBurning;
	Tray = static_cast<uint8>(FMath::Clamp(int32(In.Tray), 0, QRRemnant::TrayHolds));
	TrayInto = In.TrayHours;
	Tally = In.Tally;
	Tally.SetNumZeroed(int32(QRRemnant::ETally::Count));
	RootPart = In.RootPart < uint8(QRRoot::EWay::Count) ? In.RootPart : 0;
	// The story takes hold of it again by itself, if it did before.
	HeldFor = Grip = Settled = 0;
	bPushes = false;
	NoiseOwed = 0.0f;
	Kept = 0;
	HoldAt = -1.0;
	Taking = PointsOwed = 0.0f;
	CallGuardsIn();
	WakeState = EQRRemnantWakeState(QRRemnant::SavedOf(Machine.State));
	Shown = WakeState;   // it did not just change
	UpdateOpen();
	ShowState();
	ForceNetUpdate();
}

void AQRRemnantSite::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AQRRemnantSite, Kind);
	DOREPLIFETIME(AQRRemnantSite, WakeState);
	DOREPLIFETIME(AQRRemnantSite, Seed);
	DOREPLIFETIME(AQRRemnantSite, Ground);
	DOREPLIFETIME(AQRRemnantSite, OpenBits);
	DOREPLIFETIME(AQRRemnantSite, TakenBits);
	DOREPLIFETIME(AQRRemnantSite, HeldBy);
	DOREPLIFETIME(AQRRemnantSite, bEyeOpen);
	DOREPLIFETIME(AQRRemnantSite, bEyeBlind);
	DOREPLIFETIME(AQRRemnantSite, Strikes);
	DOREPLIFETIME(AQRRemnantSite, Busy);
	DOREPLIFETIME(AQRRemnantSite, Words);
	DOREPLIFETIME(AQRRemnantSite, StudyWaits);
	DOREPLIFETIME(AQRRemnantSite, SpeakWaits);
	DOREPLIFETIME(AQRRemnantSite, bAsked);
	DOREPLIFETIME(AQRRemnantSite, Gauge);
	DOREPLIFETIME(AQRRemnantSite, bRelayCore);
	DOREPLIFETIME(AQRRemnantSite, bRelayStabilizer);
	DOREPLIFETIME(AQRRemnantSite, HolderName);
	DOREPLIFETIME(AQRRemnantSite, GuardsUp);
	DOREPLIFETIME(AQRRemnantSite, PartyIn);
	DOREPLIFETIME(AQRRemnantSite, bPartyHere);
	DOREPLIFETIME(AQRRemnantSite, Tray);
	DOREPLIFETIME(AQRRemnantSite, bPapers);
	DOREPLIFETIME(AQRRemnantSite, bBurning);
	DOREPLIFETIME(AQRRemnantSite, Visited);
	DOREPLIFETIME(AQRRemnantSite, RootPart);
	DOREPLIFETIME(AQRRemnantSite, HeldFor);
	DOREPLIFETIME(AQRRemnantSite, Grip);
	DOREPLIFETIME(AQRRemnantSite, bPushes);
	DOREPLIFETIME(AQRRemnantSite, Settled);
}
