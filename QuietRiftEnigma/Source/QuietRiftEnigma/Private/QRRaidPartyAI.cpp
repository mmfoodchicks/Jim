#include "QRRaidPartyAI.h"
#include "QRNPCActor.h"
#include "QRNPCBrainComponent.h"
#include "QRNoise.h"
#include "QRSurvivalComponent.h"
#include "QRFactionCamp.h"
#include "QRCampSimComponent.h"
#include "QRNPCMovement.h"
#include "QRCombatRules.h"
#include "GameFramework/Actor.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "Engine/World.h"
#include "EngineUtils.h"


UQRRaidPartyAI::UQRRaidPartyAI()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickInterval = 0.1f;  // 10 Hz routing
}


void UQRRaidPartyAI::BeginPlay()
{
	Super::BeginPlay();
	SetState(EQRRaidPartyState::Marching);
}


void UQRRaidPartyAI::ApplyExperienceTier(EQRRaidExperienceTier Tier)
{
	ExperienceTier = Tier;

	// Numbers tuned against the CSV's prose ladder so each tier has
	// distinct gameplay feel without spawning bullet sponges:
	//
	//   Inexperienced — loud, slow, hits soft, breaks fast.
	//   Competent     — baseline (unchanged from the ctor defaults).
	//   Veteran       — wide perception, faster march, retreats later,
	//                   hits harder.
	//   Fanatic       — never retreats, fastest, hardest hits.
	switch (Tier)
	{
	case EQRRaidExperienceTier::Inexperienced:
		MarchSpeed        = 180.0f;
		EngageSpeed       = 280.0f;
		PerceptionRadius  = 1100.0f;
		AttackDamage      = 11.0f;
		AttackInterval    = 1.9f;
		RetreatHealthFrac = 0.55f;     // first casualty and they bolt
		break;

	case EQRRaidExperienceTier::Competent:
		// keep ctor defaults
		break;

	case EQRRaidExperienceTier::Veteran:
		MarchSpeed        = 260.0f;
		EngageSpeed       = 380.0f;
		PerceptionRadius  = 2200.0f;   // reads the field
		AttackDamage      = 20.0f;
		AttackInterval    = 1.2f;
		RetreatHealthFrac = 0.18f;     // pushes through casualties
		break;

	case EQRRaidExperienceTier::Fanatic:
		MarchSpeed        = 300.0f;
		EngageSpeed       = 440.0f;
		PerceptionRadius  = 2600.0f;
		AttackDamage      = 24.0f;
		AttackInterval    = 1.0f;
		RetreatHealthFrac = 0.0f;      // does not retreat
		break;
	}
}


void UQRRaidPartyAI::SetState(EQRRaidPartyState NewState)
{
	State = NewState;
	StateTimer = 0.0f;
	BlockedSeconds  = 0.0f;
	SecondsSinceHit = 0.0f;
	if (NewState == EQRRaidPartyState::Dead)
	{
		PrimaryComponentTick.SetTickFunctionEnable(false);
	}
}


