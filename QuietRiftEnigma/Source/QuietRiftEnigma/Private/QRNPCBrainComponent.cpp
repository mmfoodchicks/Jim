#include "QRNPCBrainComponent.h"
#include "QRLocomotion.h"
#include "QRMeshFacing.h"
#include "QRNPCColonist.h"
#include "QRCampLife.h"
#include "QRResearchComponent.h"
#include "QRNPCMovement.h"
#include "QRCivilianReactionComponent.h"
#include "QRRaidPartyAI.h"
#include "QRDefenceDirector.h"
#include "QRDefencePiece.h"
#include "QRHaulerComponent.h"
#include "QRStormShelter.h"
#include "QRStairs.h"
#include "QRGameMode.h"
#include "GameFramework/Actor.h"
#include "Components/SkeletalMeshComponent.h"
#include "Animation/AnimSequence.h"
#include "Engine/World.h"
#include "EngineUtils.h"


UQRNPCBrainComponent::UQRNPCBrainComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	// Per-frame movement, 2 Hz planner via accumulator.
	PrimaryComponentTick.TickInterval = 0.0f;
}


void UQRNPCBrainComponent::BeginPlay()
{
	Super::BeginPlay();

	if (AActor* Owner = GetOwner())
	{
		if (bUseSpawnLocationAsHome && HomePosition.IsZero())
		{
			HomePosition = Owner->GetActorLocation();
		}
		if (AssignedWorkPost.IsZero()) AssignedWorkPost = HomePosition;
		if (AssignedBed.IsZero())      AssignedBed      = HomePosition;

		Reaction = Owner->FindComponentByClass<UQRCivilianReactionComponent>();

		// Raiders spawn as AQRNPCActor too -- if a raid FSM is attached
		// the brain yields all movement to it (but keeps driving anims).
		bYieldToRaidAI = Owner->FindComponentByClass<UQRRaidPartyAI>() != nullptr;

		// Force the owner's skeletal mesh into single-node anim mode so
		// PlayAnimation works without an AnimBP. If the mesh slot is
		// empty (designer didn't pick one) we leave it alone -- the
		// caller is responsible; otherwise we'd mask the bug.
		// The NPC's own body first: a dressed villager also carries
		// outfit pieces, which follow this mesh and must not be driven.
		USkeletalMeshComponent* SMC = nullptr;
		if (const AQRNPCActor* NPC = Cast<AQRNPCActor>(Owner)) SMC = NPC->MeshComp;
		if (!SMC) SMC = Owner->FindComponentByClass<USkeletalMeshComponent>();
		if (SMC)
		{
			CachedMesh = SMC;
			SMC->SetAnimationMode(EAnimationMode::AnimationSingleNode);
			if (UAnimSequence* Idle = IdleAnim.LoadSynchronous())
			{
				SMC->PlayAnimation(Idle, /*bLooping*/ true);
			}
		}
		LastFrameLocation = Owner->GetActorLocation();
	}

	CurrentTarget = HomePosition;
}


void UQRNPCBrainComponent::TickComponent(float DeltaTime, ELevelTick TickType,
	FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	StateTimer += DeltaTime;
	if (FlashTimeRemaining > 0.0f)
	{
		FlashTimeRemaining -= DeltaTime;
		if (FlashTimeRemaining <= 0.0f)
		{
			// Overlay finished -- clear the token so the state loop
			// re-selects and resumes its looping sequence.
			LastPlayedAnim = nullptr;
		}
	}

	// Raid FSM owns the body entirely; the brain only paints anims.
	if (bYieldToRaidAI)
	{
		ApplyAnimForState(DeltaTime);
		return;
	}

	ThinkAccumulator += DeltaTime;
	if (ThinkAccumulator >= 0.5f)
	{
		ThinkAccumulator = 0.0f;
		Think();
	}

	// Reaction component owns the body during Flee/Fight/Hide -- skip
	// our movement so we don't fight it for actor transform. We still
	// drive the anim swap so a fleeing NPC plays Walk while the
	// reaction component moves the capsule.
	const UQRHaulerComponent* H = Hauler.Get();
	const bool bHauling = H && H->IsComponentTickEnabled() && H->State != EQRHaulerState::Idle;
	if (State != EQRNPCBrainState::Reacting && !bHauling)
	{
		StepTowardTarget(DeltaTime);
	}
	ApplyAnimForState(DeltaTime);
}


