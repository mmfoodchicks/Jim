#include "QRCivilianReactionComponent.h"
#include "QRFieldEffects.h"
#include "QRColonyBoardComponent.h"
#include "QRDefenceDirector.h"
#include "QRDefencePiece.h"
#include "QRDefenceRules.h"
#include "QRGameMode.h"
#include "QRGameState.h"
#include "QRSky.h"
#include "QRSurvivalComponent.h"
#include "QRInventoryComponent.h"
#include "QRItemInstance.h"
#include "QRItemDefinition.h"
#include "QRLeaderComponent.h"
#include "QRPredatorDirector.h"
#include "QRRaidPartyAI.h"
#include "QRNPCActor.h"
#include "QRNPCBrainComponent.h"
#include "QRNPCMovement.h"
#include "QRNPCColonist.h"
#include "QRPeople.h"
#include "QRCampLife.h"
#include "QRStrainRules.h"
#include "QRArmoryRackActor.h"
#include "QRColonyStateComponent.h"
#include "QRResearchComponent.h"
#include "QRWeaponComponent.h"
#include "QRWildlifeAIController.h"
#include "QRWildlifeBase.h"
#include "GameFramework/GameStateBase.h"
#include "Misc/Crc.h"
#include "GameFramework/Actor.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "UObject/Package.h"

namespace QRMilitia
{
	// What a gun fires and how much goes in, read from the weapon's own setup.
	struct FGun { FName Round; int32 Mag = 10; float NoiseCm = 0.0f; bool bShoots = false; bool bLoud = false; };
	static const FGun& Known(FName WeaponId)
	{
		static TMap<FName, FGun> Read;
		if (const FGun* Have = Read.Find(WeaponId)) return *Have;
		FGun Made;
		if (UQRWeaponComponent* Bench = NewObject<UQRWeaponComponent>(GetTransientPackage()))
		{
			Bench->ConfigureForWeaponId(WeaponId);
			Made.Round = Bench->AmmoItemId;
			Made.Mag = FMath::Max(1, Bench->MagazineCapacity);
			Made.bShoots = !Made.Round.IsNone();      // a bow does as well
			Made.bLoud = UQRWeaponComponent::IsFirearmId(WeaponId);
			if (Made.bLoud) Made.NoiseCm = Bench->GetNoiseRadiusMeters() * 100.0f;
		}
		return Read.Add(WeaponId, Made);
	}
	static bool IsWeapon(const UQRItemInstance* Item)
	{
		return Item && Item->IsValid() && Item->Definition->Category == EQRItemCategory::Weapon && !Item->IsBroken();
	}
	// Somebody whose own side this is not: a refugee at the gate, an envoy.
	static bool BelongsHere(const AActor* Who)
	{
		const AQRNPCColonist* Person = Cast<AQRNPCColonist>(Who);
		return Person && Person->bRecruited;
	}
}


UQRCivilianReactionComponent::UQRCivilianReactionComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickInterval = 0.25f;  // 4 Hz is plenty
}


void UQRCivilianReactionComponent::EndPlay(const EEndPlayReason::Type Reason)
{
	// Despawned mid-fight: the kit goes back on the rack.
	ReleaseArmoryKit();
	LeaveShelter();
	Super::EndPlay(Reason);
}


UQRDefenceDirector* UQRCivilianReactionComponent::Director() const
{
	if (!Planner.IsValid()) Planner = UQRDefenceDirector::Get(this);
	return Planner.Get();
}


bool UQRCivilianReactionComponent::AtMountedGun() const
{
	// It aims at raiders only: against an animal they need something of their own.
	const AQRDefencePiece* Post = !bFromBeast && Director() ? Director()->PostHeldBy(GetOwner()) : nullptr;
	return Post && Post->IsGun() && Post->GunNow() == QRDefence::GunState::Ready;
}


void UQRCivilianReactionComponent::DecideReaction(const FVector& ThreatLocation)
{
	AActor* Owner = GetOwner();
	if (!Owner) return;

	const float Morale = GetMorale();
	if (GetHealthFraction() < FleeHealthThreshold || Morale < FleeMoraleThreshold)
	{
		EnterMode(EQRCivilianMode::Flee, ThreatLocation);
		return;
	}
	if (Morale >= FightMoraleThreshold)
	{
		// Brave enough to fight -- but only with a weapon. Colonists carry
		// none, so they run to a weapon rack first (S4-P6).
		if (IsArmed() || AtMountedGun())
		{
			EnterMode(EQRCivilianMode::Fight, ThreatLocation);
			return;
		}
		if (AQRArmoryRackActor* Rack = AQRArmoryRackActor::FindNearestWithKit(
			GetWorld(), Owner->GetActorLocation(), ArmorySearchRadiusCm))
		{
			EnterMode(EQRCivilianMode::Fight, ThreatLocation);
			TargetRack = Rack;
			return;
		}
		// Ready to fight, and nothing to do it with: the report says so.
		if (Director() && QRMilitia::BelongsHere(Owner)) Director()->NoteNoKit(*Owner);
	}
	EnterMode(EQRCivilianMode::Hide, ThreatLocation);
}