void UQRRaidPartyAI::TickComponent(float DeltaTime, ELevelTick TickType,
	FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	AActor* Owner = GetOwner();
	if (!Owner) return;

	StateTimer += DeltaTime;

	// Survival check (backstop -- AQRNPCActor::HandleDied normally gets
	// here first through NotifyOwnerDied).
	if (UQRSurvivalComponent* Surv = Owner->FindComponentByClass<UQRSurvivalComponent>())
	{
		if (Surv->bIsDead && State != EQRRaidPartyState::Dead)
		{
			NotifyOwnerDied();
			return;
		}
		// Hear about every hit and who dealt it. Hooked here, not in
		// BeginPlay: this component is attached after the NPC spawns.
		if (!bHurtHooked && Owner->HasAuthority())
		{
			bHurtHooked = true;
			if (!Surv->PreDamageFilter)
			{
				TWeakObjectPtr<UQRRaidPartyAI> WeakThis(this);
				Surv->PreDamageFilter = [WeakThis](float Amount, AActor* Causer) -> float
				{
					if (UQRRaidPartyAI* Self = WeakThis.Get()) Self->NoteHurtBy(Causer);
					return Amount;
				};
			}
		}
	}

	// Retreat takes priority over engagement when wounded.
	if (State != EQRRaidPartyState::Retreat && ShouldRetreat())
	{
		SetState(EQRRaidPartyState::Retreat);
	}

	switch (State)
	{
	case EQRRaidPartyState::Marching:
	{
		if (AActor* Hostile = ScanForHostile())
		{
			CurrentTarget = Hostile;
			SetState(EQRRaidPartyState::Engage);
			break;
		}
		MoveToward(TargetLocation, MarchSpeed, DeltaTime);
		// If we've reached the target location and no hostiles found,
		// the raid effectively wasted itself — retreat with what we have.
		// 2D distance: MoveToward ground-follows, so a target picked at a
		// different altitude would never satisfy a 3D check. Walled in
		// (no progress for a while) counts the same: the raid must end.
		if (FVector::DistSquared2D(Owner->GetActorLocation(), TargetLocation) < 200.0f * 200.0f ||
			BlockedSeconds > 8.0f)
		{
			SetState(EQRRaidPartyState::Retreat);
		}
		break;
	}
	case EQRRaidPartyState::Engage:
	{
		AActor* T = CurrentTarget.Get();
		if (!T)
		{
			T = ScanForHostile();
			CurrentTarget = T;
		}
		if (!T)
		{
			SetState(EQRRaidPartyState::Marching);
			break;
		}
		// A target that died stops being one (raiders used to keep
		// hitting the dead).
		if (UQRSurvivalComponent* TS = T->FindComponentByClass<UQRSurvivalComponent>())
		{
			if (TS->bIsDead)
			{
				CurrentTarget = nullptr;
				SetState(EQRRaidPartyState::Marching);
				break;
			}
		}
		const FVector Delta = T->GetActorLocation() - Owner->GetActorLocation();
		const float DistSq2D = Delta.SizeSquared2D();
		const UWorld* World = GetWorld();
		const bool bAggro = World && World->GetTimeSeconds() < AggroUntil;
		if (!bAggro && DistSq2D > PerceptionRadius * PerceptionRadius * 1.5f * 1.5f)
		{
			// Lost line of sight — break and march again.
			CurrentTarget = nullptr;
			SetState(EQRRaidPartyState::Marching);
			break;
		}
		// Melee reach is 2D plus a height limit: a pure 3D check never
		// connected with a target above/below 180 cm, and reached
		// through walls sideways.
		const bool bIn2D = DistSq2D <= AttackRadius * AttackRadius;
		if (!bIn2D || FMath::Abs(Delta.Z) > 150.0f)
		{
			MoveToward(T->GetActorLocation(), EngageSpeed, DeltaTime);
			// Out of reach for a long while (target on a roof, behind a
			// wall): give up the raid instead of standing under it forever
			// (M4). Only stalled time counts -- an honest chase across open
			// ground must not send the party home.
			if ((bIn2D || BlockedSeconds > 0.0f) && (SecondsSinceHit += DeltaTime) > 15.0f)
			{
				CurrentTarget = nullptr;
				SetState(EQRRaidPartyState::Retreat);
			}
			break;
		}
		// In attack range.
		AttackTimer -= DeltaTime;
		if (AttackTimer <= 0.0f)
		{
			AttackTimer = AttackInterval;
			// Visual swing: the brain (dormant for movement while this
			// FSM owns the body) still paints anims -- flash the melee.
			if (UQRNPCBrainComponent* Brain = Owner->FindComponentByClass<UQRNPCBrainComponent>())
			{
				Brain->FlashAttack();
			}
			if (UQRSurvivalComponent* TSurv = T->FindComponentByClass<UQRSurvivalComponent>())
			{
				if (T->HasAuthority())
				{
					// Melee wounds bleed — bare ApplyDamage carried no
					// injury type, so raider hits never left a mark.
					TSurv->ApplyDamage(AttackDamage, EQRInjuryType::Bleeding, GetOwner());
					bDealtDamage    = true;
					SecondsSinceHit = 0.0f;
				}
			}
		}
		// Face the target.
		const FVector ToT = (T->GetActorLocation() - Owner->GetActorLocation()).GetSafeNormal2D();
		if (!ToT.IsNearlyZero())
		{
			Owner->SetActorRotation(FRotator(0, ToT.Rotation().Yaw, 0));
		}
		break;
	}
	case EQRRaidPartyState::Retreat:
	{
		MoveToward(CampOrigin, EngageSpeed, DeltaTime);
		// Home (outside the camp mesh), or walled off from home for long
		// enough: either way the raider is done.
		if (FVector::DistSquared2D(Owner->GetActorLocation(), CampOrigin) <
				HomeArriveRadiusCm * HomeArriveRadiusCm ||
			BlockedSeconds > 12.0f)
		{
			ReportReturnedAndDespawn();
		}
		break;
	}
	default: break;
	}
}


