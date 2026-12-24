#include "QRRaidPartyAI.h"
#include "QRFieldEffects.h"
#include "QRColonyBoardComponent.h"
#include "QRDefenceDirector.h"
#include "QRDefencePiece.h"
#include "QRFramePiece.h"
#include "QRWildlifeBase.h"
#include "QRInventoryComponent.h"
#include "QRItemDefinition.h"
#include "QRItemInstance.h"
#include "QRNPCActor.h"
#include "QRNPCBrainComponent.h"
#include "QRSurvivalComponent.h"
#include "QRFactionCamp.h"
#include "QRCampSimComponent.h"
#include "QRCaptiveDirector.h"
#include "QRNPCMovement.h"
#include "QRWayfinder.h"
#include "QRStairs.h"
#include "QRCombatRules.h"
#include "CollisionQueryParams.h"
#include "GameFramework/Actor.h"
#include "Engine/HitResult.h"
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
	if (UQRDefenceDirector* Plan = Director()) Plan->Enter(this);
}


UQRDefenceDirector* UQRRaidPartyAI::Director() const
{
	if (!Planner.IsValid()) Planner = UQRDefenceDirector::Get(this);
	return Planner.Get();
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
	BreakSeconds = 0.0f;
	bHomeward = false;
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

	LookTimer -= DeltaTime;
	ShotTimer -= DeltaTime;
	// Called off: nobody here is an enemy any more.
	if (bPeaceful && State == EQRRaidPartyState::Engage)
	{
		CurrentTarget = nullptr;
		SetState(EQRRaidPartyState::Marching);
	}

	// Badly hurt, with nobody of theirs about: is it worth it?
	ThinkTimer -= DeltaTime;
	if (!bThought && !bPeaceful && ThinkTimer <= 0.0f && Owner->HasAuthority() && State != EQRRaidPartyState::Dead)
	{
		ThinkTimer = 0.5f;
		const UQRSurvivalComponent* Life = Owner->FindComponentByClass<UQRSurvivalComponent>();
		UQRCaptiveDirector* Captives = Life && Life->Health < Life->MaxHealth * 0.56f ? UQRCaptiveDirector::Get(this) : nullptr;
		if (Captives && Captives->GivesUp(*this)) return;
	}

	// Retreat takes priority over everything else when wounded.
	if (State != EQRRaidPartyState::Retreat && !bHomeward && ShouldRetreat()) GoHome();

	switch (State)
	{
	case EQRRaidPartyState::Marching: March(DeltaTime); break;
	case EQRRaidPartyState::Engage:   Fight(DeltaTime); break;
	case EQRRaidPartyState::Retreat:  GoOnHome(DeltaTime); break;
	case EQRRaidPartyState::Breaking: BreakIn(DeltaTime); break;
	case EQRRaidPartyState::Looting:  TakeGoods(); break;
	case EQRRaidPartyState::Holding:  Hold(DeltaTime); break;
	default: break;
	}
}


// ─── On the way in ────────────────────────────────────

void UQRRaidPartyAI::StartRoute()
{
	RouteLeg = 0;
	Detours = 0;
	DetourLeft = 0.0f;
	if (State != EQRRaidPartyState::Dead && State != EQRRaidPartyState::Retreat && !bHomeward) SetState(EQRRaidPartyState::Marching);
}


bool UQRRaidPartyAI::IsFoe(const AActor& Who)
{
	const UQRRaidPartyAI* Fighter = Who.FindComponentByClass<UQRRaidPartyAI>();
	return Fighter && !Fighter->bPeaceful;
}


AActor* UQRRaidPartyAI::LookForFight()
{
	if (LookTimer > 0.0f || bPeaceful) return nullptr;
	LookTimer = 0.3f;
	const UQRDefenceDirector* Plan = Director();
	if (!Plan) return nullptr;
	// Whoever is after goods walks past people who keep their distance.
	const bool bBusy = WantsGoods() && ExperienceTier != EQRRaidExperienceTier::Inexperienced;
	const UWorld* World = GetWorld();
	const AActor* Leave = World && World->GetTimeSeconds() < ShunUntil ? Shunned.Get() : nullptr;
	return Plan->NearestVictim(*this, bBusy ? QRDefence::KeepClearCm : PerceptionRadius, Leave, bBusy);
}