void UQRCivilianReactionComponent::EnterMode(EQRCivilianMode NewMode, FVector ThreatLocation)
{
	const UQRDefenceDirector* Plan = Director();
	if (Mode == EQRCivilianMode::Fight && NewMode != EQRCivilianMode::Fight)
	{
		// A guard still on watch keeps the gun until the shift ends.
		const bool bOnWatch = NewMode == EQRCivilianMode::Normal && Plan && Plan->PostOf(GetOwner());
		if (!bOnWatch) ReleaseArmoryKit();
	}
	LeaveShelter();
	bDrill = false;
	if (NewMode == EQRCivilianMode::Hide || NewMode == EQRCivilianMode::Flee)
		if (AQRDefencePiece* Post = Plan ? Plan->PostHeldBy(GetOwner()) : nullptr) Post->StepDown();
	const bool bWasReacting = (Mode != EQRCivilianMode::Normal && Mode != EQRCivilianMode::AlertCalm);
	Mode = NewMode;
	LastThreatLocation = ThreatLocation;
	bNoLineOfFire = false;
	StateTimer = 0.0f;
	SecondsSinceThreat = 0.0f;
	BlockedSeconds = 0.0f;
	TargetRack = nullptr;
	RoundsFrom = nullptr;
	if (Mode == EQRCivilianMode::Fight) bToldDry = false;
	if (Mode == EQRCivilianMode::Hide || Mode == EQRCivilianMode::Flee) ChooseShelter();

	// Reacting moves the body every tick: 4 Hz steps read as teleport
	// hops at run speed. Back to the cheap 4 Hz scan when calm.
	const bool bReacting = (Mode != EQRCivilianMode::Normal && Mode != EQRCivilianMode::AlertCalm);
	if (bReacting != bWasReacting)
	{
		SetComponentTickInterval(bReacting ? 0.0f : 0.25f);
	}
}


void UQRCivilianReactionComponent::ReleaseArmoryKit()
{
	if (bHasKit)
	{
		if (AQRArmoryRackActor* Rack = HeldKitRack.Get())
		{
			// Its magazine goes back with it, loose rounds to where rounds lie. A
			// rack keeps good rounds only.
			const int32 Loose = KitLoad.IsNone() ? Rack->ReturnKit(KitRounds) : Rack->ReturnKit(0) + KitRounds;
			if (Loose > 0 && Director()) Director()->PutBackRounds(RoundsKind(), Loose, Rack->GetActorLocation(), KitLoad);
		}
	}
	bHasKit = false;
	KitRounds = 0;
	HeldKitRack = nullptr;
	// Somebody who died of their wounds inside a shelter is found at its door.
	const AQRNPCActor* Me = Cast<AQRNPCActor>(GetOwner());
	if (bAtShelter && Me && Me->Survival && Me->Survival->bIsDead) LeaveShelter();
}


bool UQRCivilianReactionComponent::TakeKit(AQRArmoryRackActor& Rack)
{
	if (!Rack.CheckOutKit(&KitRounds)) return false;
	KitLoad     = NAME_None;
	bHasKit     = true;
	SinceReload = 0;
	ReloadLeft  = 0.0f;
	HeldKitRack = &Rack;
	TargetRack  = nullptr;
	return true;
}


bool UQRCivilianReactionComponent::ReadyForWatch(FVector& OutRack)
{
	const AActor* Me = GetOwner();
	if (!Me || !GetWorld() || bHasKit || IsArmed()) return true;
	// A rack nobody can get to must not keep the post empty.
	const double Now = GetWorld()->GetTimeSeconds();
	if (Now - RackAsked > 30.0) RackSince = Now;
	RackAsked = Now;
	if (Now - RackSince > 90.0) return true;
	AQRArmoryRackActor* Rack = AQRArmoryRackActor::FindNearestWithKit(GetWorld(), Me->GetActorLocation(), ArmorySearchRadiusCm);
	if (!Rack) return true;
	OutRack = Rack->GetActorLocation();
	return FVector::DistSquared2D(Me->GetActorLocation(), OutRack) <= FMath::Square(Rack->GrabRadiusCm) && TakeKit(*Rack);
}


bool UQRCivilianReactionComponent::TickArmoryRun(float DeltaTime)
{
	AActor* Owner = GetOwner();
	if (!Owner) return false;
	if (bHasKit || IsArmed() || AtMountedGun()) return true;

	AQRArmoryRackActor* Rack = TargetRack.Get();
	if (!Rack || Rack->GetKitsAvailable() <= 0)
	{
		// The rack emptied (other fighters) or vanished on the way: the
		// next one in range, else hide.
		Rack = AQRArmoryRackActor::FindNearestWithKit(GetWorld(), Owner->GetActorLocation(), ArmorySearchRadiusCm);
		if (!Rack)
		{
			EnterMode(EQRCivilianMode::Hide, LastThreatLocation);
			return false;
		}
		TargetRack = Rack;
	}
	if (AQRDefencePiece* Post = Director() ? Director()->PostHeldBy(Owner) : nullptr) Post->StepDown();

	const EQRNPCMoveResult R = FQRNPCMovement::StepToward(
		Owner, Rack->GetActorLocation(), FleeSpeed, DeltaTime, Rack->GrabRadiusCm);
	if (R == EQRNPCMoveResult::Arrived)
	{
		if (TakeKit(*Rack)) return true;
		TargetRack = nullptr;   // taken just now: re-pick next tick
		return false;
	}

	// Walled off from the rack: hide instead of running in place.
	BlockedSeconds = (R == EQRNPCMoveResult::Blocked) ? BlockedSeconds + DeltaTime : 0.0f;
	if (BlockedSeconds > 4.0f)
	{
		EnterMode(EQRCivilianMode::Hide, LastThreatLocation);
	}
	return false;
}


