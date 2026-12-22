#include "QRCivilianReactionComponent.h"
#include "QRSurvivalComponent.h"
#include "QRInventoryComponent.h"
#include "QRItemInstance.h"
#include "QRItemDefinition.h"
#include "QRLeaderComponent.h"
#include "QRRaidPartyAI.h"
#include "QRNPCActor.h"
#include "QRNPCMovement.h"
#include "QRNPCColonist.h"
#include "QRArmoryRackActor.h"
#include "QRColonyStateComponent.h"
#include "QRResearchComponent.h"
#include "GameFramework/GameStateBase.h"
#include "Misc/Crc.h"
#include "GameFramework/Actor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"


UQRCivilianReactionComponent::UQRCivilianReactionComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickInterval = 0.25f;  // 4 Hz is plenty
}


void UQRCivilianReactionComponent::EndPlay(const EEndPlayReason::Type Reason)
{
	// Despawned mid-fight: the kit goes back on the rack.
	ReleaseArmoryKit();
	Super::EndPlay(Reason);
}


AActor* UQRCivilianReactionComponent::FindNearestLiveRaider(float RadiusCm) const
{
	const AActor* Owner = GetOwner();
	UWorld* W = GetWorld();
	if (!Owner || !W) return nullptr;

	const FVector MyLoc = Owner->GetActorLocation();
	AActor* Best = nullptr;
	float BestDistSq = RadiusCm * RadiusCm;
	for (TActorIterator<AQRNPCActor> It(W); It; ++It)
	{
		AQRNPCActor* A = *It;
		if (!A || A == Owner) continue;
		const UQRRaidPartyAI* Raid = A->FindComponentByClass<UQRRaidPartyAI>();
		if (!Raid || Raid->State == EQRRaidPartyState::Dead) continue;
		if (A->Survival && A->Survival->bIsDead) continue;
		const float DistSq = FVector::DistSquared(MyLoc, A->GetActorLocation());
		if (DistSq < BestDistSq)
		{
			BestDistSq = DistSq;
			Best = A;
		}
	}
	return Best;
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
		if (IsArmed())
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
	}
	EnterMode(EQRCivilianMode::Hide, ThreatLocation);
}


void UQRCivilianReactionComponent::EnterMode(EQRCivilianMode NewMode, FVector ThreatLocation)
{
	if (Mode == EQRCivilianMode::Fight && NewMode != EQRCivilianMode::Fight)
	{
		ReleaseArmoryKit();
	}
	const bool bWasReacting = (Mode != EQRCivilianMode::Normal && Mode != EQRCivilianMode::AlertCalm);
	Mode = NewMode;
	LastThreatLocation = ThreatLocation;
	bNoLineOfFire = false;
	StateTimer = 0.0f;
	SecondsSinceThreat = 0.0f;
	BlockedSeconds = 0.0f;
	TargetRack = nullptr;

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
			Rack->ReturnKit();
		}
	}
	bHasKit = false;
	HeldKitRack = nullptr;
}