void UQRNPCBrainComponent::FlashAnim(UAnimSequence* Seq, float DurationSec)
{
	if (!Seq) return;
	USkeletalMeshComponent* SMC = CachedMesh.Get();
	if (!SMC) return;
	SMC->PlayAnimation(Seq, /*bLooping*/ false);
	LastPlayedAnim = Seq;
	FlashTimeRemaining = FMath::Max(0.1f, DurationSec);
}


void UQRNPCBrainComponent::FlashAttack()
{
	if (UAnimSequence* Seq = AttackAnim.LoadSynchronous())
	{
		FlashAnim(Seq, FMath::Max(0.5f, Seq->GetPlayLength()));
	}
}


void UQRNPCBrainComponent::PlayIfDifferent(UAnimSequence* Seq)
{
	if (!Seq) return;
	USkeletalMeshComponent* SMC = CachedMesh.Get();
	if (!SMC) return;
	if (LastPlayedAnim.Get() == Seq) return;   // already playing -- don't restart
	SMC->PlayAnimation(Seq, /*bLooping*/ true);
	LastPlayedAnim = Seq;
}


void UQRNPCBrainComponent::ApplyAnimForState(float DeltaSeconds)
{
	USkeletalMeshComponent* SMC = CachedMesh.Get();
	AActor* Owner = GetOwner();
	if (!SMC || !Owner || DeltaSeconds <= 0.0f) return;

	const FVector Now = Owner->GetActorLocation();
	FVector FrameVelocity = (Now - LastFrameLocation) / DeltaSeconds;
	FrameVelocity.Z = 0.0;
	LastFrameLocation = Now;
	// A teleport (spawn, save restore, snap to ground) is not a sprint.
	if (FrameVelocity.SizeSquared() > 2000.0 * 2000.0) FrameVelocity = FVector::ZeroVector;
	SmoothedVelocity = FMath::Lerp(SmoothedVelocity, FrameVelocity,
		1.0 - FMath::Exp(-double(DeltaSeconds) / 0.15));

	// Gait from motion against the facing, with hysteresis: a body pushed
	// backward (shoved, backing away under the reaction component) plays
	// its walk reversed instead of walking forward against its travel.
	QRLocomotion::FGaitInput Gait;
	const FVector Fwd = Owner->GetActorForwardVector();
	Gait.VelX = SmoothedVelocity.X; Gait.VelY = SmoothedVelocity.Y;
	Gait.FwdX = Fwd.X; Gait.FwdY = Fwd.Y;
	Gait.WalkAt = WalkSpeedThreshold;
	Gait.RunAt = RunSpeedThreshold;
	const QRLocomotion::FGaitPick Gaited = QRLocomotion::PickGait(Gait, QRLocomotion::EGait(LastGait));
	LastGait = uint8(Gaited.Gait);
	const float Speed = float(Gaited.Speed);

	// A one-shot overlay (FlashAnim) owns the mesh until its countdown
	// expires; swapping mid-swing would clip the attack pose.
	if (FlashTimeRemaining > 0.0f) return;

	// Resolve target anim from State + Speed. Each lookup falls back
	// to a sensible parent so a sparsely-authored NPC still animates.
	auto Pick = [this](TSoftObjectPtr<UAnimSequence>& Primary,
	                   TSoftObjectPtr<UAnimSequence>& Fallback) -> UAnimSequence*
	{
		if (UAnimSequence* S = Primary.LoadSynchronous()) return S;
		return Fallback.LoadSynchronous();
	};

	UAnimSequence* Target = nullptr;

	// Movement wins over state-loop -- a walking sleeper isn't a thing,
	// but the brain may decide the NPC needs to walk somewhere during
	// the Sleep window if they got displaced. Velocity is the truth.
	if (Gaited.Gait == QRLocomotion::EGait::Run)
	{
		Target = Pick(RunAnim, WalkAnim);
		if (!Target) Target = IdleAnim.LoadSynchronous();
	}
	else if (Gaited.Gait == QRLocomotion::EGait::Walk)
	{
		Target = WalkAnim.LoadSynchronous();
		if (!Target) Target = IdleAnim.LoadSynchronous();
	}
	else
	{
		// Stationary: state-loop drives the pose.
		switch (State)
		{
		case EQRNPCBrainState::Sleep:     Target = Pick(SleepAnim, IdleAnim); break;
		case EQRNPCBrainState::Work:      Target = Pick(WorkAnim,  IdleAnim); break;
		case EQRNPCBrainState::Socialize: Target = Pick(TalkAnim,  IdleAnim); break;
		default:                          Target = IdleAnim.LoadSynchronous(); break;
		}
	}

	bAnimIsWalking = Gaited.Gait != QRLocomotion::EGait::Idle;
	PlayIfDifferent(Target);
	// Reverse the locomotion clip while backing up; everything else plays
	// forward. Set each frame so a direction change mid-clip lands.
	const bool bLoco = Target && Target != IdleAnim.Get() && bAnimIsWalking;
	const float Rate = bLoco && Gaited.bBackward ? -1.f : 1.f;
	if (!FMath::IsNearlyEqual(SMC->GetPlayRate(), Rate)) SMC->SetPlayRate(Rate);
	if (QRMeshFacing::DebugEnabled() && Target)
	{
		const UEnum* States = StaticEnum<EQRNPCBrainState>();
		QRMeshFacing::DrawDebug(Owner, SMC, Target->GetName(), Rate,
			States ? States->GetNameStringByValue(int64(State)) : FString());
	}
}