bool UQRRaidPartyAI::MoveToward(const FVector& Destination, float Speed, float DeltaTime)
{
	AActor* Owner = GetOwner();
	if (!Owner) return false;

	// Shared ground movement (S4-P7): swept, so raiders no longer walk
	// through walls or climb anything up to ~3.9 m; steps up kerbs and
	// slides along walls. Ignores the source camp so the party can leave
	// it. Blocked time feeds the no-progress timeouts above.
	const EQRNPCMoveResult R = FQRNPCMovement::StepToward(Owner, Destination, Speed, DeltaTime,
		/*AcceptRadiusCm*/ 1.0f, SourceCamp.Get());
	if (R == EQRNPCMoveResult::Blocked) BlockedSeconds += DeltaTime;
	else                                BlockedSeconds = 0.0f;
	return R == EQRNPCMoveResult::Arrived;
}


UQRCampSimComponent* UQRRaidPartyAI::FindSourceSim() const
{
	if (AQRFactionCamp* Camp = Cast<AQRFactionCamp>(SourceCamp.Get()))
	{
		return Camp->Sim;
	}
	if (UWorld* W = GetWorld())
	{
		for (TActorIterator<AQRFactionCamp> It(W); It; ++It)
		{
			if (It->Sim && It->Sim->CampId == SourceCampId) return It->Sim;
		}
	}
	return nullptr;
}


void UQRRaidPartyAI::NotifyOwnerDied()
{
	if (State == EQRRaidPartyState::Dead) return;
	if (!bReported)
	{
		bReported = true;
		if (UQRCampSimComponent* Sim = FindSourceSim())
		{
			Sim->ReportRaiderLost(RaidSerial);
		}
		if (bCampLeader)
		{
			if (AQRFactionCamp* Camp = Cast<AQRFactionCamp>(SourceCamp.Get())) Camp->OnLeaderDied();
		}
	}
	SetState(EQRRaidPartyState::Dead);
}


void UQRRaidPartyAI::NoteHurtBy(AActor* Causer)
{
	AActor* Me = GetOwner();
	if (!Causer || !Me || Causer == Me || Causer->FindComponentByClass<UQRRaidPartyAI>()) return;
	if (State != EQRRaidPartyState::Marching && State != EQRRaidPartyState::Engage) return;
	if (const UWorld* World = GetWorld())
	{
		AggroUntil = World->GetTimeSeconds() + QRCombatRules::RaiderAggroSeconds;
	}
	// Keep a victim already within arm's reach; otherwise turn on the attacker.
	const AActor* Now = CurrentTarget.Get();
	const bool bBusy = Now && State == EQRRaidPartyState::Engage
		&& FVector::DistSquared2D(Now->GetActorLocation(), Me->GetActorLocation()) <= AttackRadius * AttackRadius;
	if (!bBusy) CurrentTarget = Causer;
	if (State == EQRRaidPartyState::Marching) SetState(EQRRaidPartyState::Engage);
}


