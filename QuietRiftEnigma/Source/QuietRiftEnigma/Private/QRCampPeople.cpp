#include "QRCampPeople.h"
#include "QRCampHomeRules.h"
#include "QRCampSimComponent.h"
#include "QRCapitalOutpost.h"
#include "QRCaptiveRules.h"
#include "QRCharacter.h"
#include "QRFactionCamp.h"
#include "QRFactionComponent.h"
#include "QRGameMode.h"
#include "QRGameplayTags.h"
#include "QRNPCActor.h"
#include "QRNPCAppearance.h"
#include "QRNPCBrainComponent.h"
#include "QRNPCMovement.h"
#include "QRSaveTypes.h"
#include "QRSurvivalComponent.h"
#include "QRVanguardColony.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "TimerManager.h"

namespace QRCampFolk
{
	constexpr double SeeCm    = QROutpost::SeeCm;
	constexpr double LeaveCm  = QROutpost::LeaveCm;
	constexpr double UnseenCm = 6000.0;    // nobody comes or goes in plain sight nearer than this
	constexpr double WitnessCm = 2500.0;   // a death this near is noticed whatever killed them
	constexpr float  RunCmS   = 420.0f;
	constexpr double RunSeconds = 40.0;
	constexpr double RunLonger = 180.0;    // while somebody still sees them
	constexpr int32  AtOnce = 16;          // people put in their places in one go

	static bool Alive(const AQRCampPerson* Who)
	{
		return Who && !Who->IsActorBeingDestroyed() && !(Who->Survival && Who->Survival->bIsDead);
	}

	static double PlayerCm(const AQRCampPerson& Who)
	{
		double Least = TNumericLimits<double>::Max();
		for (FConstPlayerControllerIterator It = Who.GetWorld()->GetPlayerControllerIterator(); It; ++It)
			if (const APawn* Pawn = It->Get() ? It->Get()->GetPawn() : nullptr)
				Least = FMath::Min(Least, FVector::Dist2D(Pawn->GetActorLocation(), Who.GetActorLocation()));
		return Least;
	}

	static UQRPostGuardAI* Will(const AQRCampPerson& Who) { return Who.FindComponentByClass<UQRPostGuardAI>(); }
}


UQRCampPeople::UQRCampPeople()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickInterval = 0.5f;
}

void UQRCampPeople::BeginPlay()
{
	Super::BeginPlay();
	if (!GetOwner() || !GetOwner()->HasAuthority()) SetComponentTickEnabled(false);
}

void UQRCampPeople::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (EndPlayReason == EEndPlayReason::Destroyed) PutAway();
	Super::EndPlay(EndPlayReason);
}

AQRFactionCamp* UQRCampPeople::Camp() const { return Cast<AQRFactionCamp>(GetOwner()); }

bool UQRCampPeople::IsConcordat() const
{
	const AQRFactionCamp* Mine = Camp();
	return Mine && Mine->Kind() == QRCamp::Kind::Concordat;
}

bool UQRCampPeople::Night() const
{
	const AQRGameMode* Mode = GetWorld() ? GetWorld()->GetAuthGameMode<AQRGameMode>() : nullptr;
	return Mode && Mode->IsCurrentlyNight();
}

bool UQRCampPeople::LeaderUp() const
{
	const AQRFactionCamp* Mine = Camp();
	return Mine && Mine->IsLeaderHome();
}

bool UQRCampPeople::IsHostile() const
{
	const AQRFactionCamp* Mine = Camp();
	return Mine && !Mine->HasFallen() && (!GetWorld() || GetWorld()->GetTimeSeconds() >= HoldUntil) &&
		QRCampHome::ShootsAtSight(Mine->Kind(), Mine->Stance() == EQRFactionStance::AtWar, IsProvoked(), Mine->OnTerms());
}

int32 UQRCampPeople::FightersLeft() const
{
	const AQRFactionCamp* Mine = Camp();
	if (!Mine || !Mine->Sim || Mine->HasFallen()) return 0;
	const FQRCampState& Now = Mine->Sim->State;
	const int32 Hands = QRCampHome::Idle(Now.Population, Now.MilitaryStrength, Now.DeployedMilitary, LeaderUp(), Mine->HasGateKeeper());
	return QRCampHome::Fighters(Mine->Kind(), Now.MilitaryStrength, Hands) + (LeaderUp() ? 1 : 0);
}