void UQRNPCBrainComponent::Think()
{
	if (!GetOwner()) return;

	// Raid FSMs attach AFTER spawn (HandleRaidLaunched registers the
	// component post-SpawnActor, i.e. post-BeginPlay), so the BeginPlay
	// probe misses them. Re-probe at think rate until one shows up;
	// raiders never lose the component, so this is a one-way latch.
	if (!bYieldToRaidAI)
	{
		bYieldToRaidAI = GetOwner()->FindComponentByClass<UQRRaidPartyAI>() != nullptr;
		if (bYieldToRaidAI) return;
	}
	if (!Hauler.IsValid())
	{
		Hauler = GetOwner()->FindComponentByClass<UQRHaulerComponent>();
	}

	// Yield to the civilian-reaction FSM whenever it's active.
	if (UQRCivilianReactionComponent* R = Reaction.Get())
	{
		if (R->Mode != EQRCivilianMode::Normal &&
			R->Mode != EQRCivilianMode::AlertCalm)
		{
			if (State != EQRNPCBrainState::Reacting)
			{
				State = EQRNPCBrainState::Reacting;
				StateTimer = 0.0f;
			}
			return;
		}
	}

	// A player's order (follow / wait here) outranks the schedule.
	if (ThinkOrders()) return;

	// Out of reaction? Default state stays Idle/Wander; Schedule
	// promotes to Work / Sleep when the hour matches.
	const bool bNight = IsNightHour();
	const bool bWork  = IsWorkHour();

	// On a round between two depots: on to the next one, at night too, and
	// under a roof while the sky burns (UQRRouteDirector).
	if (const auto* Porter = Cast<AQRNPCColonist>(GetOwner()); Porter && Porter->RoutePace > 0.0f)
	{
		if (ThinkStorm(false)) return;
		State = EQRNPCBrainState::Work;
		CurrentTarget = AssignedWorkPost;
		return;
	}

	// Ill, and there is a sickbed: that is where they are, day and night.
	if (const auto* Patient = Cast<AQRNPCColonist>(GetOwner()); Patient && Patient->bRecruited)
	{
		const UQRCampLife* Care = UQRCampLife::Get(this);
		FVector Cot;
		if (Care && Care->LiesDown(*Patient, Cot))
		{
			State = EQRNPCBrainState::Sleep;
			CurrentTarget = Cot;
			return;
		}
	}

	// A service at the memorial: whoever can stands there with the others.
	if (const auto* Mourner = Cast<AQRNPCColonist>(GetOwner()); Mourner && Mourner->bRecruited)
	{
		const UQRCampLife* Care = UQRCampLife::Get(this);
		FVector Place;
		if (Care && Care->ServiceSpot(*Mourner, Place))
		{
			State = EQRNPCBrainState::Socialize;
			CurrentTarget = Place;
			StateTimer = 0.0f;
			return;
		}
	}

	// A guard with a watch post, or with the night shift, keeps other hours.
	if (auto* Guard = Cast<AQRNPCColonist>(GetOwner()))
	{
		const UQRDefenceDirector* Defence = UQRDefenceDirector::Get(this);
		bool bOut = false;
		FVector Watch = CurrentTarget;
		if (Defence && Defence->KeepsOwnHours(*Guard, bOut, Watch))
		{
			State = bOut ? EQRNPCBrainState::Work : EQRNPCBrainState::Sleep;
			CurrentTarget = bOut ? Watch : AssignedBed;
			return;
		}
	}

	// Worn out by day: to bed until they are fit again (QRWorkdayRules.h).
	const auto* Worker = Cast<AQRNPCColonist>(GetOwner());
	const bool bToBed = bNight || (Worker && Worker->IsSpent());
	if (ThinkStorm(bToBed)) return;
	if (bToBed)
	{
		State = EQRNPCBrainState::Sleep;
		CurrentTarget = AssignedBed;
		return;
	}
	if (bWork)
	{
		State = EQRNPCBrainState::Work;
		CurrentTarget = AssignedWorkPost;
		return;
	}

	// Free hours: to the table, when there is one with a seat for them.
	FVector Chair;
	const UQRCampLife* Life = Worker && Worker->bRecruited ? UQRCampLife::Get(this) : nullptr;
	if (Life && Life->SeatFor(*Worker, Chair))
	{
		State = EQRNPCBrainState::Socialize;
		CurrentTarget = Chair;
		StateTimer = 0.0f;
		return;
	}

	// Day, no schedule slot: idle / wander / socialize loop. Switch
	// states only when arrived (so the NPC actually finishes a leg
	// before re-rolling).
	const float Dist = (CurrentTarget - GetOwner()->GetActorLocation()).Size2D();
	if (Dist <= ArriveRadius || StateTimer > 8.0f)
	{
		const float Roll = FMath::FRand();
		if (Roll < SocializeChance)
		{
			if (AActor* Partner = FindSocialPartner())
			{
				State = EQRNPCBrainState::Socialize;
				CurrentTarget = Partner->GetActorLocation();
				StateTimer = 0.0f;
				return;
			}
		}
		State = EQRNPCBrainState::Wander;
		CurrentTarget = PickWanderPoint();
		StateTimer = 0.0f;
	}
}