bool UQRRaidPartyAI::OnItsFloor(const AActor& Shelf) const
{
	const AActor* Body = GetOwner();
	return Body && QRStairs::SameFloor(Body->GetActorLocation().Z - QRStairs::SoleCm,
		Shelf.GetActorLocation().Z, Shelf.GetComponentsBoundingBox().Max.Z);
}


bool UQRRaidPartyAI::StairsTo(const FVector& There) const
{
	const AActor* Body = GetOwner();
	FVector Step;
	bool bStraight = false;
	return Body && QRStairs::Via(*Body, There, Step, bStraight);
}


bool UQRRaidPartyAI::AtStore() const
{
	const AActor* Shelf = Store.Get();
	const AActor* Body = GetOwner();
	const UWorld* World = GetWorld();
	if (!Shelf || !Body || !World) return false;
	const FVector Here = Body->GetActorLocation();
	const FVector At = Shelf->GetActorLocation();
	if (FVector::DistSquared2D(Here, At) > FMath::Square(800.0) || !OnItsFloor(*Shelf)) return false;
	// An arm's length from its side, whatever its size.
	const FBox Box = Shelf->GetComponentsBoundingBox();
	const FVector Near(FMath::Clamp(Here.X, Box.Min.X, Box.Max.X), FMath::Clamp(Here.Y, Box.Min.Y, Box.Max.Y), Here.Z);
	if (FVector::DistSquared2D(Here, Near) > FMath::Square(130.0)) return false;
	// Not through a wall: that has to come down first, or they take the door.
	FHitResult Hit;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(QRRaidReach), false, Body);
	Query.AddIgnoredActor(Shelf);
	if (!World->LineTraceSingleByChannel(Hit, Here, At + FVector(0, 0, 90), ECC_WorldStatic, Query)) return true;
	const AQRFramePiece* Piece = Cast<AQRFramePiece>(Hit.GetActor());
	return !Piece || Piece->LetsThrough() || !(Piece->Breakable() || Piece->IsFloor());
}


void UQRRaidPartyAI::March(float DeltaTime)
{
	if (AActor* Hostile = LookForFight())
	{
		CurrentTarget = Hostile;
		SetState(EQRRaidPartyState::Engage);
		return;
	}
	const AActor* Body = GetOwner();
	if (WantsGoods() && AtStore())
	{
		SetState(EQRRaidPartyState::Looting);
		return;
	}
	const bool bLast = !Route.IsValidIndex(RouteLeg + 1);
	const FVector Aim = Route.IsValidIndex(RouteLeg) ? Route[RouteLeg] : TargetLocation;
	// Their store is on another floor: the stairs come first, however near it is.
	const bool bStairs = bLast && WantsGoods() && !OnItsFloor(*Store) && StairsTo(Aim);
	if (bStairs && !bClimbed)
	{
		// Going home they come back to this spot first: no stairs lead to a camp far away.
		bClimbed = bInside = true;
		WayOut.Insert(Body->GetActorLocation(), 0);
	}
	MoveToward(Aim, MarchSpeed * Pace(), DeltaTime);
	// 2D distance: MoveToward ground-follows, so a target picked at a
	// different altitude would never satisfy a 3D check.
	// A wall right in front of their store is not there yet either: they break it (Hindered).
	if (!bStairs && FVector::DistSquared2D(Body->GetActorLocation(), Aim) < FMath::Square(bLast ? 200.0 : 90.0)
		&& !(bLast && WantsGoods() && PieceAhead(Aim)))
	{
		if (!bLast)
		{
			bInside |= WayOut.Num() > 0 && FVector::DistSquared2D(Aim, WayOut[0]) < 100.0;
			++RouteLeg;
			Detours = 0;
			DetourLeft = 0.0f;
			return;
		}
		// There, and nobody about: hold the place for the others, take what
		// they came for, or go home with empty hands.
		if (!IsRaiding() || Part == QRDefence::Part::Take || Part == QRDefence::Part::Flank) GiveUpHere();
		else SetState(EQRRaidPartyState::Holding);
		return;
	}
	if (Hindered(Aim, DeltaTime)) GiveUpHere();
}