void UQRCivilianReactionComponent::TickComponent(float DeltaTime, ELevelTick TickType,
	FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	StateTimer += DeltaTime;
	SecondsSinceThreat += DeltaTime;

	AActor* Owner = GetOwner();
	if (!Owner) return;
	// The server decides and moves; a guest's copy only watched its own
	// timers and pushed the body about between updates.
	if (!Owner->HasAuthority()) return;

	// Raiders are AQRNPCActors too and carry this component: a raider
	// must not flee / hide from its own side (S4-P10).
	if (Owner->FindComponentByClass<UQRRaidPartyAI>()) return;

	// Out on a trip, off the map: the raid passes them by. Somebody inside a
	// safe room is hidden as well, and does count.
	if (Owner->IsHidden() && !bAtShelter) return;
	const UQRDefenceDirector* Plan = Director();
	if (!Plan) return;

	const bool bCalm = (Mode == EQRCivilianMode::Normal || Mode == EQRCivilianMode::AlertCalm);

	// Threat scan, ~1 Hz (S4-P5). Calm: a raider inside TriggerRadiusCm
	// starts a reaction. Reacting: keep the threat position fresh (twice
	// the radius, so a fleeing villager doesn't lose track at once).
	ScanCooldown -= DeltaTime;
	if (ScanCooldown <= 0.0f)
	{
		ScanCooldown = 1.0f;
		// A guard who has studied their rounds sees trouble from farther off.
		const AQRNPCColonist* Watch = Cast<AQRNPCColonist>(Owner);
		const float Sight = QRSky::SeenCm(this, TriggerRadiusCm * (Watch && Watch->ColonistRole == EQRNPCRole::Guard
			? UQRResearchComponent::ColonyBonus(this, FName(TEXT("PatrolDetectionRadius"))) : 1.0f));
		AActor* Raider = Plan->NearestRaider(Owner->GetActorLocation(), bCalm ? Sight : Sight * 2.0f);
		// The watch has rung the alarm: everybody who lives here acts on it,
		// as long as the raid is anywhere near them.
		if (!Raider && Plan->IsAlarm() && QRMilitia::BelongsHere(Owner)) Raider = Plan->NearestRaider(Owner->GetActorLocation(), QRDefence::AlarmReachCm);
		// No people: an animal, then.
		const bool bPeople = Raider != nullptr;
		if (!Raider) Raider = NearestBeast(bCalm ? 1.0f : 2.0f);
		if (Raider)
		{
			bFromBeast = !bPeople && (bCalm || bFromBeast);   // once it was a raid, it stays one
			LastThreatLocation = Raider->GetActorLocation();
			SecondsSinceThreat = 0.0f;
			if (bCalm || bDrill)
			{
				bDrill = false;
				DecideReaction(LastThreatLocation);
				return;
			}
		}
		else if (bCalm && !bDrill && Plan->IsDrill()) JoinDrill();
	}

	switch (Mode)
	{
	case EQRCivilianMode::Flee:
	{
		if (TickShelter(DeltaTime)) break;
		// Run straight away from the threat until well clear of it.
		FVector Away = Owner->GetActorLocation() - LastThreatLocation;
		Away.Z = 0.0f;
		if (!Away.IsNearlyZero() && Away.SizeSquared() < FMath::Square(bFromBeast ? QRPressure::RunFromCm : TriggerRadiusCm * 2.0f))
		{
			// Ground-following, wall-sliding move (S4-P8).
			const FVector Dest = Owner->GetActorLocation() + Away.GetSafeNormal() * 1000.0f;
			FQRNPCMovement::StepToward(Owner, Dest, FleeSpeed, DeltaTime, 1.0f);
		}
		if (StateTimer > (bFromBeast ? 10.0f : 30.0f) && SecondsSinceThreat > 10.0f)
		{
			// Ran, and had nowhere to run to.
			if (!bFromBeast) ChangeMorale(QRDefence::NowhereMorale);
			EnterMode(EQRCivilianMode::Normal, LastThreatLocation);
		}
		break;
	}
	case EQRCivilianMode::Hide:
	{
		if (bDrill && !Plan->IsDrill())
		{
			EnterMode(EQRCivilianMode::Normal, LastThreatLocation);
			break;
		}
		if (TickShelter(DeltaTime) || bDrill) break;
		// Nowhere to hide: back off to the edge of the trigger radius and hold.
		FVector Away = Owner->GetActorLocation() - LastThreatLocation;
		Away.Z = 0.0f;
		if (!Away.IsNearlyZero() && Away.SizeSquared() < FMath::Square(bFromBeast ? QRPressure::RunFromCm * 0.75f : TriggerRadiusCm * 1.5f))
		{
			const FVector Dest = Owner->GetActorLocation() + Away.GetSafeNormal() * 1000.0f;
			FQRNPCMovement::StepToward(Owner, Dest, FleeSpeed * 0.4f, DeltaTime, 1.0f);
		}
		if (SecondsSinceThreat > QRDefence::LostSeconds)
		{
			if (!bFromBeast) ChangeMorale(QRDefence::NowhereMorale);
			EnterMode(EQRCivilianMode::Normal, LastThreatLocation);
		}
		break;
	}
	case EQRCivilianMode::Fight:
	{
		// Courage ends where the wounds start: a fighter hurt past the flee
		// line breaks off (the choice used to be made once, at the first
		// sight of a raider, so militia fought on at a sliver of health).
		if (GetHealthFraction() < FleeHealthThreshold)
		{
			EnterMode(EQRCivilianMode::Flee, LastThreatLocation);
			break;
		}

		// Phase 1: get a weapon from the rack.
		if (!TickArmoryRun(DeltaTime))
		{
			// Give up a run that drags on (a rack across the map).
			if (Mode == EQRCivilianMode::Fight && StateTimer > 45.0f)
			{
				EnterMode(EQRCivilianMode::Hide, LastThreatLocation);
			}
			break;
		}

		// Phase 2: militia-grade fighting, not soldier AI. Face the live
		// threat and fire slow aimed shots; close in when none is in range.
		FireCooldown -= DeltaTime;
		ReloadLeft   -= DeltaTime;

		const bool bOnPost = Plan->PostHeldBy(Owner) != nullptr;
		AActor* Target = AcquireFightTarget(QRSky::SeenCm(this, EngageRangeCm * (bOnPost ? QRDefence::PostRange : 1.0f)));
		const bool bShoots = !RoundsKind().IsNone();
		// The last round is gone: more, before anything else.
		// Whoever stands at a mounted gun has that and stays.
		if (bShoots && !(bOnPost && AtMountedGun()) && TickRoundsRun(DeltaTime)) break;
		if (Mode != EQRCivilianMode::Fight) break;

		const FVector FaceAt = Target ? Target->GetActorLocation() : LastThreatLocation;
		FVector To = (FaceAt - Owner->GetActorLocation()).GetSafeNormal2D();
		if (!To.IsNearlyZero())
		{
			Owner->SetActorRotation(FRotator(0, To.Rotation().Yaw, 0));
		}

		if (Target)
		{
			SecondsSinceThreat = 0.0f;
			if (!bShoots || !HasRound())
			{
				// A blade, or a gun without a round in it: at arm's length.
				if (FVector::DistSquared(Target->GetActorLocation(), Owner->GetActorLocation()) > FMath::Square(double(QRDefence::ClubReachCm)))
				{
					if (!bOnPost) FQRNPCMovement::StepToward(Owner, Target->GetActorLocation(), FleeSpeed * 0.8f, DeltaTime, 120.0f);
				}
				else if (FireCooldown <= 0.0f)
				{
					Strike(*Target);
					FireCooldown = FMath::Max(0.3f, FireIntervalSeconds);
				}
				break;
			}
			if (FireCooldown <= 0.0f && ReloadLeft <= 0.0f)
			{
				bNoLineOfFire = !FireAtTarget(Target);
				FireCooldown = bNoLineOfFire ? 0.5f : FMath::Max(0.3f, FireIntervalSeconds);
			}
			// A wall in the way: walk round it instead of aiming at it for
			// the rest of the raid. Not from a watch post.
			if (bNoLineOfFire && !bOnPost)
			{
				FQRNPCMovement::StepToward(Owner, Target->GetActorLocation(), FleeSpeed * 0.6f, DeltaTime, 400.0f);
			}
		}
		// Out of range: go to meet them, but not out into the dark on the
		// strength of an alarm. Those still far off are waited for.
		else if (SecondsSinceThreat < 5.0f && !bOnPost
			&& FVector::DistSquared2D(LastThreatLocation, Owner->GetActorLocation()) < FMath::Square(double(QRDefence::CallCm)))
		{
			FQRNPCMovement::StepToward(Owner, LastThreatLocation, FleeSpeed * 0.6f, DeltaTime,
				EngageRangeCm * 0.5f);
		}

		// Stand down when no raider has been seen for a while.
		if (SecondsSinceThreat > 20.0f)
		{
			EnterMode(EQRCivilianMode::Normal, LastThreatLocation);
		}
		break;
	}
	default: break;
	}
}