float UQRCampPeople::EdgeCm() const
{
	const AQRFactionCamp* Mine = Camp();
	float Edge = 800.0f;
	if (Mine && Mine->CampMesh && Mine->CampMesh->GetStaticMesh())
		Edge = FMath::Max(Edge, static_cast<float>(Mine->CampMesh->Bounds.BoxExtent.Size2D()));
	return Edge;
}

FVector UQRCampPeople::Ground(const FVector& At) const
{
	FHitResult Hit;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(QRCampGround), false, GetOwner());
	if (GetWorld()->LineTraceSingleByObjectType(Hit, At + FVector(0.0, 0.0, 2000.0), At - FVector(0.0, 0.0, 2500.0),
		FCollisionObjectQueryParams(ECC_WorldStatic), Query)) return Hit.ImpactPoint;
	return At;
}


// ─── The clock ───────────────────────────────────────────────────────

void UQRCampPeople::PassHours(float Hours)
{
	ProvokedHours = FMath::Max(0.0f, ProvokedHours - Hours);
}

void UQRCampPeople::Capture(FQRCampSaveData& Out) const
{
	Out.Provoked = ProvokedHours;
}

void UQRCampPeople::Restore(const FQRCampSaveData& In)
{
	PutAway();
	ProvokedHours = FMath::Max(0.0f, In.Provoked);
}

void UQRCampPeople::PutAway()
{
	for (const TWeakObjectPtr<AQRCampPerson>& One : People)
	{
		AQRCampPerson* Who = One.Get();
		if (QRCampFolk::Alive(Who)) Who->Destroy();
	}
	People.Reset();
	Leader.Reset();
	Foe.Reset();
	bAlarm = false;
	FightStart = 0;
	Told = 0;
	HoldUntil = 0.0;
	bFresh = true;
}


void UQRCampPeople::TickComponent(float DeltaTime, ELevelTick TickType,
	FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	AQRFactionCamp* Mine = Camp();
	UWorld* World = GetWorld();
	const AQRGameMode* Mode = World ? World->GetAuthGameMode<AQRGameMode>() : nullptr;
	if (!Mine || !Mine->Sim || !Mode || Mode->IsWorldBuildActive()) return;
	const double Near = Mine->NearestPlayerCm();
	if (Near > QRCampFolk::LeaveCm)
	{
		if (People.Num() > 0) PutAway();
		return;
	}
	Tidy();
	if (Mine->HasFallen())
	{
		// It fell with some of them still standing about.
		for (const TWeakObjectPtr<AQRCampPerson>& One : People)
		{
			AQRCampPerson* Who = One.Get();
			if (QRCampFolk::Alive(Who) && !Who->bOff) RunOff(*Who);
		}
		return;
	}
	if (const AQRCampPerson* Boss = Leader.Get(); IsConcordat() && !(Told & 1) && !Mine->OnTerms() && QRCampFolk::Alive(Boss) &&
		Near < QRCampHome::HeardCm + 12000.0 && Speak(QRCampHome::ImrieSees, Boss->GetActorLocation())) Told |= 1;
	if (Near >= QRCampFolk::SeeCm) return;
	// A save made at the gate, or a friend already inside: whoever lives here
	// was here all the time, so they stand in their places at once.
	if (bFresh && Near <= QRCampFolk::UnseenCm)
		for (int32 I = 0; I < QRCampFolk::AtOnce; ++I)
		{
			const int32 Before = People.Num();
			SendOut(QRCampFolk::UnseenCm + 1.0);
			if (People.Num() == Before) break;
		}
	bFresh = false;
	SendOut(Near);
}