bool UQRRaidPartyAI::Hindered(const FVector& Aim, float DeltaTime)
{
	const AActor* Body = GetOwner();
	if (!IsRaiding() || !Body) return BlockedSeconds > 8.0f;
	if (DetourLeft > 0.0f)
	{
		DetourLeft = BlockedSeconds > 0.5f ? 0.0f : DetourLeft - DeltaTime;
		return false;
	}
	if (BlockedSeconds < 0.5f) return false;
	if (AQRFramePiece* Piece = PieceAhead(Aim))
	{
		Wall = Piece;
		if (UQRDefenceDirector* Plan = Director()) Plan->NoteHammering(*this, *Piece);
		const bool bBack = State == EQRRaidPartyState::Retreat;
		SetState(EQRRaidPartyState::Breaking);
		bHomeward = bBack;
		return false;
	}
	// A rock, a trunk, a shelf: round it, like everybody else.
	if (Detours < 4)
	{
		++Detours;
		DetourLeft = 12.0f;
		BlockedSeconds = 0.0f;
		QRWayfinder::LookNow(*Body);
		return false;
	}
	return BlockedSeconds > 4.0f;
}


AQRFramePiece* UQRRaidPartyAI::PieceAhead(const FVector& Aim) const
{
	const AActor* Body = GetOwner();
	const UWorld* World = GetWorld();
	if (!Body || !World) return nullptr;
	const FVector From = Body->GetActorLocation();
	const FVector To = From + (Aim - From).GetSafeNormal2D() * 150.0;
	FHitResult Hit;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(QRRaidWallAhead), false, Body);
	if (SourceCamp.IsValid()) Query.AddIgnoredActor(SourceCamp.Get());
	FCollisionResponseParams Answers;
	Answers.CollisionResponse.SetResponse(ECC_Pawn, ECR_Ignore);
	if (!World->SweepSingleByChannel(Hit, From, To, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeSphere(30.0f), Query, Answers)) return nullptr;
	AQRFramePiece* Piece = Cast<AQRFramePiece>(Hit.GetActor());
	return Piece && Piece->Breakable() && !Piece->LetsThrough() ? Piece : nullptr;
}


void UQRRaidPartyAI::GiveUpHere()
{
	UQRDefenceDirector* Plan = Director();
	if (IsRaiding() && Plan)
	{
		if (Plan->NextStore(*this))
		{
			StartRoute();
			return;
		}
		// Those who cover do it from where they can get to.
		if (Part == QRDefence::Part::Cover || Part == QRDefence::Part::Decoy)
		{
			SetState(EQRRaidPartyState::Holding);
			return;
		}
	}
	GoHome();
}


void UQRRaidPartyAI::BreakIn(float DeltaTime)
{
	const AActor* Body = GetOwner();
	AQRFramePiece* Piece = Wall.Get();
	const bool bBack = bHomeward;
	auto GoOn = [this, bBack]()
	{
		SetState(bBack ? EQRRaidPartyState::Retreat : EQRRaidPartyState::Marching);
		Detours = 0;
	};
	if (!Piece || Piece->LetsThrough())
	{
		GoOn();
		return;
	}
	// Somebody stands right there, or has just hurt them. Behind this very
	// wall they are no use: first it has to come down.
	if (!bBack && LookTimer <= 0.0f)
	{
		const UWorld* World = GetWorld();
		LookTimer = 0.3f;
		AActor* Near = CurrentTarget.IsValid() && World && World->GetTimeSeconds() < AggroUntil ? CurrentTarget.Get() :
			Director() ? Director()->NearestVictim(*this, 400.0f, nullptr, true) : nullptr;
		if (Near && !PieceAhead(Near->GetActorLocation()))
		{
			CurrentTarget = Near;
			SetState(EQRRaidPartyState::Engage);
			return;
		}
	}
	FaceTo(Piece->GetActorLocation());
	BreakSeconds += DeltaTime;
	AttackTimer -= DeltaTime;
	if (AttackTimer <= 0.0f)
	{
		AttackTimer = AttackInterval;
		SwingArm();
		UQRColonyBoardComponent::Noise(this, Body->GetActorLocation(), QRDefence::Sound::Blow);
		if (Piece->TakeBlow(QRDefence::Blow(TierOf(ExperienceTier))))
		{
			UQRColonyBoardComponent::Noise(this, Piece->GetActorLocation(), QRDefence::Sound::Breach);
			if (UQRDefenceDirector* Plan = Director()) Plan->NoteBroken(*this, *Piece);
			if (!bBack)
			{
				// The same way back out again.
				const FVector Here = Body->GetActorLocation();
				const FVector Through = (Piece->GetActorLocation() - Here).GetSafeNormal2D();
				if (!bClimbed) WayOut.Reset();
				WayOut.Insert(Here, 0);
				WayOut.Insert(Here + Through * 260.0, 0);
				bInside = true;
			}
			GoOn();
			return;
		}
	}
	// Going in, they lose heart after a while. Going home there is only out.
	if (!bBack && BreakSeconds > QRDefence::BreakSeconds(TierOf(ExperienceTier))) GiveUpHere();
}