AActor* UQRCivilianReactionComponent::NearestBeast(float Stretch) const
{
	const AQRNPCColonist* Me = Cast<AQRNPCColonist>(GetOwner());
	const UQRPredatorDirector* Wild = UQRPredatorDirector::Get(this);
	const UQRDefenceDirector* Plan = Director();
	if (!Me || !Wild || !Plan || !Me->bRecruited) return nullptr;
	const FVector Here = Me->GetActorLocation();
	const AQRGameMode* Game = GetWorld()->GetAuthGameMode<AQRGameMode>();
	const bool bSeesFar = !Game || !Game->IsCurrentlyNight() || Plan->IsLit(Here);
	AActor* Beast = Wild->NearestHunter(Here, QRSky::SeenCm(this, Stretch * QRPressure::MindedCm(Me->ColonistRole == EQRNPCRole::Guard,
		Plan->PostHeldBy(Me) != nullptr, bSeesFar)));
	if (!Beast || FVector::Dist(Beast->GetActorLocation(), Here) <= QRPressure::ThroughWallsCm) return Beast;
	// Nobody indoors runs from what passes outside.
	FCollisionQueryParams Between(SCENE_QUERY_STAT(QRBeastSight), false, Me);
	Between.AddIgnoredActor(Beast);
	return GetWorld()->LineTraceTestByChannel(Here + FVector(0.0, 0.0, 60.0), Beast->GetActorLocation(), ECC_Visibility, Between) ? nullptr : Beast;
}