bool UQRNPCBrainComponent::ThinkStorm(bool bToBed)
{
	auto* Me = Cast<AQRNPCColonist>(GetOwner());
	if (!Me || !QRStormShelter::IsOn(Me))
	{
		if (Storm != EStorm::None)
		{
			if (Me && Storm == EStorm::Shelter) Me->WorkReport.Reset();
			Storm = EStorm::None;
			StormSpot = FVector::ZeroVector;
			StormTried.Reset();
			bStormCharged = false;
		}
		return false;
	}
	const double Now = GetWorld()->GetTimeSeconds();
	if (Storm == EStorm::None || Now >= NextStormLook || bToBed != bStormBed)
	{
		NextStormLook = Now + 5.0 + GetUniqueID() % 3;
		bStormBed = bToBed;
		const bool bLost = BlockedLegCount != StormLegs;   // no way in there
		if (QRStormShelter::MayStay(*Me, bToBed))
		{
			Storm = EStorm::CarryOn;
			StormSpot = FVector::ZeroVector;
		}
		else if (Storm != EStorm::Shelter || bLost || !QRStormShelter::Roofed(GetWorld(), StormSpot, Me))
		{
			if (Storm == EStorm::Shelter) StormTried.Add(StormSpot);
			FVector Spot;
			if (StormTried.Num() < 4 && QRStormShelter::Find(*Me, StormTried, Spot))
			{
				Storm = EStorm::Shelter;
				StormSpot = Spot;
				StormLegs = BlockedLegCount;
			}
			else
			{
				if (!bStormCharged) QRStormShelter::NoRoof(*Me);
				bStormCharged = true;
				Storm = EStorm::NoRoof;
				StormSpot = FVector::ZeroVector;
			}
		}
	}
	if (Storm != EStorm::Shelter) return false;
	State = bToBed ? EQRNPCBrainState::Sleep : EQRNPCBrainState::Idle;
	StateTimer = 0.0f;
	CurrentTarget = StormSpot;
	Me->WorkReport = StormWords();
	return true;
}