bool UQRCivilianReactionComponent::TickArmoryRun(float DeltaTime)
{
	AActor* Owner = GetOwner();
	if (!Owner) return false;
	if (bHasKit || IsArmed()) return true;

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

	const EQRNPCMoveResult R = FQRNPCMovement::StepToward(
		Owner, Rack->GetActorLocation(), FleeSpeed, DeltaTime, Rack->GrabRadiusCm);
	if (R == EQRNPCMoveResult::Arrived)
	{
		if (Rack->CheckOutKit())
		{
			bHasKit     = true;
			HeldKitRack = Rack;
			TargetRack  = nullptr;
			return true;
		}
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
		const float Sight = TriggerRadiusCm * (Watch && Watch->ColonistRole == EQRNPCRole::Guard
			? UQRResearchComponent::ColonyBonus(this, FName(TEXT("PatrolDetectionRadius"))) : 1.0f);
		if (AActor* Raider = FindNearestLiveRaider(bCalm ? Sight : Sight * 2.0f))
		{
			LastThreatLocation = Raider->GetActorLocation();
			SecondsSinceThreat = 0.0f;
			if (bCalm)
			{
				DecideReaction(LastThreatLocation);
				return;
			}
		}
	}

	switch (Mode)
	{
	case EQRCivilianMode::Flee:
	{
		// Run straight away from the threat until well clear of it.
		FVector Away = Owner->GetActorLocation() - LastThreatLocation;
		Away.Z = 0.0f;
		if (!Away.IsNearlyZero() && Away.SizeSquared() < FMath::Square(TriggerRadiusCm * 2.0f))
		{
			// Ground-following, wall-sliding move (S4-P8).
			const FVector Dest = Owner->GetActorLocation() + Away.GetSafeNormal() * 1000.0f;
			FQRNPCMovement::StepToward(Owner, Dest, FleeSpeed, DeltaTime, 1.0f);
		}
		if (StateTimer > 30.0f && SecondsSinceThreat > 10.0f)
		{
			EnterMode(EQRCivilianMode::Normal, LastThreatLocation);
		}
		break;
	}
	case EQRCivilianMode::Hide:
	{
		// v1 hide: back off to the edge of the trigger radius and hold.
		// (Real hide-in-cover would pick a nearby structure.)
		FVector Away = Owner->GetActorLocation() - LastThreatLocation;
		Away.Z = 0.0f;
		if (!Away.IsNearlyZero() && Away.SizeSquared() < FMath::Square(TriggerRadiusCm * 1.5f))
		{
			const FVector Dest = Owner->GetActorLocation() + Away.GetSafeNormal() * 1000.0f;
			FQRNPCMovement::StepToward(Owner, Dest, FleeSpeed * 0.4f, DeltaTime, 1.0f);
		}
		if (SecondsSinceThreat > 30.0f)
		{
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

		AActor* Target = AcquireFightTarget();
		const FVector FaceAt = Target ? Target->GetActorLocation() : LastThreatLocation;
		FVector To = (FaceAt - Owner->GetActorLocation()).GetSafeNormal2D();
		if (!To.IsNearlyZero())
		{
			Owner->SetActorRotation(FRotator(0, To.Rotation().Yaw, 0));
		}

		if (Target)
		{
			SecondsSinceThreat = 0.0f;
			if (FireCooldown <= 0.0f)
			{
				bNoLineOfFire = !FireAtTarget(Target);
				FireCooldown = bNoLineOfFire ? 0.5f : FMath::Max(0.3f, FireIntervalSeconds);
			}
			// A wall in the way: walk round it instead of aiming at it for
			// the rest of the raid.
			if (bNoLineOfFire)
			{
				FQRNPCMovement::StepToward(Owner, Target->GetActorLocation(), FleeSpeed * 0.6f, DeltaTime, 400.0f);
			}
		}
		else if (SecondsSinceThreat < 5.0f)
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


AActor* UQRCivilianReactionComponent::AcquireFightTarget()
{
	AActor* Owner = GetOwner();
	UWorld* W = GetWorld();
	if (!Owner || !W) return nullptr;

	const FVector MyLoc = Owner->GetActorLocation();
	AActor* Best = nullptr;
	float BestDistSq = EngageRangeCm * EngageRangeCm;

	// NPC actors only (raiders are AQRNPCActors), and the corpse test
	// reads the survival flag: a dead raider's FSM state was never set
	// to Dead, so militia kept shooting bodies for 30 s (M2, S4-P9).
	for (TActorIterator<AQRNPCActor> It(W); It; ++It)
	{
		AQRNPCActor* A = *It;
		if (!A || A == Owner) continue;
		UQRRaidPartyAI* Raid = A->FindComponentByClass<UQRRaidPartyAI>();
		if (!Raid || Raid->State == EQRRaidPartyState::Dead) continue;
		if (A->Survival && A->Survival->bIsDead) continue;
		const float DistSq = FVector::DistSquared(MyLoc, A->GetActorLocation());
		if (DistSq < BestDistSq)
		{
			BestDistSq = DistSq;
			Best = A;
		}
	}
	if (Best)
	{
		LastThreatLocation = Best->GetActorLocation();
	}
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
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(QRCivilianFire), false, Owner);
	const bool bHit = W->LineTraceSingleByChannel(Hit, From, To, ECC_Visibility, Params);
	if (bHit && Hit.GetActor() != Target) return false;   // something in the way

	// Stress miss roll: most civilian shots go wide.
	if (FMath::FRand() > FightHitChance) return true;

	// A rack kit deals the rack's damage; a real weapon in the hand slot
	// hits harder than improvised swings.
	float Damage = FightDamage;
	if (bHasKit)
	{
		const AQRArmoryRackActor* Rack = HeldKitRack.Get();
		Damage = Rack ? Rack->KitDamage : FightDamage * 1.5f;
	}
	else if (UQRInventoryComponent* Inv = Owner->FindComponentByClass<UQRInventoryComponent>())
	{
		if (Inv->HandSlot && Inv->HandSlot->Definition &&
			Inv->HandSlot->Definition->Category == EQRItemCategory::Weapon)
		{
			Damage *= 1.5f;
		}
	}

	UGameplayStatics::ApplyDamage(Target, Damage,
		Owner->GetInstigatorController(), Owner, nullptr);
	return true;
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