AActor* UQRCivilianReactionComponent::AcquireFightTarget(float RangeCm)
{
	const AActor* Me = GetOwner();
	AActor* Best = Me && Director() ? Director()->NearestRaider(Me->GetActorLocation(), RangeCm) : nullptr;
	const UQRPredatorDirector* Wild = Me && !Best ? UQRPredatorDirector::Get(this) : nullptr;
	if (Wild) Best = Wild->NearestHunter(Me->GetActorLocation(), RangeCm);
	if (Best) LastThreatLocation = Best->GetActorLocation();
	return Best;
}


bool UQRCivilianReactionComponent::FireAtTarget(AActor* Target)
{
	AActor* Owner = GetOwner();
	UWorld* W = GetWorld();
	if (!Owner || !W || !Target) return true;

	// Line-of-sight check from chest height; a wall between us blocks it.
	const FVector From = Owner->GetActorLocation() + FVector(0, 0, 60.0f);
	const FVector To   = Target->GetActorLocation() + FVector(0, 0, 40.0f);
	const UQRDefenceDirector* Plan = Director();
	const AQRDefencePiece* Post = Plan ? Plan->PostHeldBy(Owner) : nullptr;
	if (Post && Post->Firing()) return true;   // both hands on the mounted gun
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(QRCivilianFire), false, Owner);
	// They aim over the railing of their own post.
	if (Post) Params.AddIgnoredActor(Post);
	const bool bHit = W->LineTraceSingleByChannel(Hit, From, To, ECC_Visibility, Params);
	if (bHit && Hit.GetActor() != Target) return false;   // something in the way
	if (UQRFieldEffects::SmokeBetween(Owner, From, To)) return false;   // nobody shoots into smoke

	SpendRound();
	if (UQRNPCBrainComponent* Brain = Owner->FindComponentByClass<UQRNPCBrainComponent>()) Brain->FlashAttack();
	const UQRItemInstance* Gun = OwnGun();
	// Rough rounds go wide and stop the gun now and then; match rounds hit more.
	const FName Load = bHasKit ? KitLoad : Gun ? Gun->GetLoad() : FName();
	if (FMath::FRand() < UQRItemInstance::CrewJam(Load)) ReloadLeft = FMath::Max(ReloadLeft, UQRItemInstance::CrewJamSeconds());
	// The gun of a rack kit fires pistol rounds.
	const QRMilitia::FGun& Kind = QRMilitia::Known(Gun ? Gun->Definition->ItemId : FName(TEXT("WPN_SERVICE_PISTOL")));
	if (!Gun || Kind.bLoud) UQRColonyBoardComponent::Noise(this, From, QRDefence::Sound::Shot);
	// Animals hear it, and hunters remember it, as they do a player's shot.
	if (Kind.NoiseCm > 0.0f && W->GetTimeSeconds() >= NextNoise)
	{
		NextNoise = W->GetTimeSeconds() + 0.5;
		AQRWildlifeAIController::ReportDisturbance(W, Owner, From, Kind.NoiseCm, false);
	}

	// Stress miss roll: most civilian shots go wide. Better from a watch post
	// and at somebody who stands in the light, worse in the dark.
	const AQRGameMode* Game = W->GetAuthGameMode<AQRGameMode>();
	// Fog and dust are as bad as the night, and no lamp helps against them.
	const bool bBlind = QRSky::Sight(this) < QRWeather::Blind;
	const float Chance = QRDefence::HitChance(FightHitChance, Post != nullptr, bBlind || (Game && Game->IsCurrentlyNight()),
		!bBlind && Plan && Plan->IsLit(Target->GetActorLocation())) * UQRItemInstance::CrewHit(Load);
	if (FMath::FRand() > Chance) return true;

	// A rack kit deals the rack's damage; a gun of their own hits harder
	// than improvised swings.
	float Damage = FightDamage * 1.5f;
	const AQRArmoryRackActor* Rack = bHasKit ? HeldKitRack.Get() : nullptr;
	if (Rack) Damage = Rack->KitDamage;
	UGameplayStatics::ApplyDamage(Target, Damage,
		Owner->GetInstigatorController(), Owner, nullptr);
	return true;
}


bool UQRCivilianReactionComponent::Strike(AActor& Target) const
{
	AActor* Me = GetOwner();
	if (!Me) return false;
	if (UQRNPCBrainComponent* Brain = Me->FindComponentByClass<UQRNPCBrainComponent>()) Brain->FlashAttack();
	if (FMath::FRand() > FightHitChance) return false;
	const float Damage = RoundsKind().IsNone() ? FightDamage * 1.5f : QRDefence::ClubDamage;
	UGameplayStatics::ApplyDamage(&Target, Damage, Me->GetInstigatorController(), Me, nullptr);
	return true;
}


// ─── Rounds ──────────────────────────────────────────