void UQRRaidPartyAI::ReportReturnedAndDespawn()
{
	if (!bReported)
	{
		bReported = true;
		if (UQRCampSimComponent* Sim = FindSourceSim())
		{
			Sim->ReportRaiderReturned(RaidSerial, bDealtDamage);
		}
	}
	if (AActor* Owner = GetOwner()) Owner->Destroy();
}


void UQRRaidPartyAI::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// Destroyed without a report (a load wiping NPC actors, a level
	// change): the soldier goes back to the garrison, uncredited.
	if (!bReported && State != EQRRaidPartyState::Dead)
	{
		bReported = true;
		if (UQRCampSimComponent* Sim = FindSourceSim())
		{
			Sim->ReturnUnreportedRaider(RaidSerial);
		}
	}
	// Dead, home or pulled: the leader is no longer in the field.
	if (bCampLeader)
	{
		if (AQRFactionCamp* Camp = Cast<AQRFactionCamp>(SourceCamp.Get())) Camp->NoteLeaderLeftField();
	}
	Super::EndPlay(EndPlayReason);
}


AActor* UQRRaidPartyAI::ScanForHostile() const
{
	UWorld* W = GetWorld();
	if (!W) return nullptr;
	AActor* Owner = GetOwner();
	if (!Owner) return nullptr;
	const FVector Loc = Owner->GetActorLocation();
	const float R2 = PerceptionRadius * PerceptionRadius;

	// Players first (unless dead -- respawn-in-place keeps the pawn): the
	// nearest of them. Only the host was ever looked at, so a co-op guest
	// could stand in the middle of a raid untouched.
	APawn* NearestPlayer = nullptr;
	double NearestPlayerD2 = TNumericLimits<double>::Max();
	for (FConstPlayerControllerIterator It = W->GetPlayerControllerIterator(); It; ++It)
	{
		const APlayerController* PC = It->Get();
		APawn* P = PC ? PC->GetPawn() : nullptr;
		if (!P) continue;
		const UQRSurvivalComponent* PS = P->FindComponentByClass<UQRSurvivalComponent>();
		if (PS && PS->bIsDead) continue;
		const double D2 = FVector::DistSquared(P->GetActorLocation(), Loc);
		// A crouch halves how far off they pick somebody out; a run is heard
		// half as far again.
		if (D2 < NearestPlayerD2 && D2 <= FMath::Square(double(QRNoise::NoticedAtCm(P, PerceptionRadius))))
		{
			NearestPlayerD2 = D2;
			NearestPlayer   = P;
		}
	}
	if (NearestPlayer) return NearestPlayer;

	// Villagers next — raids now threaten the colony, not just the
	// player (villagers are killable since the NPC health model landed).
	AActor* Nearest = nullptr;
	float   NearestD2 = R2;
	for (TActorIterator<AQRNPCActor> It(W); It; ++It)
	{
		AQRNPCActor* NPC = *It;
		if (!NPC || NPC == Owner) continue;
		if (NPC->FindComponentByClass<UQRRaidPartyAI>()) continue;   // fellow raider
		if (NPC->IsHidden()) continue;                                // a scout who is away
		if (NPC->Survival && NPC->Survival->bIsDead) continue;
		const float D2 = FVector::DistSquared(NPC->GetActorLocation(), Loc);
		if (D2 <= NearestD2)
		{
			NearestD2 = D2;
			Nearest   = NPC;
		}
	}
	return Nearest;
}


bool UQRRaidPartyAI::ShouldRetreat() const
{
	// Fanatics don't retreat regardless of damage.
	if (ExperienceTier == EQRRaidExperienceTier::Fanatic) return false;
	if (RetreatHealthFrac <= 0.0f) return false;
	if (AActor* Owner = GetOwner())
	{
		if (UQRSurvivalComponent* Surv = Owner->FindComponentByClass<UQRSurvivalComponent>())
		{
			if (Surv->MaxHealth > 0.0f)
			{
				return (Surv->Health / Surv->MaxHealth) < RetreatHealthFrac;
			}
		}
	}
	return false;
}