void UQRRaidPartyAI::TakeGoods()
{
	UQRDefenceDirector* Plan = Director();
	if (AActor* Hostile = LookForFight())
	{
		CurrentTarget = Hostile;
		SetState(EQRRaidPartyState::Engage);
		return;
	}
	if (!Plan || !AtStore())
	{
		GiveUpHere();
		return;
	}
	FaceTo(Store->GetActorLocation());
	if (StateTimer < QRDefence::LootSeconds(TierOf(ExperienceTier))) return;
	if (Plan->Loot(*this)) GoHome();
	else GiveUpHere();
}


void UQRRaidPartyAI::Hold(float DeltaTime)
{
	if (AActor* Hostile = LookForFight())
	{
		CurrentTarget = Hostile;
		SetState(EQRRaidPartyState::Engage);
		return;
	}
	HeldSeconds += DeltaTime;
	if (Part == QRDefence::Part::Decoy && HeldSeconds > QRDefence::DecoySeconds) GoHome();
}


// ─── Fighting ─────────────────────────────────────────

void UQRRaidPartyAI::LetGoOf(AActor* Target)
{
	Shunned = Target;
	ShunUntil = GetWorld() ? GetWorld()->GetTimeSeconds() + 20.0 : 0.0;
	CurrentTarget = nullptr;
	AggroUntil = 0.0;
	// A guard's own rules send them back to their round (UQRPostGuardAI).
	SetState(IsRaiding() ? EQRRaidPartyState::Marching : EQRRaidPartyState::Retreat);
}