UQRItemInstance* UQRCivilianReactionComponent::OwnGun() const
{
	const UQRInventoryComponent* Pack = GetOwner() ? GetOwner()->FindComponentByClass<UQRInventoryComponent>() : nullptr;
	if (!Pack || bHasKit) return nullptr;
	UQRItemInstance* Held = Pack->HandSlot.Get();
	if (QRMilitia::IsWeapon(Held) && QRMilitia::Known(Held->Definition->ItemId).bShoots) return Held;
	for (UQRItemInstance* Item : Pack->Items)
		if (QRMilitia::IsWeapon(Item) && QRMilitia::Known(Item->Definition->ItemId).bShoots) return Item;
	return nullptr;
}


FName UQRCivilianReactionComponent::RoundsKind() const
{
	static const FName Pistol(TEXT("AMO_PISTOL"));
	if (bHasKit) return Pistol;
	const UQRItemInstance* Gun = OwnGun();
	return Gun ? QRMilitia::Known(Gun->Definition->ItemId).Round : FName();
}


bool UQRCivilianReactionComponent::HasRound()
{
	if (AQRGameState::IsCreativeMode(this)) return true;
	if (bHasKit) return KitRounds > 0;
	UQRItemInstance* Gun = OwnGun();
	if (!Gun) return false;
	const QRMilitia::FGun& Kind = QRMilitia::Known(Gun->Definition->ItemId);
	// Never fired: it came with a full magazine, as it does for a player.
	if (Gun->LoadedRounds < 0) Gun->LoadedRounds = Kind.Mag;
	if (Gun->LoadedRounds > 0) return true;
	UQRInventoryComponent* Pack = GetOwner()->FindComponentByClass<UQRInventoryComponent>();
	FName Load;
	const int32 Count = Pack ? Pack->TakeRounds(Kind.Round, Kind.Mag, Load) : 0;
	if (Count <= 0) return false;
	Gun->LoadedRounds = Count;
	Gun->SetLoad(Load);
	ReloadLeft = QRDefence::ReloadSeconds;
	return true;
}


void UQRCivilianReactionComponent::SpendRound()
{
	if (AQRGameState::IsCreativeMode(this)) return;
	if (bHasKit)
	{
		KitRounds = FMath::Max(0, KitRounds - 1);
		// A new magazine every fifteen shots.
		if (++SinceReload < QRDefence::KitRounds) return;
		SinceReload = 0;
		ReloadLeft = QRDefence::ReloadSeconds;
	}
	else if (UQRItemInstance* Gun = OwnGun()) Gun->LoadedRounds = FMath::Max(0, Gun->LoadedRounds - 1);
}


bool UQRCivilianReactionComponent::TickRoundsRun(float DeltaTime)
{
	AActor* Me = GetOwner();
	UQRDefenceDirector* Plan = Director();
	if (HasRound() || !Me || !Plan)
	{
		RoundsFrom = nullptr;
		return false;
	}
	const FName Kind = RoundsKind();
	AActor* Source = RoundsFrom.Get();
	if (!Source)
	{
		Source = bToldDry ? nullptr : Plan->RoundsNear(Kind, Me->GetActorLocation(), QRDefence::PlaceReachCm);
		RoundsFrom = Source;
		BlockedSeconds = 0.0f;
		if (Source)
		{
			// Down from the post for it; the director sends them up again.
			if (AQRDefencePiece* Post = Plan->PostHeldBy(Me)) Post->StepDown();
		}
		else
		{
			// Nothing left in the camp. Whoever is close gets the butt of the
			// gun; otherwise there is nothing to stand there for.
			if (!bToldDry && QRMilitia::BelongsHere(Me)) Plan->NoteRanDry(*Me);
			bToldDry = true;
			if (!AcquireFightTarget(QRDefence::ClubReachCm * 2.5f)) EnterMode(EQRCivilianMode::Hide, LastThreatLocation);
			return false;
		}
	}
	const FBox Box = Source->GetComponentsBoundingBox();
	const FVector Here = Me->GetActorLocation();
	const FVector Side(FMath::Clamp(Here.X, Box.Min.X, Box.Max.X), FMath::Clamp(Here.Y, Box.Min.Y, Box.Max.Y), Here.Z);
	const EQRNPCMoveResult Went = FQRNPCMovement::StepToward(Me, Side, FleeSpeed, DeltaTime, 130.0f);
	if (Went == EQRNPCMoveResult::Arrived)
	{
		FName Load;
		const int32 Got = Plan->DrawRounds(Source, Kind, QRDefence::DrawRounds, &Load);
		RoundsFrom = nullptr;
		if (Got <= 0) return true;    // somebody was faster: look again
		ReloadLeft = QRDefence::ReloadSeconds;
		SinceReload = 0;
		if (bHasKit) { KitRounds += Got; KitLoad = Load; }   // they were out, so it is one kind again
		else if (UQRInventoryComponent* Pack = Me->FindComponentByClass<UQRInventoryComponent>())
		{
			UQRItemInstance* Gun = OwnGun();
			const int32 In = Gun ? FMath::Min(Got, QRMilitia::Known(Gun->Definition->ItemId).Mag) : 0;
			if (Gun) { Gun->LoadedRounds = In; Gun->SetLoad(Load); }
			Pack->AddLoad(UQRItemDefinition::FindById(Kind), Got - In, Load);
		}
		return true;
	}
	BlockedSeconds = Went == EQRNPCMoveResult::Blocked ? BlockedSeconds + DeltaTime : 0.0f;
	if (BlockedSeconds > 4.0f)
	{
		RoundsFrom = nullptr;
		bToldDry = true;              // cannot be got at: treat it as none
		EnterMode(EQRCivilianMode::Hide, LastThreatLocation);
	}
	return true;
}