bool UQRNPCBrainComponent::IsUnderway() const
{
	FVector Step;
	bool bStraight = false;
	return GetOwner() && (FVector::DistSquared2D(GetOwner()->GetActorLocation(), CurrentTarget) > FMath::Square(ArriveRadius + 40.0f)
		|| QRStairs::Via(*GetOwner(), CurrentTarget, Step, bStraight));   // under their bed, not in it
}


FString UQRNPCBrainComponent::StormWords() const
{
	if (Storm != EStorm::Shelter || !GetOwner()) return FString();
	return QRStormShelter::Words(GetOwner(), FVector::DistSquared2D(GetOwner()->GetActorLocation(), StormSpot) < FMath::Square(180.0));
}


bool UQRNPCBrainComponent::StepTowardTarget(float DeltaSeconds)
{
	AActor* Owner = GetOwner();
	UWorld* W = GetWorld();
	if (!Owner || !W) return false;
	// Up on a watch post: stay there (UQRDefenceDirector calls them down).
	if (AQRDefencePiece::PostUnder(Owner)) return true;

	// A leg given up recently: stand rather than grind into the wall.
	const float Now = W->GetTimeSeconds();
	if (Now < AbandonedUntil && FVector::DistSquared2D(CurrentTarget, AbandonedTarget) < 100.0f * 100.0f)
	{
		return true;
	}

	// Shared ground movement: steps up kerbs, follows slopes down, slides
	// along walls. The old Z-locked swept move stopped on any 5 cm rise
	// and hovered downhill.
	// A follower jogs to catch up and runs when left far behind, so a
	// walking player doesn't outpace a 1.3 m/s villager.
	float Speed = WalkSpeed;
	if (State==EQRNPCBrainState::Work)
		if (const auto* Worker=Cast<AQRNPCColonist>(Owner))
			// A hunter on the trail jogs.
			Speed*=Worker->TravelRate*(Worker->IsHunting() ? 1.7f : Worker->RoutePace>0.f ? Worker->RoutePace : 1.f)*UQRResearchComponent::ColonyBonus(Worker,FName(TEXT("ColonistPace")));
	if (Storm == EStorm::Shelter) Speed = WalkSpeed * 2.4f;   // nobody strolls through acid rain
	if (FollowLeader.IsValid())
	{
		const float Gap = FVector::Dist2D(Owner->GetActorLocation(), CurrentTarget);
		if      (Gap > 1200.0f) Speed = WalkSpeed * 4.0f;
		else if (Gap >  400.0f) Speed = WalkSpeed * 2.2f;
	}

	const EQRNPCMoveResult R = FQRNPCMovement::StepToward(Owner, CurrentTarget,
		Speed, DeltaSeconds, ArriveRadius);
	if (R == EQRNPCMoveResult::Arrived)
	{
		BlockedSeconds = 0.0f;
		return true;
	}
	if (R == EQRNPCMoveResult::Blocked)
	{
		BlockedSeconds += DeltaSeconds;
		if (BlockedSeconds >= BlockedGiveUpSeconds)
		{
			BlockedSeconds  = 0.0f;
			++BlockedLegCount;
			AbandonedTarget = CurrentTarget;
			AbandonedUntil  = Now + AbandonCooldownSeconds;
			return true;   // treat as arrived: Think re-rolls a wander leg
		}
		return false;
	}
	BlockedSeconds = 0.0f;
	return false;
}