void UQRRaidPartyAI::Fight(float DeltaTime)
{
	AActor* Body = GetOwner();
	AActor* T = CurrentTarget.Get();
	if (!T)
	{
		T = LookForFight();
		CurrentTarget = T;
	}
	UQRSurvivalComponent* TSurv = T ? T->FindComponentByClass<UQRSurvivalComponent>() : nullptr;
	// The dog, or any other animal that bit them.
	AQRWildlifeBase* Beast = Cast<AQRWildlifeBase>(T);
	// A sentry turret that shoots at them.
	AQRDefencePiece* Turret = Cast<AQRDefencePiece>(T);
	// A target that died, or slipped into a shelter, stops being one.
	if (!T || T->IsHidden() || (TSurv && TSurv->bIsDead) || (Beast && (Beast->IsDead() || Beast->IsDown()))
		|| (Turret && !Turret->CanBeHit()))
	{
		CurrentTarget = nullptr;
		SetState(EQRRaidPartyState::Marching);
		return;
	}
	const FVector Delta = T->GetActorLocation() - Body->GetActorLocation();
	const double DistSq2D = Delta.SizeSquared2D();
	const UWorld* World = GetWorld();
	const bool bAggro = World && World->GetTimeSeconds() < AggroUntil;
	const bool bBusy = WantsGoods() && ExperienceTier != EQRRaidExperienceTier::Inexperienced;
	const double Lead = bBusy ? QRDefence::KeepClearCm * 1.6 : PerceptionRadius * 1.5;
	if (!bAggro && DistSq2D > FMath::Square(Lead))
	{
		// Lost line of sight — break and march again.
		CurrentTarget = nullptr;
		SetState(EQRRaidPartyState::Marching);
		return;
	}

	// Two seconds of smoke between them, and they have lost who they were after.
	if (UQRFieldEffects::LostInSmoke(Body, T))
	{
		CurrentTarget = nullptr;
		SetState(EQRRaidPartyState::Marching);
		return;
	}

	// Melee reach is 2D plus a height limit: a pure 3D check never
	// connected with a target above/below 180 cm, and reached
	// through walls sideways.
	const bool bIn2D = DistSq2D <= FMath::Square(double(AttackRadius));
	const bool bAtArm = bIn2D && FMath::Abs(Delta.Z) <= 150.0;
	const UQRDefenceDirector* Plan = Director();
	const bool bOnPost = IsRaiding() && Plan && Plan->PostHeldBy(T) != nullptr;
	const bool bGun = bOnPost || ((bMarksman || (IsRaiding() && Part == QRDefence::Part::Cover)) && DistSq2D > FMath::Square(500.0));
	if (!bAtArm && bGun && Delta.SizeSquared() <= FMath::Square(double(QRDefence::ShotReachCm)))
	{
		FaceTo(T->GetActorLocation());
		if (ShotTimer > 0.0f) return;
		ShotTimer = QRDefence::ShotSeconds * FMath::FRandRange(0.8f, 1.25f);
		if (ShootAt(*T, bOnPost))
		{
			SecondsSinceHit = 0.0f;
			return;
		}
	}
	if (!bAtArm)
	{
		MoveToward(T->GetActorLocation(), EngageSpeed, DeltaTime);
		// A wall between them: through it, as long as they are on a raid.
		if (IsRaiding() && !bOnPost && BlockedSeconds > 0.5f && PieceAhead(T->GetActorLocation()))
		{
			Hindered(T->GetActorLocation(), DeltaTime);
			return;
		}
		// Out of reach for a long while (target on a roof, behind a
		// wall): let go of them instead of standing under it forever
		// (M4). Only stalled time counts -- an honest chase across open
		// ground must not send the party home.
		if ((bIn2D || BlockedSeconds > 0.0f) && (SecondsSinceHit += DeltaTime) > (IsRaiding() ? 8.0f : 15.0f)) LetGoOf(T);
		return;
	}
	// In attack range.
	AttackTimer -= DeltaTime;
	if (AttackTimer <= 0.0f)
	{
		AttackTimer = AttackInterval;
		SwingArm();
		if (TSurv && T->HasAuthority())
		{
			// Melee wounds bleed — bare ApplyDamage carried no
			// injury type, so raider hits never left a mark.
			TSurv->ApplyDamage(AttackDamage, EQRInjuryType::Bleeding, Body);
			bDealtDamage    = true;
			SecondsSinceHit = 0.0f;
		}
		else if (Beast && Beast->HasAuthority())
		{
			Beast->TakeDamage_Wildlife(AttackDamage, Body);
			SecondsSinceHit = 0.0f;
		}
		else if (Turret && Turret->HasAuthority())
		{
			Turret->TakeBlow(QRDefence::Blow(TierOf(ExperienceTier)), Body);
			SecondsSinceHit = 0.0f;
		}
	}
	FaceTo(T->GetActorLocation());
}


bool UQRRaidPartyAI::ShootAt(AActor& Target, bool bOnPost)
{
	AActor* Body = GetOwner();
	const UWorld* World = GetWorld();
	if (!Body || !World) return false;
	const FVector From = Body->GetActorLocation() + FVector(0, 0, 55);
	const FVector To = Target.GetActorLocation() + FVector(0, 0, 45);
	FHitResult Hit;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(QRRaiderShot), false, Body);
	// The railing they stand behind is part of the post, not a wall between.
	if (bOnPost && Director()) Query.AddIgnoredActor(Director()->PostHeldBy(&Target));
	if (World->LineTraceSingleByChannel(Hit, From, To, ECC_Visibility, Query) && Hit.GetActor() != &Target) return false;
	if (UQRFieldEffects::SmokeBetween(Body, From, To)) return false;
	SwingArm();
	UQRColonyBoardComponent::Noise(this, From, QRDefence::Sound::Shot);
	if (FMath::FRand() > QRDefence::ShotChance(TierOf(ExperienceTier))) return true;
	if (UQRSurvivalComponent* Life = Target.FindComponentByClass<UQRSurvivalComponent>())
	{
		Life->ApplyDamage(QRDefence::ShotDamage * (bOnPost ? QRDefence::PostCover : 1.0f), EQRInjuryType::Bleeding, Body);
		bDealtDamage = true;
	}
	else if (AQRWildlifeBase* Beast = Cast<AQRWildlifeBase>(&Target)) Beast->TakeDamage_Wildlife(QRDefence::ShotDamage, Body);
	else if (AQRDefencePiece* Turret = Cast<AQRDefencePiece>(&Target)) Turret->TakeBlow(QRDefence::ShotDamage, Body);
	return true;
}