// ─── Taking cover ────────────────────────────────────

void UQRCivilianReactionComponent::ChooseShelter()
{
	Shelter = nullptr;
	const AActor* Me = GetOwner();
	const UQRDefenceDirector* Plan = Director();
	if (!Me || !Plan || !QRMilitia::BelongsHere(Me)) return;
	const FVector Here = Me->GetActorLocation();
	using QRDefence::Place;
	const Place First = Mode == EQRCivilianMode::Hide ? Place::SafeRoom : Place::RallyPoint;
	const Place Second = Mode == EQRCivilianMode::Hide ? Place::RallyPoint : Place::SafeRoom;
	for (const Place What : { First, Second })
	{
		AQRDefencePiece* Found = Plan->NearestPlace(What, Here, QRDefence::PlaceReachCm);
		if (!Found) continue;
		// Not into their arms: no place that lies beyond the raiders, or that
		// they stand at already.
		const FVector At = Found->GetActorLocation();
		const FVector Way = (At - Here).GetSafeNormal2D();
		const FVector Threat = LastThreatLocation - Here;
		const double Along = FVector::DotProduct(Threat, Way);
		const double Off = (Threat - Way * Along).Size2D();
		if ((Along > 0.0 && Along < FVector::Dist2D(At, Here) && Off < 900.0)
			|| FVector::DistSquared2D(LastThreatLocation, At) < FMath::Square(1200.0)) continue;
		Shelter = Found;
		return;
	}
}


bool UQRCivilianReactionComponent::TickShelter(float DeltaTime)
{
	AQRNPCActor* Me = Cast<AQRNPCActor>(GetOwner());
	AQRDefencePiece* Place = Shelter.Get();
	const UQRDefenceDirector* Plan = Director();
	if (!Me || !Place || !Plan) return false;
	const bool bRoom = Place->GetPlace() == QRDefence::Place::SafeRoom;
	if (bAtShelter)
	{
		ShelterSeconds += DeltaTime;
		if (!bLookedAfter && !bDrill && ShelterSeconds > 5.0f) LookAfterSelf();
		// Found at the flag: run on. Inside, the door holds.
		if (!bRoom && FVector::DistSquared2D(LastThreatLocation, Me->GetActorLocation()) < FMath::Square(1500.0) && SecondsSinceThreat < 3.0f)
		{
			LeaveShelter();
			return false;
		}
		if (!bDrill && SecondsSinceThreat > QRDefence::AllClearSeconds && !Plan->IsAlarm()) EnterMode(EQRCivilianMode::Normal, LastThreatLocation);
		return true;
	}
	FVector Spot = Place->DoorAt();
	if (!bRoom)
	{
		// Round the flag, everybody with a spot of their own.
		const float Turn = static_cast<float>(FCrc::StrCrc32(*Me->DisplayName.ToString()) % 360u);
		Spot = Place->GetActorLocation() + FRotator(0.0f, Turn, 0.0f).Vector() * 260.0;
	}
	const EQRNPCMoveResult Went = FQRNPCMovement::StepToward(Me, Spot, FleeSpeed, DeltaTime, 110.0f);
	if (Went == EQRNPCMoveResult::Arrived)
	{
		if (bRoom && !Place->GoIn(Me))
		{
			ChooseShelter();          // full: the next one, or none
			if (Shelter.Get() == Place) Shelter = nullptr;
			return true;
		}
		bAtShelter = true;
		if (bDrill) if (UQRDefenceDirector* Watch = UQRDefenceDirector::Get(this)) Watch->NoteDrill(*Me, true, true);
		ShelterSeconds = 0.0f;
		bLookedAfter = false;
		return true;
	}
	BlockedSeconds = Went == EQRNPCMoveResult::Blocked ? BlockedSeconds + DeltaTime : 0.0f;
	if (BlockedSeconds > 4.0f) Shelter = nullptr;
	return true;
}


void UQRCivilianReactionComponent::JoinDrill()
{
	AQRNPCColonist* Me = Cast<AQRNPCColonist>(GetOwner());
	UQRDefenceDirector* Plan = UQRDefenceDirector::Get(this);
	if (!Me || !Plan || !QRMilitia::BelongsHere(Me) || Me->IsOnTrip() || Me->IsHunting() || Plan->PostHeldBy(Me)) return;
	// They run from nothing: far off, so that no place lies beyond it.
	EnterMode(EQRCivilianMode::Hide, Me->GetActorLocation() + FVector(1.0e7, 0.0, 0.0));
	Plan->NoteDrill(*Me, Shelter.IsValid(), false);
	bDrill = true;
}