// Who is still there, what mood they are in, and who has seen somebody.
void UQRCampPeople::Tidy()
{
	AQRFactionCamp* Mine = Camp();
	const double Now = GetWorld()->GetTimeSeconds();
	const bool bHostile = IsHostile();
	AQRCharacter* Seen = nullptr;
	FVector SeenFrom = FVector::ZeroVector;
	for (int32 I = People.Num() - 1; I >= 0; --I)
	{
		AQRCampPerson* Who = People[I].Get();
		if (!QRCampFolk::Alive(Who))
		{
			People.RemoveAtSwap(I);
			continue;
		}
		if (Who->bOff)
		{
			// Inside, or far enough away.
			const bool bIn = !Mine->HasFallen() && FVector::Dist2D(Who->GetActorLocation(), Mine->GetActorLocation()) < EdgeCm() + 160.0;
			if (bIn || (Now > Who->OffUntil && (QRCampFolk::PlayerCm(*Who) > QRCampFolk::UnseenCm || Now > Who->OffUntil + QRCampFolk::RunLonger)))
			{
				Who->Destroy();
				People.RemoveAtSwap(I);
			}
			continue;
		}
		if (Who->bPeaceful == bHostile) Who->bPeaceful = !bHostile;
		UQRPostGuardAI* Will = QRCampFolk::Will(*Who);
		if (!Will) continue;
		Will->bPeaceful = !bHostile;
		if (bHostile && !Seen && Will->State == EQRRaidPartyState::Engage)
		{
			Seen = Cast<AQRCharacter>(Will->Foe());
			SeenFrom = Who->GetActorLocation();
		}
	}
	if (Seen)
	{
		QuietSince = Now;
		RaiseAlarm(Seen, SeenFrom);
	}
	if (!bAlarm) return;

	// A fight is on. Is it still, and have they had enough?
	if (Mine->NearestPlayerCm() < QRCampHome::CalmCm && Seen) QuietSince = Now;
	const FQRCampState& State = Mine->Sim->State;
	if (State.DeployedMilitary <= 0 && QRCampHome::Breaks(Mine->Kind(), FightStart, FightersLeft(), LeaderUp()))
	{
		GiveUp();
		return;
	}
	const AQRCharacter* By = Foe.Get();
	const bool bGone = !By || (By->Survival && By->Survival->bIsDead) ||
		FVector::Dist2D(By->GetActorLocation(), Mine->GetActorLocation()) > QRCampHome::CalmCm;
	if (Now - QuietSince > (bGone ? QRCampHome::CalmSeconds : QRCampHome::CalmSeconds * 4.0))
	{
		bAlarm = false;
		FightStart = 0;
		Foe.Reset();
	}
}