void UQRRaidPartyAI::SwingArm() const
{
	// Visual swing: the brain (dormant for movement while this FSM owns the
	// body) still paints anims -- flash the melee.
	if (UQRNPCBrainComponent* Brain = GetOwner() ? GetOwner()->FindComponentByClass<UQRNPCBrainComponent>() : nullptr) Brain->FlashAttack();
}


void UQRRaidPartyAI::FaceTo(const FVector& At) const
{
	AActor* Body = GetOwner();
	const FVector To = Body ? (At - Body->GetActorLocation()).GetSafeNormal2D() : FVector::ZeroVector;
	if (!To.IsNearlyZero()) Body->SetActorRotation(FRotator(0, To.Rotation().Yaw, 0));
}


// ─── Home, with or without ────────────────────────────

void UQRRaidPartyAI::GoHome()
{
	HomeLeg = bInside ? 0 : WayOut.Num();
	Detours = 0;
	DetourLeft = 0.0f;
	CurrentTarget = nullptr;
	SetState(EQRRaidPartyState::Retreat);
}


void UQRRaidPartyAI::SendHome()
{
	if (State == EQRRaidPartyState::Dead || State == EQRRaidPartyState::Retreat || bHomeward) return;
	GoHome();
}


void UQRRaidPartyAI::GoOnHome(float DeltaTime)
{
	const AActor* Body = GetOwner();
	const bool bOut = !WayOut.IsValidIndex(HomeLeg);
	const FVector Aim = bOut ? CampOrigin : WayOut[HomeLeg];
	MoveToward(Aim, EngageSpeed * Pace(), DeltaTime);
	const double Away = FVector::DistSquared2D(Body->GetActorLocation(), Aim);
	if (!bOut)
	{
		// Right over it on the floor above is not there yet.
		if (Away < FMath::Square(90.0) && !StairsTo(Aim))
		{
			++HomeLeg;
			bInside = false;
		}
	}
	// Home: outside the camp's own walls.
	else if (Away < FMath::Square(double(HomeArriveRadiusCm)))
	{
		ReportReturnedAndDespawn();
		return;
	}
	// Walled off from home for good: they are done, and so is the sack.
	if (Hindered(Aim, DeltaTime) || BlockedSeconds > 12.0f) TakeOffField();
}


void UQRRaidPartyAI::TakeOffField()
{
	DropSack();
	ReportReturnedAndDespawn();
}


bool UQRRaidPartyAI::WantsGoods() const
{
	return IsRaiding() && Goal != QRDefence::Goal::None && Store.IsValid() && !IsLaden() && !bHomeward
		&& (Part == QRDefence::Part::Take || Part == QRDefence::Part::Flank)
		&& State != EQRRaidPartyState::Dead && State != EQRRaidPartyState::Retreat;
}


float UQRRaidPartyAI::SackKg() const
{
	return Sack ? Sack->GetCurrentWeightKg() : 0.0f;
}


float UQRRaidPartyAI::Pace() const
{
	return QRDefence::LadenPace(SackKg(), TierOf(ExperienceTier));
}


UQRInventoryComponent* UQRRaidPartyAI::OpenSack()
{
	AActor* Body = GetOwner();
	if (Sack || !Body || !Body->HasAuthority()) return Sack;
	Sack = NewObject<UQRInventoryComponent>(Body, TEXT("RaidSack_RT"));
	// Room for one big ship part; how much they really take is the rules' doing.
	Sack->MaxSlots = Sack->BaseSlots = 20;
	Sack->InventoryGridW = Sack->InventoryGridH = 12;
	Sack->MaxCarryWeightKg = Sack->BaseCarryWeightKg = 100.0f;
	Sack->MaxVolumeLiters = Sack->BaseVolumeLiters = 1000.0f;
	Sack->PrimaryComponentTick.bCanEverTick = false;
	Sack->RegisterComponent();
	return Sack;
}