void UQRNPCBrainComponent::OrderFollow(AActor* Leader)
{
	FollowLeader = Leader;
	bHoldOrder   = false;
	StateTimer   = 0.0f;
	Think();   // react now, not on the next 0.5 s think
}


void UQRNPCBrainComponent::OrderHold(const FVector& Where)
{
	FollowLeader.Reset();
	bHoldOrder = true;
	HoldPoint  = Where;
	Think();
}


void UQRNPCBrainComponent::ClearOrders()
{
	FollowLeader.Reset();
	bHoldOrder = false;
	StateTimer = 0.0f;
	CurrentTarget = GetOwner() ? GetOwner()->GetActorLocation() : CurrentTarget;
}


bool UQRNPCBrainComponent::ThinkOrders()
{
	const AActor* Owner = GetOwner();
	if (!Owner) return false;

	if (AActor* Leader = FollowLeader.Get())
	{
		// A dead leader (pawn torn down, or a corpse) ends the order.
		if (Leader->IsActorBeingDestroyed())
		{
			FollowLeader.Reset();
			return false;
		}
		const FVector Me = Owner->GetActorLocation();
		const FVector L  = Leader->GetActorLocation();
		State = EQRNPCBrainState::Wander;
		StateTimer = 0.0f;
		if (FVector::Dist2D(Me, L) > FollowDistanceCm)
		{
			// Aim for a point short of the leader on our side, so the
			// follower stops beside them instead of walking into them.
			const FVector Back = (Me - L).GetSafeNormal2D();
			CurrentTarget = L + Back * (FollowDistanceCm * 0.7f);
		}
		else
		{
			CurrentTarget = Me;   // close enough: stand
		}
		return true;
	}
	if (bHoldOrder)
	{
		State = EQRNPCBrainState::Idle;
		StateTimer = 0.0f;
		CurrentTarget = HoldPoint;
		return true;
	}
	return false;
}


bool UQRNPCBrainComponent::IsWorkHour() const
{
	// A stranger has no colony job. Sending the whole starter village
	// to its default posts (home) parked everyone a minute after dawn.
	// Read live recruitment so joining or loading a save takes effect.
	const AQRNPCColonist* Colonist = Cast<AQRNPCColonist>(GetOwner());
	if (Colonist && !Colonist->bRecruited) return false;

	if (UWorld* W = GetWorld())
	{
		if (AQRGameMode* GM = W->GetAuthGameMode<AQRGameMode>())
		{
			const float P = GM->GetDayProgress();
			return P >= WorkStartFrac && P < WorkEndFrac;
		}
	}
	return false;
}


bool UQRNPCBrainComponent::IsNightHour() const
{
	if (UWorld* W = GetWorld())
	{
		if (AQRGameMode* GM = W->GetAuthGameMode<AQRGameMode>())
		{
			return GM->IsCurrentlyNight();
		}
	}
	return false;
}


FVector UQRNPCBrainComponent::PickWanderPoint() const
{
	const float Ang  = FMath::FRandRange(0.0f, 2.0f * PI);
	const float Dist = FMath::FRandRange(WanderRadius * 0.2f, WanderRadius);
	return HomePosition + FVector(FMath::Cos(Ang) * Dist, FMath::Sin(Ang) * Dist, 0.0f);
}


AActor* UQRNPCBrainComponent::FindSocialPartner() const
{
	UWorld* W = GetWorld();
	AActor* Owner = GetOwner();
	if (!W || !Owner) return nullptr;

	AActor* Best = nullptr;
	float BestDistSq = SocialRangeCm * SocialRangeCm;
	const FVector MyLoc = Owner->GetActorLocation();

	for (TActorIterator<AActor> It(W); It; ++It)
	{
		AActor* A = *It;
		if (!A || A == Owner || A->IsHidden()) continue;   // hidden = out scouting
		if (!A->FindComponentByClass<UQRNPCBrainComponent>()) continue;
		const float D2 = FVector::DistSquared(MyLoc, A->GetActorLocation());
		if (D2 < BestDistSq)
		{
			BestDistSq = D2;
			Best = A;
		}
	}
	return Best;
}