void UQRCivilianReactionComponent::LeaveShelter()
{
	AQRNPCActor* Me = Cast<AQRNPCActor>(GetOwner());
	AQRDefencePiece* Place = Shelter.Get();
	if (bAtShelter && Me)
	{
		if (Place) Place->ComeOut(Me);
		else if (Me->IsHidden())
		{
			// The room is gone from around them (taken down in the raid).
			Me->SetActorHiddenInGame(false);
			Me->SetActorEnableCollision(true);
			FQRNPCMovement::SnapToGround(Me);
		}
	}
	bAtShelter = false;
	Shelter = nullptr;
}


void UQRCivilianReactionComponent::LookAfterSelf()
{
	using QRDefence::Good;
	bLookedAfter = true;
	AQRNPCActor* Me = Cast<AQRNPCActor>(GetOwner());
	AQRDefencePiece* Place = Shelter.Get();
	if (!Me || !Place) return;
	// Wounds first, then something to hold on to.
	UQRSurvivalComponent* Life = Me->Survival;
	bool bHelped = false;
	if (Life && Life->Health < Life->MaxHealth * 0.85f && Place->Use(Good::Medicine))
	{
		Life->TreatInjury(EQRInjuryType::Bleeding);
		Life->ApplyHealing(QRDefence::ShelterHeal);
		bHelped = true;
	}
	bHelped |= Place->Use(Good::Drink) || Place->Use(Good::Food);
	if (!bHelped && Director()) Director()->NoteBareShelter();
	ChangeMorale(QRDefence::ShelterMorale(bHelped));
}


void UQRCivilianReactionComponent::ChangeMorale(float Delta) const
{
	const AActor* Me = GetOwner();
	const UWorld* World = GetWorld();
	AGameStateBase* State = World ? World->GetGameState() : nullptr;
	UQRColonyStateComponent* Colony = State ? State->FindComponentByClass<UQRColonyStateComponent>() : nullptr;
	if (!Colony || !QRMilitia::BelongsHere(Me) || FMath::IsNearlyZero(Delta)) return;
	const FQRSurvivorRecord* Record = Colony->SurvivorRecords.FindByPredicate(
		[Me](const FQRSurvivorRecord& One) { return One.SurvivorId == Me->GetFName() && One.bIsAlive; });
	if (Record) Colony->UpdateSurvivorRecord(Record->SurvivorId, Record->Health, FMath::Clamp(Record->Morale + Delta, 0.0f, 100.0f), Record->Mood);
}


bool UQRCivilianReactionComponent::IsArmed() const
{
	AActor* Owner = GetOwner();
	if (!Owner) return false;
	UQRInventoryComponent* Inv = Owner->FindComponentByClass<UQRInventoryComponent>();
	if (!Inv) return false;
	// Hand-slot weapon counts as armed.
	if (UQRItemInstance* H = Inv->HandSlot)
	{
		if (H->Definition && H->Definition->Category == EQRItemCategory::Weapon)
		{
			return true;
		}
	}
	// Or any weapon in the spatial grid.
	for (UQRItemInstance* I : Inv->Items)
	{
		if (I && I->Definition && I->Definition->Category == EQRItemCategory::Weapon)
		{
			return true;
		}
	}
	return false;
}


float UQRCivilianReactionComponent::GetMorale() const
{
	const AActor* Owner = GetOwner();
	if (!Owner) return 50.0f;

	// A leader component on the owner (camp leaders) carries its own.
	if (const UQRLeaderComponent* L = Owner->FindComponentByClass<UQRLeaderComponent>())
	{
		return L->MoraleIndex;
	}

	// The colony registry record, seeded from colony morale (S4-G3).
	float Morale = 50.0f;
	const UWorld* W = GetWorld();
	const AGameStateBase* GS = W ? W->GetGameState() : nullptr;
	if (const UQRColonyStateComponent* CS = GS ? GS->FindComponentByClass<UQRColonyStateComponent>() : nullptr)
	{
		Morale = CS->GetSurvivorMorale(Owner->GetFName());
	}

	// Temperament: a stable ±10 from the display name, so the same
	// colonist is always the brave (or jumpy) one -- otherwise one colony
	// morale value would send every villager the same way.
	if (const AQRNPCActor* NPC = Cast<AQRNPCActor>(Owner))
	{
		const uint32 H = FCrc::StrCrc32(*NPC->DisplayName.ToString());
		Morale += static_cast<float>(H % 21u) - 10.0f;
	}
	// Guards are the colony's trained fighters.
	if (const AQRNPCColonist* C = Cast<AQRNPCColonist>(Owner))
	{
		Morale += QRPeople::Of(*C).Nerve;
		if (const UQRCampLife* Life = UQRCampLife::Get(C))
			if (const QRStrain::FRow* Over = Life->HeadOver(*C)) Morale += Over->Nerve;
		if (C->ColonistRole == EQRNPCRole::Guard) Morale += 25.0f;   // both starter guards clear the 65 fight line at colony morale 50
	}
	return FMath::Clamp(Morale, 0.0f, 100.0f);
}


float UQRCivilianReactionComponent::GetHealthFraction() const
{
	AActor* Owner = GetOwner();
	if (!Owner) return 1.0f;
	if (UQRSurvivalComponent* Surv = Owner->FindComponentByClass<UQRSurvivalComponent>())
	{
		if (Surv->MaxHealth > 0.0f) return Surv->Health / Surv->MaxHealth;
	}
	return 1.0f;
}