// One a beat: dressing somebody takes a while.
void UQRCampPeople::SendOut(double Near)
{
	AQRFactionCamp* Mine = Camp();
	const FQRCampState& State = Mine->Sim->State;
	const QRCamp::Kind Kind = Mine->Kind();
	const bool bNight = Night(), bUnseen = Near > QRCampFolk::UnseenCm;
	const double Now = GetWorld()->GetTimeSeconds();
	int32 Guards = 0, Walkers = 0;
	AQRCampPerson* Spare = nullptr;
	AQRCampPerson* Idler = nullptr;
	for (const TWeakObjectPtr<AQRCampPerson>& One : People)
	{
		AQRCampPerson* Who = One.Get();
		if (!QRCampFolk::Alive(Who) || Who->bOff) continue;
		if (Who->Part() == AQRCampPerson::EPart::Guard) { ++Guards; Spare = Who; }
		if (Who->Part() == AQRCampPerson::EPart::Walker) { ++Walkers; Idler = Who; }
	}
	const int32 Hands = QRCampHome::Idle(State.Population, State.MilitaryStrength, State.DeployedMilitary, LeaderUp(), Mine->HasGateKeeper());
	const int32 All = QRCampHome::Fighters(Kind, State.MilitaryStrength, Hands);
	const int32 WantGuards = QRCampHome::GuardsUp(Kind, State.MilitaryStrength, All, bNight, bAlarm);
	const int32 WantWalkers = QRCampHome::WalkersUp(Kind, Hands, bNight, bAlarm);

	const FVector Home = Mine->GetActorLocation();
	const float Edge = EdgeCm();
	FVector Colony = FVector::ZeroVector;
	if (const AQRGameMode* Mode = GetWorld()->GetAuthGameMode<AQRGameMode>()) Mode->GetColonyAnchor(Colony);
	const AQRVanguardColony* Capital = nullptr;
	if (IsConcordat())
	{
		const AQRGameMode* Mode = GetWorld()->GetAuthGameMode<AQRGameMode>();
		Capital = Mode ? Mode->VanguardConcordat.Get() : nullptr;
	}
	// The one who leads stands behind the camp as the colony sees it; the
	// Director between his garrison and the capital's doors.
	FVector Back = Capital ? Capital->GetActorLocation() - Home : Home - Colony;
	Back = Back.IsNearlyZero() ? FVector::ForwardVector : Back.GetSafeNormal2D();
	const FVector LeaderSpot = Home + Back * (Edge + 200.0);

	if (!QRCampFolk::Alive(Leader.Get()) && LeaderUp() && (bUnseen || bAlarm))
	{
		AQRCampPerson* Boss = Spawn(AQRCampPerson::EPart::Leader, 0, LeaderSpot, static_cast<float>((-Back).Rotation().Yaw));
		if (!Boss) return;
		Arm(*Boss, LeaderSpot, 260.0f, 1);
		Leader = Boss;
		return;
	}
	if (Guards < WantGuards && Now >= NextOut && (bUnseen || bAlarm))
	{
		if (bAlarm) NextOut = Now + QRCampHome::ReserveSeconds(bNight);
		const int32 Which = Serial++;
		FVector Post = Home;
		float Round = Edge + 420.0f;
		if (Capital && Guards < QRCampHome::ImrieGuards && LeaderUp())
		{
			// His own guard keeps close to him.
			Post = LeaderSpot;
			Round = 420.0f;
		}
		else if (Capital && Which % 2)
		{
			Post = Capital->GetActorLocation();
			Round = static_cast<float>(FMath::Clamp(Capital->GetComponentsBoundingBox(true).GetExtent().Size2D() + 300.0, 900.0, 4500.0));
		}
		float X = 0.0f, Y = 0.0f;
		QROutpost::Beat(Guards, FMath::Max(1, WantGuards), 0, Round, X, Y);
		FVector Spot = Post + FVector(X, Y, 0.0f);
		if (!bUnseen)
		{
			// Out of the door on the side away from whoever is here.
			const AQRCharacter* By = Foe.Get();
			FVector Away = By ? Home - By->GetActorLocation() : Back;
			Away = Away.IsNearlyZero() ? Back : Away.GetSafeNormal2D();
			Spot = Home + Away * (Edge + 140.0);
		}
		AQRCampPerson* Who = Spawn(AQRCampPerson::EPart::Guard, Which, Spot, static_cast<float>((Spot - Post).Rotation().Yaw));
		if (!Who) return;
		Arm(*Who, Post, Round, FMath::Max(1, WantGuards));
		if (AQRCharacter* By = Foe.Get(); bAlarm && By)
			if (UQRPostGuardAI* Will = QRCampFolk::Will(*Who)) Will->HurtBy(By);
		return;
	}
	if (Walkers < WantWalkers && bUnseen)
	{
		const int32 Which = Serial++;
		const FVector Out = FRotator(0.0f, static_cast<float>((Which * 83) % 360), 0.0f).Vector();
		AQRCampPerson* Who = Spawn(AQRCampPerson::EPart::Walker, Which, Home + Out * (Edge + 240.0), static_cast<float>(Out.Rotation().Yaw));
		if (!Who || !Who->Brain) return;
		Who->Brain->WanderRadius = 700.0f;
		// Something to do on the other side by day.
		const FVector Work = Ground(Home + FRotator(0.0f, static_cast<float>((Which * 83 + 70) % 360), 0.0f).RotateVector(FVector::ForwardVector) * (Edge + 260.0));
		Who->Brain->AssignedWorkPost = Work;
		return;
	}
	// Too many for the hour, or for how many are left: in, unseen.
	if (!bAlarm && bUnseen && Guards > WantGuards && Spare) Spare->Destroy();
	else if (!bAlarm && bUnseen && Walkers > WantWalkers && Idler) Idler->Destroy();
}