void UQRRaidPartyAI::DropSack()
{
	const AActor* Body = GetOwner();
	if (!Sack || !Body) return;
	TMap<FName, int32> Lost;
	AQRDefencePiece::Scatter(Sack, Body->GetActorLocation(), &Lost);
	UQRDefenceDirector* Plan = Director();
	for (const TPair<FName, int32>& One : Lost) if (Plan) Plan->NoteDropped(*this, One.Key, One.Value);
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
		/*AcceptRadiusCm*/ 1.0f, SourceCamp.Get(), /*StepHeightCm*/ 45.0f, /*bFindWay*/ DetourLeft > 0.0f);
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
		// Before the camp's tally: the last of them closes the report.
		DropSack();
		if (UQRDefenceDirector* Plan = Director()) Plan->NoteLost(*this);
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


void UQRRaidPartyAI::StepDown()
{
	// Their camp is told the same as of a death, except of its leader: that is
	// not decided yet.
	bCampLeader = false;
	NotifyOwnerDied();
	if (GaveUp) GaveUp();
}


void UQRRaidPartyAI::NoteHurtBy(AActor* Causer)
{
	AActor* Me = GetOwner();
	if (!Causer || !Me || Causer == Me || Causer->FindComponentByClass<UQRRaidPartyAI>()) return;
	if (State == EQRRaidPartyState::Dead || State == EQRRaidPartyState::Retreat || bHomeward) return;
	if (bPeaceful)
	{
		bPeaceful = false;
		if (Crossed) Crossed(Causer);
	}
	// Somebody after goods keeps at it under fire from afar or from a post:
	// the others are there to answer that.
	if (WantsGoods() && ExperienceTier != EQRRaidExperienceTier::Inexperienced)
	{
		const UQRDefenceDirector* Plan = Director();
		if (FVector::DistSquared2D(Causer->GetActorLocation(), Me->GetActorLocation()) > FMath::Square(2500.0)
			|| (Plan && Plan->PostHeldBy(Causer))) return;
	}
	if (const UWorld* World = GetWorld())
	{
		AggroUntil = World->GetTimeSeconds() + QRCombatRules::RaiderAggroSeconds;
	}
	// Keep a victim already within arm's reach; otherwise turn on the attacker.
	const AActor* Now = CurrentTarget.Get();
	const bool bBusy = Now && State == EQRRaidPartyState::Engage
		&& FVector::DistSquared2D(Now->GetActorLocation(), Me->GetActorLocation()) <= AttackRadius * AttackRadius;
	if (!bBusy) CurrentTarget = Causer;
	if (State != EQRRaidPartyState::Engage) SetState(EQRRaidPartyState::Engage);
}


void UQRRaidPartyAI::ReportReturnedAndDespawn()
{
	if (!bReported)
	{
		bReported = true;
		const bool bHaul = IsLaden();
		if (bHaul)
		{
			UQRDefenceDirector* Plan = Director();
			for (const UQRItemInstance* Item : Sack->Items)
				if (Item && Item->IsValid() && Plan) Plan->NoteTakenHome(*this, Item->Definition->ItemId, Item->Quantity);
			if (AQRFactionCamp* Camp = Cast<AQRFactionCamp>(SourceCamp.Get())) Camp->TakeIn(*Sack);
		}
		if (UQRCampSimComponent* Sim = FindSourceSim())
		{
			Sim->ReportRaiderReturned(RaidSerial, bDealtDamage || bHaul);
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
	if (Planner.IsValid()) Planner->Leave(this);
	// Dead, home or pulled: the leader is no longer in the field.
	if (bCampLeader)
	{
		if (AQRFactionCamp* Camp = Cast<AQRFactionCamp>(SourceCamp.Get())) Camp->NoteLeaderLeftField();
	}
	Super::EndPlay(EndPlayReason);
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