AQRCampPerson* UQRCampPeople::Spawn(AQRCampPerson::EPart Part, int32 Number, const FVector& Spot, float Yaw)
{
	UWorld* World = GetWorld();
	AQRFactionCamp* Mine = Camp();
	const FTransform Pose(FRotator(0.0f, Yaw, 0.0f), Ground(Spot) + FVector(0.0, 0.0, 100.0));
	AQRCampPerson* Who = World->SpawnActorDeferred<AQRCampPerson>(AQRCampPerson::StaticClass(), Pose, Mine, nullptr,
		ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
	if (!Who) return nullptr;
	Who->Camp = Mine;
	Who->PartId = static_cast<uint8>(Part);
	Who->Number = Number;
	Who->bPeaceful = !IsHostile();
	const FString Camped = Mine->Sim->CampId.ToString();
	// The one who leads has the same face every time.
	const FString Key = Part == AQRCampPerson::EPart::Leader ? FString::Printf(TEXT("leads-%s"), *Camped)
		: FString::Printf(TEXT("camp-%s-%d"), *Camped, Number);
	FQRNPCAppearance Dress;
	Dress.Preset   = QRAppearance::SurvivorPreset();
	Dress.BodyType = Part == AQRCampPerson::EPart::Leader && IsConcordat() ? EQRBodyType::Masculine : QRAppearance::BodyTypeForName(Key);
	Dress.Seed     = QRAppearance::SeedForName(Key);
	if (!QRCamp::Talks(Mine->Kind()) && Part != AQRCampPerson::EPart::Walker) Dress.Uniform = EQRNPCUniform::Raider;
	Who->SetAppearance(Dress);
	Who->DisplayName = Part == AQRCampPerson::EPart::Leader
		? (IsConcordat() ? FText::FromString(ANSI_TO_TCHAR(QRCampHome::ImrieName))
			: FText::Format(NSLOCTEXT("QR", "CampLeaderName", "Leader of {0}"), Mine->DisplayName))
		: FText::FromString(Mine->Title());
	Who->FinishSpawning(Pose);
	if (Who->Faction && IsConcordat()) Who->Faction->FactionTag = QRGameplayTags::Faction_Vanguard;
	FQRNPCMovement::SnapToGround(Who, Mine);
	People.Add(Who);
	return Who;
}


void UQRCampPeople::Arm(AQRCampPerson& Who, const FVector& Post, float RoundCm, int32 Many)
{
	AQRFactionCamp* Mine = Camp();
	const bool bLeads = Who.Part() == AQRCampPerson::EPart::Leader;
	const bool bOwnGuard = IsConcordat() && RoundCm < 500.0f;
	UQRPostGuardAI* Will = NewObject<UQRPostGuardAI>(&Who);
	Will->Post           = Post;
	Will->RoundCm        = RoundCm;
	Will->Number         = Who.Number % FMath::Max(1, Many);
	Will->Many           = Many;
	Will->TargetLocation = Who.GetActorLocation();
	Will->CampOrigin     = Mine->GetActorLocation();
	// Not a raid: the camp counts its dead through this component.
	Will->SourceCampId   = FName(TEXT("CampHome"));
	Will->SourceCamp     = nullptr;
	Will->bPeaceful      = Who.bPeaceful;
	Will->bMarksman      = bLeads || QRCampHome::Shoots(Mine->Kind(), Who.Number);
	TWeakObjectPtr<UQRCampPeople> WeakThis(this);
	TWeakObjectPtr<AQRCampPerson> WeakWho(&Who);
	Will->GaveUp = [WeakThis, WeakWho]()
	{
		if (WeakThis.IsValid() && WeakWho.IsValid()) WeakThis->PutDown(*WeakWho);
	};
	Will->RegisterComponent();
	int32 Tier = static_cast<int32>(Mine->Sim->HomeTier());
	if (IsConcordat()) Tier = FMath::Max(Tier, static_cast<int32>(EQRRaidExperienceTier::Veteran));
	if (bLeads || bOwnGuard) ++Tier;
	Will->ApplyExperienceTier(static_cast<EQRRaidExperienceTier>(FMath::Min(Tier, static_cast<int32>(EQRRaidExperienceTier::Fanatic))));
	Will->MarchSpeed        = QROutpost::StrollCmS;
	Will->RetreatHealthFrac = 0.0f;
	if (bLeads && Who.Survival)
	{
		// Better fed and better covered than the rest.
		Who.Survival->MaxHealth *= 1.5f;
		Who.Survival->Health = Who.Survival->MaxHealth;
	}
}


// ─── A fight ─────────────────────────────────────────────────────────

void UQRCampPeople::Provoke()
{
	ProvokedHours = QRCampHome::ProvokedHours;
}


void UQRCampPeople::Heard(UWorld* World, AActor* By, const FVector& At, float RadiusCm)
{
	AQRCharacter* Player = Cast<AQRCharacter>(By);
	if (!World || !Player || RadiusCm < 2000.0f) return;
	for (TActorIterator<AQRFactionCamp> It(World); It; ++It)
	{
		UQRCampPeople* Folk = It->Folk;
		if (!Folk || Folk->People.IsEmpty() || !Folk->IsHostile()) continue;
		if (FVector::DistSquared2D(It->GetActorLocation(), At) < FMath::Square(double(RadiusCm))) Folk->RaiseAlarm(Player, It->GetActorLocation());
	}
}


void UQRCampPeople::RaiseAlarm(AQRCharacter* By, const FVector& From)
{
	const double Now = GetWorld()->GetTimeSeconds();
	QuietSince = Now;
	if (By) Foe = By;
	if (bAlarm) return;
	bAlarm = true;
	FightStart = FightersLeft();
	NextOut = Now + QRCampHome::ReserveSeconds(Night()) * 0.5;
	for (const TWeakObjectPtr<AQRCampPerson>& One : People)
	{
		AQRCampPerson* Who = One.Get();
		if (!QRCampFolk::Alive(Who) || Who->bOff) continue;
		UQRPostGuardAI* Will = QRCampFolk::Will(*Who);
		if (!Will)
		{
			CallIn(*Who);
			continue;
		}
		Will->bPeaceful = false;
		if (By && FVector::Dist2D(Who->GetActorLocation(), From) < QRCampHome::AlarmCm) Will->HurtBy(By);
	}
	UE_LOG(LogTemp, Log, TEXT("[QRCamp %s] alarm, %d to fight"), *Camp()->Sim->CampId.ToString(), FightStart);
	if (IsConcordat() && QRCampFolk::Alive(Leader.Get()) && !(Told & 2))
	{
		Told |= 3;
		Speak(QRCampHome::ImrieFights, Leader->GetActorLocation());
	}
}


// Whoever carries no gun goes inside.
void UQRCampPeople::CallIn(AQRCampPerson& Who)
{
	Who.bOff = true;
	Who.OffUntil = GetWorld()->GetTimeSeconds() + QRCampFolk::RunSeconds;
	if (!Who.Brain) return;
	Who.Brain->WalkSpeed = QRCampFolk::RunCmS;
	Who.Brain->OrderHold(Camp()->GetActorLocation());
}


void UQRCampPeople::RunOff(AQRCampPerson& Who)
{
	Who.bOff = true;
	Who.bPeaceful = true;
	Who.OffUntil = GetWorld()->GetTimeSeconds() + QRCampFolk::RunSeconds;
	const AQRCharacter* By = Foe.Get();
	FVector Away = Who.GetActorLocation() - (By ? By->GetActorLocation() : Camp()->GetActorLocation());
	Away = Away.IsNearlyZero() ? FVector::ForwardVector : Away.GetSafeNormal2D();
	const FVector To = Who.GetActorLocation() + Away * 40000.0;
	if (UQRPostGuardAI* Will = QRCampFolk::Will(Who)) Will->RunOff(To);
	else if (Who.Brain)
	{
		Who.Brain->WalkSpeed = QRCampFolk::RunCmS;
		Who.Brain->OrderHold(To);
	}
}


void UQRCampPeople::GiveUp()
{
	for (const TWeakObjectPtr<AQRCampPerson>& One : People)
	{
		AQRCampPerson* Who = One.Get();
		if (QRCampFolk::Alive(Who)) RunOff(*Who);
	}
	bAlarm = false;
	FightStart = 0;
	Camp()->DrivenOut(Foe.Get());
	Foe.Reset();
}


void UQRCampPeople::Hurt(AQRCampPerson& Who, AQRCharacter* By)
{
	AQRFactionCamp* Mine = Camp();
	if (!Mine || !By || Mine->HasFallen()) return;
	if (QRCamp::Talks(Mine->Kind())) Mine->EnvoyHurt(By);
	Mine->BreakTerms();
	Provoke();
	HoldUntil = 0.0;
	Foe = By;
	// Whoever is still standing at the next look calls out. A clean shot from
	// the dark is not heard further than the body falls (Lost).
	QuietSince = GetWorld()->GetTimeSeconds();
	TWeakObjectPtr<UQRCampPeople> WeakThis(this);
	TWeakObjectPtr<AQRCampPerson> WeakWho(&Who);
	if (!bAlarm) GetWorld()->GetTimerManager().SetTimerForNextTick([WeakThis, WeakWho]()
	{
		UQRCampPeople* Self = WeakThis.Get();
		const AQRCampPerson* Hit = WeakWho.Get();
		if (Self && QRCampFolk::Alive(Hit)) Self->RaiseAlarm(Self->Foe.Get(), Hit->GetActorLocation());
	});
}


void UQRCampPeople::Lost(AQRCampPerson& Who, AQRCharacter* Killer)
{
	AQRFactionCamp* Mine = Camp();
	if (!Mine || !Mine->Sim || Mine->HasFallen()) return;
	// Whoever ran and was shot in the back still belonged to the camp.
	const bool bLed = Who.Part() == AQRCampPerson::EPart::Leader;
	Mine->Sim->LoseAtHome(Who.Part() == AQRCampPerson::EPart::Guard);
	if (Killer)
	{
		if (QRCamp::Talks(Mine->Kind())) Mine->ChangeTrust(QRCamp::KillTrust);
		else Mine->Sim->ModifyHostility(QRCampHome::HomeLossHeat);
		const AQRGameMode* Mode = GetWorld()->GetAuthGameMode<AQRGameMode>();
		if (IsConcordat() && Mode && Mode->VanguardConcordat) Mode->VanguardConcordat->RaiseHostility(QRCampHome::PostAnger);
	}
	if (bLed)
	{
		Leader.Reset();
		Mine->OnLeaderDied();
	}
	if (!Killer) return;
	Foe = Killer;
	int32 Left = 0;
	bool bSeen = false;
	for (const TWeakObjectPtr<AQRCampPerson>& One : People)
	{
		const AQRCampPerson* Other = One.Get();
		if (Other == &Who || !QRCampFolk::Alive(Other) || Other->bOff) continue;
		if (Other->Part() == AQRCampPerson::EPart::Guard) ++Left;
		bSeen |= FVector::Dist2D(Other->GetActorLocation(), Who.GetActorLocation()) < QRCampFolk::WitnessCm;
	}
	if (bSeen) RaiseAlarm(Killer, Who.GetActorLocation());
	if (IsConcordat() && Left == 0 && QRCampFolk::Alive(Leader.Get()) && !(Told & 4))
	{
		Told |= 4;
		Speak(QRCampHome::ImrieAlone, Leader->GetActorLocation());
	}
}


void UQRCampPeople::PutDown(AQRCampPerson& Who)
{
	AQRFactionCamp* Mine = Camp();
	if (!Mine || !Mine->Sim) return;
	if (Who.Part() != AQRCampPerson::EPart::Leader)
	{
		Mine->Sim->LoseAtHome(true);
		return;
	}
	Leader.Reset();
	Mine->NoteLeaderOut();
	// Theirs to decide, now: the others wait for what comes of it.
	if (IsConcordat() || !QRCamp::Talks(Mine->Kind())) HoldFire(QRCaptive::WaitSeconds);
}


void UQRCampPeople::HoldFire(float Seconds)
{
	HoldUntil = GetWorld()->GetTimeSeconds() + Seconds;
	bAlarm = false;
	FightStart = 0;
	Foe.Reset();
}


// Everybody near enough hears it.
bool UQRCampPeople::Speak(const char* Words, const FVector& From) const
{
	bool bHeard = false;
	const FText Line = FText::FromString(FString(ANSI_TO_TCHAR(QRCampHome::ImrieName)) + TEXT("    /    ") + ANSI_TO_TCHAR(Words));
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		const APlayerController* Controller = It->Get();
		AQRCharacter* Player = Controller ? Cast<AQRCharacter>(Controller->GetPawn()) : nullptr;
		if (Player && FVector::Dist2D(Player->GetActorLocation(), From) < QRCampHome::HeardCm)
		{
			Player->NotifyHUD(Line);
			bHeard = true;
		}
	}
	return bHeard;
}
