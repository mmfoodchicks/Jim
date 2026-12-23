#include "QRWildlifeAIController.h"
#include "QRCampPeople.h"
#include "QRPredatorDirector.h"
#include "QRDefenceDirector.h"
#include "QRFieldEffects.h"
#include "QRRemnantSite.h"
#include "QRCarriedLightComponent.h"
#include "QRCarcassSite.h"
#include "QRColonyActorIndex.h"
#include "QRMountHusbandryComponent.h"
#include "QRNPCBrainComponent.h"
#include "QRNPCColonist.h"
#include "QRNoise.h"
#include "QRNoiseRules.h"
#include "QRCharacter.h"
#include "QRWildlifeBase.h"
#include "QRForaging.h"
#include "QRWildlifeEcology.h"
#include "QRLocomotion.h"
#include "QRGameMode.h"
#include "Wildlife/QRWildlife_ShellmawAmbusher.h"
#include "QRWaterSource.h"
#include "Components/CapsuleComponent.h"
#include "CollisionShape.h"
#include "Wildlife/QRPressureRules.h"
#include "Wildlife/QRWildlife_ColonyDog.h"
#include "QRSurvivalComponent.h"
#include "QRSky.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "NavigationSystem.h"
#include "Navigation/PathFollowingComponent.h"
#include "TimerManager.h"
#include "Engine/World.h"
#include "Engine/DamageEvents.h"

namespace QRWildPeople
{
	static float HealthOf(const AQRNPCColonist& One)
	{
		return One.Survival && One.Survival->MaxHealth > 0.f ? One.Survival->Health / One.Survival->MaxHealth : 1.f;
	}

	// Somebody of the colony it has mauled enough.
	static bool LetsGoOf(const AActor* Who)
	{
		const AQRNPCColonist* One = Cast<AQRNPCColonist>(Who);
		return One && HealthOf(*One) < QRPressure::LetsGoBelow;
	}

	// Out in the open, on their own feet. Not a survivor who has not joined.
	static bool IsAbout(const AQRNPCColonist& One)
	{
		return One.bRecruited && !One.IsHidden() && !One.IsColonistDead();
	}

	static int32 CompanyOf(const AQRNPCColonist& One, const TArray<AQRNPCColonist*>& All, const UWorld& World)
	{
		const FVector At = One.GetActorLocation();
		constexpr double Near = double(QRPressure::CompanyCm) * QRPressure::CompanyCm;
		int32 Many = 0;
		for (const AQRNPCColonist* Other : All)
			if (Other != &One && IsAbout(*Other) && FVector::DistSquared2D(Other->GetActorLocation(), At) < Near) ++Many;
		for (auto It = World.GetPlayerControllerIterator(); It; ++It)
		{
			const APawn* Player = It->Get() ? It->Get()->GetPawn() : nullptr;
			if (Player && FVector::DistSquared2D(Player->GetActorLocation(), At) < Near) ++Many;
		}
		return Many;
	}
}

AQRWildlifeAIController::AQRWildlifeAIController()
{
	// Think stays at 4 Hz. Only a short, grounded fallback needs input per frame.
	PrimaryActorTick.bCanEverTick=true;
	PrimaryActorTick.bStartWithTickEnabled=false;
	bWantsPlayerState = false;
}


void AQRWildlifeAIController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);

	SetActorTickEnabled(false);
	ProgressAt=-1.f;
	FailedLegs=0;
	FoodSite.Reset();
	WildlifePawn = Cast<AQRWildlifeBase>(InPawn);
	if (!WildlifePawn || !GetWorld()) return;

	HomeLocation = WildlifePawn->GetActorLocation();
	Mount = WildlifePawn->FindComponentByClass<UQRMountHusbandryComponent>();
	StayRadius = 0.f;
	StalkHoldUntil = 0.f;
	WaterSource.Reset();
	Pursued.Reset();
	RestUntil = 0;
	NextWaterSec = GetWorld()->GetTimeSeconds() + FMath::FRandRange(22.f,47.f);
	NextGrazeSec = 0;
	InvestigateUntil = 0;
	bStartled = false;
	NextRestSec = GetWorld()->GetTimeSeconds() + FMath::FRandRange(32.f, 65.f);

	// Adopt the species' per-pawn combat tuning so each animal hits for its
	// own damage / reach / cadence rather than the controller's generic
	// defaults. Perception scales with the pawn's authored detection radius.
	if (WildlifePawn->AttackDamage > 0.0f)          AttackDamage = WildlifePawn->AttackDamage;
	if (WildlifePawn->AttackRange >= 50.0f)         AttackRange = WildlifePawn->AttackRange;
	if (WildlifePawn->AttackIntervalSeconds >= 0.25f) AttackIntervalSeconds = WildlifePawn->AttackIntervalSeconds;
	if (WildlifePawn->ThreatDetectionRadius >= 100.0f) PerceptionRadius = WildlifePawn->ThreatDetectionRadius;

	// Stagger initial dwell so a freshly-spawned herd doesn't all step
	// off in the same tick.
	const float Now = GetWorld()->GetTimeSeconds();
	DwellUntilSec = Now + FMath::FRandRange(IdleDwellMin, IdleDwellMax);

	SetState(IsHazardRole()
		? EQRWildlifeAIState::Idle    // hazards never move
		: EQRWildlifeAIState::Idle);  // everyone else starts idle then wanders

	GetWorld()->GetTimerManager().SetTimer(
		ThinkTimerHandle, this, &AQRWildlifeAIController::Think,
		ThinkIntervalSeconds, /*loop*/ true,
		/*first fire delay*/ FMath::FRandRange(0.0f, ThinkIntervalSeconds));
}


void AQRWildlifeAIController::OnUnPossess()
{
	SetActorTickEnabled(false);
	if (GetWorld())
	{
		GetWorld()->GetTimerManager().ClearTimer(ThinkTimerHandle);
	}
	WildlifePawn = nullptr;
	CurrentTarget = nullptr;
	bMoveOutstanding = false;
	Super::OnUnPossess();
}


bool AQRWildlifeAIController::IsActorDead(const AActor* Actor)
{
	if (!IsValid(Actor)) return true;
	if (const AQRWildlifeBase* W = Cast<AQRWildlifeBase>(Actor)) return W->IsDead() || W->IsDown();
	if (const UQRSurvivalComponent* S = Actor->FindComponentByClass<UQRSurvivalComponent>())
	{
		return S->bIsDead;
	}
	return false;
}


void AQRWildlifeAIController::SetThreatTarget(AActor* Threat)
{
	if (!WildlifePawn || !GetWorld() || !Threat || IsActorDead(Threat)) return;
	const bool bNewTarget = (CurrentTarget != Threat);
	CurrentTarget = Threat;
	// A long-range shot from beyond DormantDistance must still get a
	// reaction: count as near until the next LOD check.
	bFarFromPlayers = false;
	PushedTargetUntilSec = GetWorld()->GetTimeSeconds() + PushedTargetMemorySeconds;
	// Stay awake while reacting, even if the threat is a long-range shot
	// from beyond DormantDistance.
	NextLODCheckSec = FMath::Max(NextLODCheckSec, PushedTargetUntilSec);
	if (bNewTarget)
	{
		// Drop a wander path in progress so the state branch re-kicks a
		// flee / chase move on its next think.
		StopMovement();
		bMoveOutstanding = false;
		ChaseSince = -1;
		ChasePathFails = 0;
	}
}


void AQRWildlifeAIController::NoteHurtBy(AActor* Causer)
{
	if (!Causer || !GetWorld()) return;
	HurtBy = Causer;
	// Longer than the pushed-target memory: the run-in plus the stall
	// window has to fit inside it.
	HurtUntilSec = GetWorld()->GetTimeSeconds() + 15.f;
}

bool AQRWildlifeAIController::WasHurtBy(const AActor* Target, float Now) const
{
	return Target && HurtBy.Get() == Target && Now < HurtUntilSec;
}


void AQRWildlifeAIController::UpdateDormancy(float Now)
{
	if (!WildlifePawn || Now < NextLODCheckSec) return;
	NextLODCheckSec = Now + 1.0f;   // distance check once a second is plenty

	// Falling for 30 s straight means there is no ground under it (spawned
	// past the edge of a small level). It never lands, so it never sleeps,
	// and it burns a falling-movement tick all the way to KillZ. Remove it.
	// Lifespan, not Destroy: we're inside this controller's own Think.
	if (const UCharacterMovementComponent* Move = WildlifePawn->GetCharacterMovement())
	{
		if (!Move->IsFalling())
		{
			FallingSinceSec = -1.0f;
		}
		else if (FallingSinceSec < 0.0f)
		{
			FallingSinceSec = Now;
		}
		else if (Now - FallingSinceSec > 30.0f && WildlifePawn->GetLifeSpan() <= 0.0f)
		{
			UE_LOG(LogTemp, Warning, TEXT("[Wildlife] %s fell for 30 s with no ground -- removed "
				"(herd=%d home=%s current=%s velocityZ=%.1f)"),
				*WildlifePawn->GetName(), WildlifePawn->HerdGroupId, *HomeLocation.ToString(),
				*WildlifePawn->GetActorLocation().ToString(), Move->Velocity.Z);
			WildlifePawn->SetLifeSpan(0.1f);
			return;
		}
	}

	float NearestSq = FLT_MAX;
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		const APlayerController* PC = It->Get();
		const APawn* P = PC ? PC->GetPawn() : nullptr;
		if (!P) continue;
		NearestSq = FMath::Min(NearestSq,
			(float)FVector::DistSquared(P->GetActorLocation(), WildlifePawn->GetActorLocation()));
	}
	if (NearestSq == FLT_MAX) return;   // no player pawn yet (loading): leave as is

	// One on its way to the camp or home again does not fall asleep on it.
	bFarFromPlayers = Errand == EErrand::None && NearestSq > DormantDistance * DormantDistance;
	if (!WildlifePawn->IsDormant() && bFarFromPlayers)
	{
		WildlifePawn->SetDormant(true);   // refuses while falling; retried next check
		if (WildlifePawn->IsDormant())
		{
			StopMovement();
			bMoveOutstanding = false;
			CurrentTarget = nullptr;
		}
	}
	else if (WildlifePawn->IsDormant() && (Errand != EErrand::None || NearestSq < WakeDistance * WakeDistance))
	{
		WaterSource.Reset();
		Pursued.Reset();
		WildlifePawn->SetDormant(false);
		HomeLocation = WildlifePawn->GetActorLocation();
		SetState(EQRWildlifeAIState::Idle);
		DwellUntilSec = Now + FMath::FRandRange(0.0f, IdleDwellMax);
	}

	// Nav tiles only around animals that are awake near a player (the
	// invoker spawns inactive; SetDormant(true) switches it off again).
	if (!WildlifePawn->IsDormant() && !bFarFromPlayers)
	{
		WildlifePawn->SetNavInvokerActive(true);
	}
}


void AQRWildlifeAIController::SetState(EQRWildlifeAIState NewState)
{
	if (!WildlifePawn) return;
	// SetAIState on the pawn already handles speed change + blackboard
	// propagation. Reuse rather than duplicate that logic.
	WildlifePawn->SetAIState(NewState);
}


bool AQRWildlifeAIController::IsPredatorRole() const
{
	return WildlifePawn &&
		WildlifePawn->BehaviorRole == EQRWildlifeBehaviorRole::Predator;
}


bool AQRWildlifeAIController::IsAmbientRole() const
{
	return WildlifePawn &&
		WildlifePawn->BehaviorRole == EQRWildlifeBehaviorRole::Ambient;
}


bool AQRWildlifeAIController::IsHazardRole() const
{
	return WildlifePawn &&
		WildlifePawn->BehaviorRole == EQRWildlifeBehaviorRole::Hazard;
}


bool AQRWildlifeAIController::IsPawnBTDriven() const
{
	// AQRWildlifeBase::BeginPlay calls RunBehaviorTree if BehaviorTree
	// is set. If designer wires one up later, this controller stays
	// quiet and lets the BT drive.
	return WildlifePawn && WildlifePawn->BehaviorTree != nullptr;
}


bool AQRWildlifeAIController::LineOfSightTo(const AActor* Other, FVector ViewPoint, bool bAlternateChecks) const
{
	if (!Super::LineOfSightTo(Other, ViewPoint, bAlternateChecks)) return false;
	const APawn* Me = GetPawn();
	return !Me || !Other || !UQRFieldEffects::SmokeBetween(Me, Me->GetPawnViewLocation(), Other->GetActorLocation());
}

bool AQRWildlifeAIController::Senses(const APawn* Subject, double Distance) const
{
	if (Distance > PerceptionRadius) return false;
	// The number on the player's noise meter. It wakes sleepers too.
	if (Distance <= QRNoise::HeardAtCm(Subject)) return true;
	const ACharacter* Walker = Cast<ACharacter>(Subject);
	return QRWildlifeEcology::Sees(Distance, PerceptionRadius * QRSky::Sight(this) * UQRFieldEffects::ShownShare(Subject)
		* (QRNoise::StanceOf(Subject) == QRNoiseRules::EStance::Prone ? QRNoiseRules::FlatterThanCrouched : 1.0f), Subject->GetVelocity().Size2D(),
		Walker && Walker->bIsCrouched, WildlifePawn->AIState == EQRWildlifeAIState::Sleeping)
		&& LineOfSightTo(Subject);
}

bool AQRWildlifeAIController::IsGroundHunter() const
{
	const FName Id = WildlifePawn->KindId();
	return IsPredatorRole() && (Id == TEXT("ANM_HookjawStalker") || Id == TEXT("PRD_VANE_RIPPERS") ||
		Id == TEXT("PRD_IRONSTAG_STALKER") || Id == TEXT("PRD_DRIFT_STALKER") ||
		Id == TEXT("PRD_SILT_HOUNDS") || Id == TEXT("PRD_GLASSJAW_CLUSTER"));
}

void AQRWildlifeAIController::ReportDisturbance(UWorld* World, AActor* Source,
	const FVector& Origin, float Radius, bool bDeath)
{
	if (!World || World->GetNetMode() == NM_Client) return;
	if (!bDeath)
	{
		// Their own meter jumps; a dying animal is not the player's noise.
		QRNoise::Struck(Source, Radius);
		AQRCharacter* Guest = Cast<AQRCharacter>(Source);
		if (Guest && Guest->IsPlayerControlled() && !Guest->IsLocallyControlled()) Guest->Client_OwnBlow(Radius);
		UQRPredatorDirector::Heard(World, Origin, Radius);
		AQRRemnantSite::Heard(World, Source, Origin, Radius);
		UQRCampPeople::Heard(World, Source, Origin, Radius);
	}
	const float Now = World->GetTimeSeconds();
	for (TActorIterator<AQRWildlifeBase> It(World); It; ++It)
	{
		if (*It == Source || It->IsDead() || It->IsDormant() ||
			FVector::DistSquared(Origin, It->GetActorLocation()) > Radius * Radius) continue;
		auto* Brain = Cast<AQRWildlifeAIController>(It->GetController());
		// A mount answers noise with stress, not a startle: a tame one
		// stands by its keeper until it has had too much.
		if (UQRMountHusbandryComponent* Care = Brain ? Brain->Mount.Get() : nullptr)
		{
			if (!bDeath) Care->NotifyNoise(Origin, Radius, Radius >= 2000.f);
			if (Care->IsRidden() || Care->bIsTamed) continue;
		}
		if (!Brain || !Brain->WildlifePawn || Brain->IsPawnBTDriven() || Brain->CurrentTarget ||
			Brain->bFarFromPlayers || Brain->FoodSite.IsValid()) continue;
		const bool Hunter = Brain->IsPredatorRole();
		if (!bDeath && (Hunter || It->BehaviorRole == EQRWildlifeBehaviorRole::Scavenger) &&
			Now < Brain->RestUntil) continue;
		if (Hunter && !Brain->IsGroundHunter()) continue;
		if (!Hunter && !Brain->CanForage()) continue;
		if (It->AIState == EQRWildlifeAIState::Fleeing || It->AIState == EQRWildlifeAIState::Fleeing_Injured) continue;

		Brain->StopMovement();
		Brain->WaterSource.Reset();
		Brain->DwellUntilSec = Now;
		if (Hunter || (bDeath && It->BehaviorRole == EQRWildlifeBehaviorRole::Scavenger))
		{
			// Investigate a sound at its origin. Only perception can acquire live prey.
			Brain->NoiseOrigin = Origin;
			Brain->InvestigateUntil = Now + 8.f;
			if (bDeath) Brain->NextScentCheck = Now;
			Brain->SetState(EQRWildlifeAIState::Idle);
		}
		else
		{
			// Startle even without a known killer. No retaliation against a sound.
			Brain->InvestigateUntil = 0;
			Brain->NoiseOrigin = Origin;
			Brain->bStartled = true;
			Brain->NoTargetFleeUntilSec = Now + Brain->BlindFleeSeconds;
			Brain->SetState(EQRWildlifeAIState::Fleeing);
			Brain->RequestRoam(Brain->EscapeFrom(Origin));
		}
	}
}

AActor* AQRWildlifeAIController::ScanForThreat() const
{
	if (!WildlifePawn || !GetWorld()) return nullptr;

	const FVector Origin = WildlifePawn->GetActorLocation();
	const float PerceptionSq = PerceptionRadius * PerceptionRadius;

	AActor* Best = nullptr;
	float BestDistSq = FLT_MAX;

	// Nearby predators count as threats for everyone -- prey runs from any
	// predator; a small predator runs from a noticeably bigger predator
	// ("there's always a bigger fish": the bigger-MassKg rule below).
	const bool bSelfIsPredator =
		WildlifePawn->BehaviorRole == EQRWildlifeBehaviorRole::Predator;
	for (TActorIterator<AQRWildlifeBase> It(GetWorld()); It; ++It)
	{
		AQRWildlifeBase* Other = *It;
		if (!Other || Other == WildlifePawn || Other->IsDead()) continue;
		if (Other->BehaviorRole != EQRWildlifeBehaviorRole::Predator) continue;
		if (const auto* Shell = Cast<AQRWildlife_ShellmawAmbusher>(Other))
			if (Shell->bIsBuried) continue;
		if (Other->IsConcealed()) continue;
		if (bSelfIsPredator)
		{
			// Predator-on-predator: only meaningfully bigger predators
			// (60%+ heavier) are threatening. A pack of equal-mass wolves
			// shouldn't all flee each other.
			if (Other->MassKg < WildlifePawn->MassKg * 1.6f) continue;
		}

		const float D2 = FVector::DistSquared(Other->GetActorLocation(), Origin);
		if (!Other->IsDormant() && D2 <= PerceptionSq && D2 < BestDistSq && Senses(Other, FMath::Sqrt(D2)))
		{
			Best = Other;
			BestDistSq = D2;
		}
	}

	// The player counts as a threat too (closest wins) -- but not to a
	// predator. Predators ran this scan first and fled from the player
	// every think, so no predator could ever attack the player (and the
	// close-range player clause in ScanForPrey was unreachable). A hurt
	// predator still runs via Fleeing_Injured. A dead player is no threat.
	if (!bSelfIsPredator)
	{
		for (auto It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
		{
			APlayerController* PC = It->Get();
			APawn* PlayerPawn = PC ? PC->GetPawn() : nullptr;
			if (!PlayerPawn || IsActorDead(PlayerPawn)) continue;
			// A tame mount, or a wild one being offered food, lets people near.
			if (Mount.IsValid() && Mount->ToleratesHandler(PlayerPawn,
				WasHurtBy(PlayerPawn, GetWorld()->GetTimeSeconds()))) continue;
			if (WildlifePawn->ToleratesPerson(PlayerPawn,
				WasHurtBy(PlayerPawn, GetWorld()->GetTimeSeconds()))) continue;
			const float D2 = FVector::DistSquared(PlayerPawn->GetActorLocation(), Origin);
			if (D2 <= PerceptionSq && D2 < BestDistSq && Senses(PlayerPawn, FMath::Sqrt(D2)))
			{
				Best = PlayerPawn;
				BestDistSq = D2;
			}
		}
	}

	return Best;
}


AActor* AQRWildlifeAIController::ScanForPrey(bool bAmbush) const
{
	if (!WildlifePawn || !GetWorld()) return nullptr;

	const FVector Origin = WildlifePawn->GetActorLocation();
	const float PerceptionSq = PerceptionRadius * PerceptionRadius;
	const float Now = GetWorld()->GetTimeSeconds();

	AActor* Best = nullptr;
	float BestDistSq = FLT_MAX;

	// Huntable = prey/scavenger/ambient, OR a noticeably smaller predator
	// (the "bigger fish" rule -- a pack predator gladly takes a smaller
	// scavenger but not an equal-mass rival).
	for (TActorIterator<AQRWildlifeBase> It(GetWorld()); It; ++It)
	{
		AQRWildlifeBase* Other = *It;
		if (!Other || Other == WildlifePawn || Other->IsDead()) continue;

		bool bHuntable = false;
		switch (Other->BehaviorRole)
		{
		case EQRWildlifeBehaviorRole::Prey:
		case EQRWildlifeBehaviorRole::Scavenger:
		case EQRWildlifeBehaviorRole::Ambient:
			bHuntable = true;
			break;
		case EQRWildlifeBehaviorRole::Predator:
			// Smaller predators are fair game. 0.6x threshold mirrors the
			// 1.6x threshold in ScanForThreat: A hunts B iff B hunts no A.
			bHuntable = Other->MassKg < WildlifePawn->MassKg * 0.6f;
			break;
		default:
			break;
		}
		if (!bHuntable || Other->IsDormant()) continue;
		if (const auto* Shell = Cast<AQRWildlife_ShellmawAmbusher>(Other))
			if (Shell->bIsBuried) continue;
		if (Other->IsConcealed()) continue;
		if (WildlifePawn->HerdGroupId > 0 && WildlifePawn->HerdGroupId == Other->HerdGroupId) continue;
		if (const auto* Dog = Cast<AQRWildlife_ColonyDog>(Other))
			if (Dog->bFollowHost) continue;
		if (IsUnreachable(Other, Now)) continue;

		const float D2 = FVector::DistSquared(Other->GetActorLocation(), Origin);
		if (D2 <= PerceptionSq && D2 < BestDistSq && LineOfSightTo(Other))
		{
			Best = Other;
			BestDistSq = D2;
		}
	}

	if (Best) return Best;

	// The normal 20% player threshold would put a buried Shellmaw's
	// detection point inside its own collision capsule.
	// Otherwise stance, pace and the hour decide: it used to be a flat fifth
	// of the range (3 to 6 m), so no hunter ever noticed a person in time
	// to be a threat, and creeping made no difference.
	const AQRGameMode* GM = GetWorld()->GetAuthGameMode<AQRGameMode>();
	const bool bNight = GM && GM->IsCurrentlyNight();
	for (auto It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* PC = It->Get();
		APawn* PlayerPawn = PC ? PC->GetPawn() : nullptr;
		if (!PlayerPawn || IsActorDead(PlayerPawn) || IsUnreachable(PlayerPawn, Now)) continue;
		const ACharacter* Walker = Cast<ACharacter>(PlayerPawn);
		const double CloseRadius = bAmbush ? double(PerceptionRadius) :
			QRWildlifeEcology::HuntNotice(PerceptionRadius, PlayerPawn->GetVelocity().Size2D(),
				Walker && Walker->bIsCrouched, bNight) * PlayerNoticeScale *
			(QRNoise::StanceOf(PlayerPawn) == QRNoiseRules::EStance::Prone ? QRNoiseRules::FlatterThanCrouched : 1.0f) * UQRCarriedLightComponent::SeenTimes(PlayerPawn);
		const double D2 = FVector::DistSquared(PlayerPawn->GetActorLocation(), Origin);
		if (D2 <= CloseRadius * CloseRadius && D2 < BestDistSq && LineOfSightTo(PlayerPawn))
		{
			Best = PlayerPawn;
			BestDistSq = D2;
		}
	}

	// The people of the colony by the same rule, if they are on their own.
	// Hunters used to walk past them as if they were not there.
	const TArray<AQRNPCColonist*> People = UQRColonyActorIndex::Colonists(this);
	for (AQRNPCColonist* One : People)
	{
		if (!One || !QRWildPeople::IsAbout(*One) || IsUnreachable(One, Now)) continue;
		const double CloseRadius = bAmbush ? double(PerceptionRadius) :
			QRWildlifeEcology::HuntNotice(PerceptionRadius, One->Brain && One->Brain->State == EQRNPCBrainState::Sleep ? 0.0 : 150.0, false, bNight) * PlayerNoticeScale;
		const double D2 = FVector::DistSquared(One->GetActorLocation(), Origin);
		if (D2 > CloseRadius * CloseRadius || D2 >= BestDistSq) continue;
		if (!QRPressure::GoesFor(QRWildPeople::CompanyOf(*One, People, *GetWorld()), QRWildPeople::HealthOf(*One))) continue;
		if (!LineOfSightTo(One)) continue;
		Best = One;
		BestDistSq = D2;
	}
	// Raiders on the march too: a hunter does not ask which side they are on.
	if (const UQRDefenceDirector* Watch = UQRDefenceDirector::Get(this))
	{
		const double Notice = bAmbush ? double(PerceptionRadius)
			: QRWildlifeEcology::HuntNotice(PerceptionRadius, 150.0, false, bNight) * PlayerNoticeScale;
		AActor* Raider = Watch->NearestRaider(Origin, float(Notice));
		if (Raider && !IsActorDead(Raider) && !IsUnreachable(Raider, Now)
			&& FVector::DistSquared(Raider->GetActorLocation(), Origin) < double(BestDistSq) && LineOfSightTo(Raider)) Best = Raider;
	}
	return Best;
}


bool AQRWildlifeAIController::CanForage() const
{
	const FName Id = WildlifePawn->KindId();
	// Keep the drifters, burrowers, dog and custom AI on their own routines.
	return Id == TEXT("ANM_RidgebackGrazer") || Id == TEXT("ANM_GlasshornRunner") ||
		Id == TEXT("ANI_SHARDBACK_GRAZER") || Id == TEXT("ANI_SILT_STRIDER") ||
		Id == TEXT("ANI_PILLARBACK_HAULER") || Id == TEXT("ANI_RIDGE_COURSER") ||
		Id == TEXT("ANI_VAULTBACK_DRAY") || Id == TEXT("ANM_AshbackBoar") ||
		Id == TEXT("ANM_ThornhideDray") || Id == TEXT("ANI_BASIN_TREADER") ||
		Id == TEXT("ANI_MILKBLADDER_HERDLING") || Id == TEXT("ANI_TETHERBACK_PACKGRAZER");
}

bool AQRWildlifeAIController::IsHerdMate(const AQRWildlifeBase* Other, double Range) const
{
	return Other && Other != WildlifePawn.Get() && WildlifePawn->HerdGroupId &&
		Other->HerdGroupId == WildlifePawn->HerdGroupId && Other->SpeciesId == WildlifePawn->SpeciesId &&
		!Other->IsDead() && !Other->IsDormant() &&
		FVector::DistSquared(Other->GetActorLocation(), WildlifePawn->GetActorLocation()) <= Range*Range;
}

bool AQRWildlifeAIController::StartRest(float Now)
{
	const bool Forager = CanForage();
	if (!Forager && !IsGroundHunter()) return false;
	if (!WildlifePawn->GetCharacterMovement()->IsMovingOnGround()) return false;

	const auto* GM = GetWorld()->GetAuthGameMode<AQRGameMode>();
	bool Guarding = false;
	if (WildlifePawn->bHerdLead && Forager)
	{
		for (TActorIterator<AQRWildlifeBase> It(GetWorld()); It; ++It)
			if (It->bJuvenile && IsHerdMate(*It, 4500.)) { Guarding = true; break; }
	}
	const bool SleepNow = QRWildlifeEcology::CanSleep(GM && GM->IsCurrentlyNight(), Forager, Guarding);
	StopMovement();
	SetState(SleepNow ? EQRWildlifeAIState::Sleeping : EQRWildlifeAIState::Resting);
	DwellUntilSec = Now + (SleepNow ? 12.f : 6.f);
	NextRestSec = DwellUntilSec + (SleepNow ? FMath::FRandRange(18.f,38.f) : FMath::FRandRange(45.f,85.f));
	return true;
}

bool AQRWildlifeAIController::StartWaterTrip(float Now)
{
	NextWaterSec = Now + FMath::FRandRange(28.f,45.f);
	UNavigationSystemV1* Nav = UNavigationSystemV1::GetCurrent(GetWorld());
	if (!Nav) return false;
	const FVector Here = WildlifePawn->GetActorLocation();
	const double Feet = Here.Z-WildlifePawn->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	double Best = 7000.;
	AQRWaterSource* Choice = nullptr;
	for (TActorIterator<AQRWaterSource> It(GetWorld()); It; ++It)
	{
		if (It->bBrine) continue;
		const FVector Pivot = It->GetActorLocation();
		FVector Point, Facing;
		if (const auto* Creek = Cast<AQRWaterSource_Runoff>(*It))
		{
			const FVector Local = (Here-Pivot)*.01;
			if (FMath::Abs(Local.Y)>192 || FMath::Abs(Local.X-124)>120) continue;
			const auto G = QRForaging::BankGoal(Creek->LayoutSeed,Local.X,Local.Y,FMath::FRandRange(-5.f,5.f));
			Point = Pivot + FVector(G.X,G.Y,G.Z)*100;
			Facing = FVector(G.Facing,0,0);
		}
		else
		{
			Facing = (Pivot-Here).GetSafeNormal2D();
			if (Facing.IsNearlyZero()) Facing = FVector::ForwardVector;
			Point = Pivot-Facing*(It->TargetWidthCm*.5+50);
		}
		const double Distance = FVector::Dist2D(Here,Point);
		if (Distance >= Best || FMath::Abs(Point.Z-Feet)>1800) continue;
		FNavLocation Spot;
		if (!Nav->ProjectPointToNavigation(Point,Spot,FVector(70,70,75)) ||
			FVector::Dist2D(Spot.Location,Point)>55) continue;
		Best = Distance;
		DrinkGoal = Point;
		DrinkFacing = Facing;
		Choice = *It;
	}
	if (!Choice) return false;
	const auto Request = MoveToLocation(DrinkGoal,45.f,false,true,true,false,nullptr,false);
	if (Request == EPathFollowingRequestResult::Failed) return false;
	WaterSource = Choice;
	// The leader cues thirsty followers. Each still solves its own bank and route.
	if (WildlifePawn->bHerdLead)
	{
		for (TActorIterator<AQRWildlifeBase> It(GetWorld()); It; ++It)
		{
			if (!IsHerdMate(*It, 3800.)) continue;
			auto* Mate = Cast<AQRWildlifeAIController>(It->GetController());
			if (Mate && !Mate->WaterSource.IsValid() && Mate->NextWaterSec < Now + 45.f)
				Mate->NextWaterSec = FMath::Min(Mate->NextWaterSec, Now + FMath::FRandRange(.5f,3.f));
		}
	}
	WaterDeadline = Now + FMath::Clamp(float(Best)/FMath::Max(WildlifePawn->MoveSpeedWalk,50.f)*1.7f+5.f,8.f,65.f);
	SetState(EQRWildlifeAIState::Wandering);
	bMoveOutstanding = true;
	return true;
}

void AQRWildlifeAIController::FinishRoam(float Now)
{
	bMoveOutstanding = false;
	const FVector Here = WildlifePawn->GetActorLocation();
	const double Feet = Here.Z-WildlifePawn->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	if (WaterSource.IsValid() && QRForaging::AtWater(FVector::Dist2D(DrinkGoal,Here),
		DrinkGoal.Z-Feet,!WaterSource->bBrine))
	{
		WildlifePawn->SetActorRotation(DrinkFacing.Rotation());
		SetState(EQRWildlifeAIState::Drinking);
		DwellUntilSec = Now + 4.f;
		NextWaterSec = Now + FMath::FRandRange(95.f,145.f);
		return;
	}
	WaterSource.Reset();
	// Nestweavers skim between glides without joining a land herd or
	// walking to water. Their capsule still follows the ground mesh.
	const bool bDrifter = WildlifePawn->SpeciesId == TEXT("ANI_NESTWEAVER_DRIFTER");
	if (!bTrekking && (bDrifter || CanForage()) && Now >= NextGrazeSec && WildlifePawn->GetCharacterMovement()->IsMovingOnGround())
	{
		SetState(EQRWildlifeAIState::Grazing);
		DwellUntilSec = Now + 5.f;
		NextGrazeSec = Now + FMath::FRandRange(13.f,26.f);
		return;
	}
	SetState(EQRWildlifeAIState::Idle);
	DwellUntilSec = Now + FMath::FRandRange(IdleDwellMin, IdleDwellMax);
}

FVector AQRWildlifeAIController::PickWanderTarget() const
{
	if (!WildlifePawn) return HomeLocation;

	const float Angle = FMath::FRandRange(0.0f, 2.0f * PI);
	const float Range = StayRadius > 0.f ? StayRadius : WanderRadius;
	const float Dist  = FMath::FRandRange(Range * 0.3f, Range);
	FVector Raw = HomeLocation + FVector(
		FMath::Cos(Angle) * Dist,
		FMath::Sin(Angle) * Dist,
		0.0f);

	// Its range has moved on: there first, in legs its nav mesh reaches.
	const FVector Standing = WildlifePawn->GetActorLocation();
	const FVector Way = HomeLocation - Standing;
	const bool bBehind = StayRadius <= 0.f && Way.SizeSquared2D() > FMath::Square(bTrekking ? 600.0 : Range + 1200.0);
	if (bBehind)
	{
		Raw = Standing + Way.GetSafeNormal2D().RotateAngleAxis(FMath::FRandRange(-14.0, 14.0), FVector::UpVector)
			* FMath::Min(Way.Size2D(), 2000.0);
	}

	// Drift toward the local herd, with a short personal-space push.
	// Solitary animals keep their own home range. So does a mount that
	// was told to wait.
	if (!bBehind && WildlifePawn->HerdGroupId && CanForage() && StayRadius <= 0.f)
	{
		const FVector Here = WildlifePawn->GetActorLocation();
		FVector Sum = FVector::ZeroVector, Push = FVector::ZeroVector;
		int32 Count = 0;
		for (TActorIterator<AQRWildlifeBase> It(GetWorld()); It; ++It)
		{
			if (!IsHerdMate(*It, 7000.)) continue;
			const FVector Offset = Here-It->GetActorLocation();
			const double D = Offset.Size2D();
			const int32 Weight = It->bHerdLead ? 4 : 1;
			Count += Weight;
			Sum += It->GetActorLocation() * Weight;
			if (D<380) Push += Offset.GetSafeNormal2D()*(380-D);
		}
		if (Count)
		{
			const double Pull = WildlifePawn->bJuvenile ? .96 : WildlifePawn->bHerdLead ? .22 : .74;
			const double Roam = WildlifePawn->bJuvenile ? .42 : 1.;
			Raw = HomeLocation + (Raw-HomeLocation)*Roam +
				(Sum/Count-HomeLocation)*Pull + Push.GetClampedToMaxSize(450.);
		}
	}

	// Project to navmesh -- if the point lands on a hill or off-mesh,
	// we get a reachable nearest neighbour instead.
	UNavigationSystemV1* Nav = UNavigationSystemV1::GetCurrent(GetWorld());
	if (Nav)
	{
		FNavLocation Out;
		if (Nav->ProjectPointToNavigation(Raw, Out, FVector(200.0f, 200.0f, bBehind ? 1200.0f : 400.0f)))
		{
			return Out.Location;
		}
	}
	return Raw;
}


FVector AQRWildlifeAIController::PickFleeTarget(const AActor* Threat) const
{
	if (!WildlifePawn || !Threat) return HomeLocation;

	return EscapeFrom(Threat->GetActorLocation());
}

FVector AQRWildlifeAIController::EscapeFrom(const FVector& Origin) const
{
	FVector Away = WildlifePawn->GetActorLocation() - Origin;
	Away.Z = 0.0f;
	if (Away.IsNearlyZero())
	{
		// Threat is exactly on top of us -- pick a random direction.
		const float Angle = FMath::FRandRange(0.0f, 2.0f * PI);
		Away = FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.0f);
	}
	const FVector Here = WildlifePawn->GetActorLocation();
	const FVector Heading = Away.GetSafeNormal();
	FVector Raw = Here + Heading * FMath::Min(SafeFleeDistance,1100.f);
	if (WildlifePawn->HerdGroupId && (WildlifePawn->bHerdLead || WildlifePawn->bJuvenile))
	{
		for (TActorIterator<AQRWildlifeBase> It(GetWorld()); It; ++It)
		{
			if (!IsHerdMate(*It, 5500.) || (WildlifePawn->bJuvenile ? !It->bHerdLead : !It->bJuvenile)) continue;
			// Keep a common escape lane. The adult takes a shorter leg on
			// the exposed side while the calf gets a head start.
			const FVector Delta = (It->GetActorLocation()-Here).GetSafeNormal2D();
			const FVector Across = Delta - Heading * FVector::DotProduct(Delta,Heading);
			const float Leg = WildlifePawn->bJuvenile ? 1350.f : 850.f;
			Raw = Here + Heading*FMath::Min(SafeFleeDistance,Leg) + Across*430.;
			break;
		}
	}

	UNavigationSystemV1* Nav = UNavigationSystemV1::GetCurrent(GetWorld());
	if (Nav)
	{
		FNavLocation Out;
		if (Nav->ProjectPointToNavigation(Raw, Out, FVector(400.0f, 400.0f, 400.0f)))
		{
			return Out.Location;
		}
	}
	return Raw;
}


void AQRWildlifeAIController::RequestRoam(const FVector& Goal)
{
	// A projection can fail while runtime navigation tiles are building.
	// Short legs let us re-evaluate grades and nearby obstacles.
	const auto Result=MoveToLocation(Goal,70.f,false,true,true,false,nullptr,true);
	if (Result==EPathFollowingRequestResult::Failed ||
		(Result==EPathFollowingRequestResult::AlreadyAtGoal && CurrentTarget))
		SteerAround(Goal);
}

void AQRWildlifeAIController::SteerAround(const FVector& Goal)
{
	const FVector Here=WildlifePawn->GetActorLocation();
	const auto* Move=WildlifePawn->GetCharacterMovement();
	if (!Move || !Move->IsMovingOnGround()) return;
	StopMovement();
	const FVector Forward=(Goal-Here).GetSafeNormal2D();
	const FVector Desired=Forward.IsNearlyZero() ? WildlifePawn->GetActorForwardVector() : Forward;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(QRRoamStep),false,WildlifePawn.Get());
	// One detour side per stall episode. Flipping sides on every retry was
	// the left-right sway in front of a blocked path.
	if (!bSteerEpisode)
	{
		bSteerEpisode=true;
		SteerSide=FMath::RandBool() ? 1 : -1;
	}
	const int32 Side=SteerSide;
	const int32 First=FMath::Min(FailedLegs,4);
	FailedLegs=FailedLegs<5 ? FailedLegs+1 : 0;
	const float Seconds=GetWorld()->GetTimeSeconds();
	if (FailedLegs>=3 && Seconds>=LogStallAfter)
	{
		LogStallAfter=Seconds+30.f;
		UE_LOG(LogTemp,Log,TEXT("[QRRoam] %s retrying blocked path at %s, state=%d"),
			*WildlifePawn->GetName(),*Here.ToString(),int32(WildlifePawn->AIState));
	}
	// A centre ray can clear a trunk while the shoulder is still wedged.
	// Work along the chosen side first, widening each retry, then the other
	// side, then back out of a blind alley.
	const auto* Capsule = WildlifePawn->GetCapsuleComponent();
	const auto Shape = FCollisionShape::MakeSphere(Capsule->GetScaledCapsuleRadius() * .82f);
	const double Angles[] = {0., 40., 78., 120., 165., 180., -40., -78., -120., -165.};
	constexpr int32 Count = UE_ARRAY_COUNT(Angles);
	for (int32 I=0; I<Count; ++I)
	{
		const FVector Dir=Desired.RotateAngleAxis(Angles[(I+First)%Count]*Side,FVector::UpVector);
		const FVector Ahead=Here+Dir*220.;
		if (GetWorld()->SweepTestByChannel(Here,Ahead,FQuat::Identity,ECC_Pawn,Shape,Query)) continue;
		const double Feet=Here.Z-WildlifePawn->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
		FHitResult Floor;
		if (!GetWorld()->LineTraceSingleByObjectType(Floor,FVector(Ahead.X,Ahead.Y,Feet+130.),
			FVector(Ahead.X,Ahead.Y,Feet-130.),FCollisionObjectQueryParams(ECC_WorldStatic),Query)
			|| !Move->IsWalkable(Floor)) continue;
		Steering=Dir;
		SteerUntil=GetWorld()->GetTimeSeconds()+FMath::Clamp(200.f/FMath::Max(Move->MaxWalkSpeed,100.f),.25f,.85f);
		SetActorTickEnabled(true);
		return;
	}
}

void AQRWildlifeAIController::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!WildlifePawn || WildlifePawn->IsDead() || WildlifePawn->IsDormant() || bFarFromPlayers ||
		GetWorld()->GetTimeSeconds()>=SteerUntil ||
		(WildlifePawn->AIState!=EQRWildlifeAIState::Fleeing &&
		 WildlifePawn->AIState!=EQRWildlifeAIState::Fleeing_Injured &&
		 WildlifePawn->AIState!=EQRWildlifeAIState::Stalking &&
		 WildlifePawn->AIState!=EQRWildlifeAIState::Charging &&
		 WildlifePawn->AIState!=EQRWildlifeAIState::Wandering))
	{
		SetActorTickEnabled(false);
		return;
	}
	WildlifePawn->AddMovementInput(Steering,1.f);
}

bool AQRWildlifeAIController::RecoverRoam(float Now,EQRWildlifeAIState State)
{
	const bool bRunning=State==EQRWildlifeAIState::Fleeing || State==EQRWildlifeAIState::Fleeing_Injured;
	const bool bChasing = CurrentTarget && (State==EQRWildlifeAIState::Stalking ||
		State==EQRWildlifeAIState::Charging || State==EQRWildlifeAIState::Attacking);
	if (!bRunning && !bChasing && (State!=EQRWildlifeAIState::Wandering || CurrentTarget))
	{
		ProgressAt=-1.f;
		SetActorTickEnabled(false);
		return false;
	}
	const FVector Here=WildlifePawn->GetActorLocation();
	if (ProgressAt<0 || FVector::DistSquared2D(Here,Checkpoint)>45.*45.)
	{
		Checkpoint=Here;
		ProgressAt=Now;
		FailedLegs=0;
		bSteerEpisode=false;
	}
	if (IsActorTickEnabled() && Now<SteerUntil) return true;
	if (Now-ProgressAt<1.75f) return false;
	ProgressAt=Now;
	WaterSource.Reset();
	FoodSite.Reset();
	if (bChasing) SteerAround(IsPredatorRole() ? LastKnown : CurrentTarget->GetActorLocation());
	else if (bRunning && CurrentTarget) SteerAround(Here+(Here-CurrentTarget->GetActorLocation()));
	else if (bRunning && bStartled) SteerAround(Here+(Here-NoiseOrigin));
	else SteerAround(PickWanderTarget());
	return IsActorTickEnabled();
}

bool AQRWildlifeAIController::IsUnreachable(const AActor* Target, float Now) const
{
	return Target && Unreachable.Get() == Target && Now < UnreachableUntil;
}

void AQRWildlifeAIController::RefreshUnreachable(float Now)
{
	const AActor* Target = Unreachable.Get();
	if (!Target) return;
	// 3D, so jumping down off a rock counts as moving.
	const FVector Where = Target->GetActorLocation();
	bool bForget = Now >= UnreachableUntil || FVector::DistSquared(Where, UnreachableAt) > 200. * 200.;
	if (!bForget)
	{
		const FReach R = MeasureReach(Target, Where);
		bForget = QRWildlifeEcology::InReach(R.Distance, R.Rise, R.Height, R.Reach) && LineOfSightTo(Target);
	}
	if (bForget) Unreachable.Reset();
}

AQRWildlifeAIController::FReach AQRWildlifeAIController::MeasureReach(const AActor* Target, const FVector& Where) const
{
	const FVector Here = WildlifePawn->GetActorLocation();
	const auto* Body = WildlifePawn->GetCapsuleComponent();
	const auto* Other = Cast<ACharacter>(Target);
	const auto* TargetBody = Other ? Other->GetCapsuleComponent() : nullptr;
	FReach R;
	R.Distance = FVector::Dist2D(Here, Where);
	R.Rise     = FMath::Abs(Where.Z - Here.Z);
	R.Height   = Body->GetScaledCapsuleHalfHeight() +
		(TargetBody ? TargetBody->GetScaledCapsuleHalfHeight() : AttackRange);
	R.Reach    = QRWildlifeEcology::Reach(AttackRange, Body->GetScaledCapsuleRadius(),
		TargetBody ? TargetBody->GetScaledCapsuleRadius() : 0.f);
	return R;
}

void AQRWildlifeAIController::DisengageTarget(float Now, bool bRemember, bool bFlee, const TCHAR* Why)
{
	AActor* Target = CurrentTarget.Get();
	if (Target && bRemember)
	{
		Unreachable = Target;
		UnreachableAt = Target->GetActorLocation();
		UnreachableUntil = Now + 25.f;
	}
	if (Target && WildlifePawn)
	{
		UE_LOG(LogTemp, Log, TEXT("[QRChase] %s stops chasing %s (%s), %.0f cm away"),
			*WildlifePawn->GetName(), *Target->GetName(), Why,
			FVector::Dist2D(WildlifePawn->GetActorLocation(), Target->GetActorLocation()));
	}
	// Every steering and pursuit field, so nothing from the chase keeps
	// pushing the body once it has stood down.
	StopMovement();
	SetActorTickEnabled(false);
	Steering = FVector::ZeroVector;
	SteerUntil = 0.f;
	ProgressAt = -1.f;
	FailedLegs = 0;
	bSteerEpisode = false;
	ChaseSince = -1;
	ChasePathFails = 0;
	PathGoal = FVector::ZeroVector;
	Pursued.Reset();
	bMoveOutstanding = false;
	if (bFlee && Target)
	{
		// Hurt by something it cannot reach: put distance between them.
		RequestRoam(PickFleeTarget(Target));
		SetState(EQRWildlifeAIState::Fleeing);
		bMoveOutstanding = true;
		return;
	}
	CurrentTarget = nullptr;
	PushedTargetUntilSec = 0.f;
	if (IsPredatorRole()) RestUntil = FMath::Max(RestUntil, Now + 8.f);
	DwellUntilSec = Now;
	RequestRoam(PickWanderTarget());
	SetState(EQRWildlifeAIState::Wandering);
	bMoveOutstanding = true;
}

void AQRWildlifeAIController::TryAttack(AActor* Target)
{
	if (!WildlifePawn || !Target) return;
	const float Now = GetWorld()->GetTimeSeconds();
	if (Now < NextAttackAtSec || !LineOfSightTo(Target)) return;
	NextAttackAtSec = Now + AttackIntervalSeconds;

	// Apply damage. If the target is a wildlife pawn, route through its
	// damage handler so death drops + state propagation happens; if it's
	// the player or anything else, use generic UGameplayStatics.
	const float Bite = WildlifePawn->AttackDamageAgainst(Target, AttackDamage);
	bool bHurt = true;
	if (AQRWildlifeBase* OtherWildlife = Cast<AQRWildlifeBase>(Target))
	{
		OtherWildlife->TakeDamage_Wildlife(Bite, WildlifePawn);
	}
	else
	{
		// Player or NPC -- standard UE damage pipeline.
		const UQRSurvivalComponent* Vitals = Target->FindComponentByClass<UQRSurvivalComponent>();
		const float Before = Vitals ? Vitals->Health : 0.0f;
		FDamageEvent DamageEvent;
		Target->TakeDamage(Bite, DamageEvent, this, WildlifePawn);
		bHurt = !Vitals || Vitals->Health < Before;
	}
	// A bite that a guard or a shield stopped breaks no leg.
	if (bHurt && WildlifePawn && !WildlifePawn->IsDead()) WildlifePawn->OnAttackLanded(Target);
}


// Called after perception. A genuine threat or pursuit always interrupts
// a meal. Never insert a dead actor into the combat targeting machinery.
bool AQRWildlifeAIController::FollowScent(float Now)
{
	const bool bHunter=IsPredatorRole();
	if (!bHunter && WildlifePawn->BehaviorRole!=EQRWildlifeBehaviorRole::Scavenger) return false;
	const FVector Here=WildlifePawn->GetActorLocation();
	if (!FoodSite.IsValid())
	{
		if (Now<NextScentCheck || Now<RestUntil) return false;
		NextScentCheck=Now+FMath::FRandRange(4.f,7.f);
		auto* Site=AQRCarcassSite::FindFood(GetWorld(),Here,bHunter);
		if (!Site) return false;
		const FVector Goal=Site->GetActorLocation();
		if (MoveToLocation(Goal,95.f,false,true,true,false,nullptr,false)==EPathFollowingRequestResult::Failed)
			return false;
		FoodSite=Site;
		FoodDeadline=Now+FMath::Clamp(float(FVector::Dist2D(Here,Goal))/FMath::Max(WildlifePawn->MoveSpeedWalk,60.f)*2.f+9.f,14.f,80.f);
		EatAt=0;
		bMoveOutstanding=true;
		SetState(EQRWildlifeAIState::Wandering);
		return true;
	}

	const FVector Goal=FoodSite->GetActorLocation();
	const double Feet=Here.Z-WildlifePawn->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const bool bAtFood=FVector::DistSquared2D(Here,Goal)<175.*175. && FMath::Abs(Feet-Goal.Z)<120.;
	if (FoodSite->HasFood() && Now<FoodDeadline)
	{
		if (!bAtFood && GetMoveStatus()!=EPathFollowingStatus::Idle) return true;
		if (bAtFood)
		{
			if (EatAt<=0)
			{
				StopMovement();
				bMoveOutstanding=false;
				WildlifePawn->SetActorRotation((Goal-Here).GetSafeNormal2D().Rotation());
				SetState(EQRWildlifeAIState::Scavenging);
				EatAt=Now+4.f;
			}
			if (Now<EatAt) return true;
			FCollisionQueryParams Query(SCENE_QUERY_STAT(QRFeeding),false,WildlifePawn.Get());
			Query.AddIgnoredActor(FoodSite->GetOwner());
			if (!GetWorld()->LineTraceTestByChannel(Here,Goal+FVector(0,0,30),ECC_WorldStatic,Query)
				&& FoodSite->Feed())
			{
				NextScentCheck=Now+40.f;
				RestUntil=Now+20.f;
			}
		}
	}
	FoodSite.Reset();
	StopMovement();
	bMoveOutstanding=false;
	SetState(EQRWildlifeAIState::Idle);
	DwellUntilSec=Now+2.f;
	return true;
}

void AQRWildlifeAIController::OnHuntSpotted(float Now)
{
	// NotifyThreat may have changed the plan (or killed the pawn).
	if (!WildlifePawn || WildlifePawn->IsDead() || !IsPredatorRole() || !CurrentTarget ||
		WildlifePawn->AIState != EQRWildlifeAIState::Stalking) return;
	const APawn* Person = Cast<APawn>(CurrentTarget.Get());
	if (!Person || !Person->IsPlayerControlled()) return;
	StalkHoldUntil = Now + 1.6f;
	WildlifePawn->Voice(AQRWildlifeBase::EVoice::Stalk);
}

void AQRWildlifeAIController::YieldToRider()
{
	StopMovement();
	SetActorTickEnabled(false);
	CurrentTarget = nullptr;
	Pursued.Reset();
	WaterSource.Reset();
	FoodSite.Reset();
	Steering = FVector::ZeroVector;
	SteerUntil = 0.f;
	ProgressAt = -1.f;
	PushedTargetUntilSec = 0.f;
	NoTargetFleeUntilSec = 0.f;
	bMoveOutstanding = false;
}

void AQRWildlifeAIController::StayNear(const FVector& Spot, float RadiusCm)
{
	if (!WildlifePawn || !GetWorld()) return;
	YieldToRider();
	HomeLocation = Spot;
	StayRadius = FMath::Max(RadiusCm, 0.f);
	bTrekking = false;   // out of a herd on the move
	SetState(EQRWildlifeAIState::Idle);
	DwellUntilSec = GetWorld()->GetTimeSeconds() + FMath::FRandRange(IdleDwellMin, IdleDwellMax);
}

void AQRWildlifeAIController::RoamFree(const FVector& Spot)
{
	StayNear(Spot, 0.f);
}

bool AQRWildlifeAIController::WalkTo(const FVector& Spot)
{
	if (!WildlifePawn || WildlifePawn->IsDead() || !GetWorld()) return false;
	CurrentTarget = nullptr;
	Pursued.Reset();
	WaterSource.Reset();
	FoodSite.Reset();
	// A species that walks itself think by think never reaches RecoverRoam,
	// so a blocked leg is noticed here: no headway for two seconds of asking
	// means a detour, and headway clears the detour counter.
	const float Now = GetWorld()->GetTimeSeconds();
	const FVector Here = WildlifePawn->GetActorLocation();
	if (ProgressAt < 0.f || Now - WalkAskedAt > 1.5f || FVector::DistSquared2D(Here, Checkpoint) > 45. * 45.)
	{
		Checkpoint = Here;
		ProgressAt = Now;
		FailedLegs = 0;
		bSteerEpisode = false;
	}
	WalkAskedAt = Now;
	if (IsActorTickEnabled() && Now < SteerUntil) return true;
	if (Now - ProgressAt < 1.75f) RequestRoam(Spot);
	else
	{
		ProgressAt = Now;
		SteerAround(Spot);
	}
	bMoveOutstanding = true;
	return true;
}

void AQRWildlifeAIController::Halt()
{
	if (!WildlifePawn) return;
	if (GetMoveStatus() != EPathFollowingStatus::Idle) StopMovement();
	CurrentTarget = nullptr;
	Pursued.Reset();
	bMoveOutstanding = false;
	SetState(EQRWildlifeAIState::Idle);
}

void AQRWildlifeAIController::Bolt(const FVector& From)
{
	if (!WildlifePawn || WildlifePawn->IsDead() || !GetWorld()) return;
	const float Now = GetWorld()->GetTimeSeconds();
	YieldToRider();
	NoiseOrigin = From;
	bStartled = true;
	bFarFromPlayers = false;
	NoTargetFleeUntilSec = Now + BlindFleeSeconds;
	SetState(EQRWildlifeAIState::Fleeing);
	RequestRoam(EscapeFrom(From));
	bMoveOutstanding = true;
}

void AQRWildlifeAIController::Think()
{
	// Pre-flight: pawn dead / hazard / BT-driven -- nothing to do.
	if (!WildlifePawn || WildlifePawn->IsDead()) return;
	if (WildlifePawn->IsHidden()) return;   // far off with a porter (UQRRouteDirector)
	if (IsHazardRole()) return;
	if (IsPawnBTDriven())
	{
		// A designer-supplied BT is active. Don't fight it.
		return;
	}

	const float Now = GetWorld()->GetTimeSeconds();

	// Under a rider the husbandry component moves the body.
	if (Mount.IsValid() && Mount->IsRidden()) return;

	// One designated companion must be able to catch up across the
	// dormancy boundary. It thinks for itself.
	if (AQRWildlife_ColonyDog* Dog = Cast<AQRWildlife_ColonyDog>(WildlifePawn))
	{
		if (Dog->bFollowHost)
		{
			// It never runs. Left on guard it sleeps like any animal while
			// nobody is near.
			CurrentTarget = nullptr;
			bMoveOutstanding = false;
			NoTargetFleeUntilSec = 0;
			if (Dog->IsOnGuard())
			{
				UpdateDormancy(Now);
				if (Dog->IsDormant() || bFarFromPlayers) return;
			}
			bFarFromPlayers = false;
			Dog->ThinkCompanion(this, Now);
			return;
		}
	}

	// AI LOD: hundreds of animals each running whole-world scans at 4 Hz
	// is the cost; a sleeping animal skips all of it.
	UpdateDormancy(Now);
	// Asleep, or far and not asleep yet (fresh spawn still settling onto
	// the ground): no scans, no wandering.
	if (WildlifePawn->IsDormant() || bFarFromPlayers) { FoodSite.Reset(); return; }
	// Any animal that thinks may path, so it needs nav tiles. Covers a far
	// animal that SetThreatTarget woke (the LOD check that would switch
	// the invoker on is postponed while it reacts). No-op when already on.
	WildlifePawn->SetNavInvokerActive(true);
	WildlifePawn->ExpireSlow(Now);
	WildlifePawn->ShowItself(Now);
	// On a lead, called, or on its way to a full trough.
	if (Mount.IsValid() && Mount->ThinkKept(*this)) return;
	// A species habit that replaces this think (burrowed, lying in wait).
	if (WildlifePawn->SpeciesThink(*this, Now)) return;

	const EQRWildlifeAIState CurState = WildlifePawn->AIState;
	const bool bAmbient = IsAmbientRole();
	if (CurrentTarget || (CurState != EQRWildlifeAIState::Wandering && CurState != EQRWildlifeAIState::Drinking))
		WaterSource.Reset();

	// Drop a target the instant it dies, otherwise the predator stands on
	// the corpse swinging forever (the "animal won't die" log spam was a
	// dead target still being attacked). Works for wildlife prey and the
	// player alike.
	if (CurrentTarget)
	{
		// Covers a dead player too (survival component): predators used to
		// keep mauling the player's corpse through the death screen.
		if (IsActorDead(CurrentTarget))
		{
			// A dog it knocked down is out of the way, not a meal.
			const AQRWildlifeBase* Fallen = Cast<AQRWildlifeBase>(CurrentTarget);
			if (IsPredatorRole() && !(Fallen && Fallen->IsDown())) RestUntil = Now + 12.f;
			Pursued.Reset();
			CurrentTarget = nullptr;
			StopMovement();
			SetState(EQRWildlifeAIState::Idle);
			DwellUntilSec = Now + FMath::FRandRange(IdleDwellMin, IdleDwellMax);
			return;
		}
		if (IsPredatorRole() && QRWildPeople::LetsGoOf(CurrentTarget))
		{
			DisengageTarget(Now, true, false, TEXT("they have had enough"));
			return;
		}
	}

	RefreshUnreachable(Now);

	// A concealed ambusher never picks a wander path. Let the species
	// override own the snap and the usual threat dispatch own the target.
	if (auto* Shell = Cast<AQRWildlife_ShellmawAmbusher>(WildlifePawn))
	{
		const bool bFlee = CurState == EQRWildlifeAIState::Fleeing_Injured ||
			CurState == EQRWildlifeAIState::Fleeing;
		const auto Action = QRForaging::Ambush(Shell->bIsBuried, bFlee, CurrentTarget != nullptr,
			Now, Shell->SurfacedAt, Shell->ReburyCooldownSeconds, RestUntil);
		if (Action == QRForaging::EAmbush::Surface) Shell->Emerge();
		if (Action == QRForaging::EAmbush::Settle) Shell->Rebury();
		PerceptionRadius = Shell->bIsBuried ? Shell->BuriedDetectionRadius : Shell->SurfacedDetectionRadius;
		if (Shell->bIsBuried)
		{
			if (GetMoveStatus() != EPathFollowingStatus::Idle) StopMovement();
			CurrentTarget = nullptr;
			Pursued.Reset();
			bMoveOutstanding = false;
			SetState(EQRWildlifeAIState::Idle);
			if (Action == QRForaging::EAmbush::Watch)
			{
				if (AActor* Prey = ScanForPrey(true)) Shell->NotifyThreat(Prey);
			}
			return;
		}
		NextAttackAtSec = FMath::Max(NextAttackAtSec, float(Shell->SurfacedAt) + AttackIntervalSeconds);
	}

	// Perception step: refresh CurrentTarget for non-ambient roles.
	// Ambient animals (bone lantern drifters, lantern mite swarms) just
	// wander; they don't react to anything.
	bool bFleeingBiggerFish = false;
	if (!bAmbient)
	{
		if (IsPredatorRole())
		{
			// Bigger-fish check FIRST: even a predator runs from a
			// noticeably bigger predator. ScanForThreat with a predator
			// pawn only returns 1.6x-heavier hunters. If one is around,
			// switch to flee mode regardless of what we were doing.
			if (AActor* Hunter = ScanForThreat())
			{
				CurrentTarget = Hunter;
				bFleeingBiggerFish = true;
			}
			else if (Now >= RestUntil && CurState != EQRWildlifeAIState::Scavenging &&
			         CurState != EQRWildlifeAIState::Fleeing &&
			         CurState != EQRWildlifeAIState::Fleeing_Injured &&
			         CurState != EQRWildlifeAIState::Stalking &&
			         CurState != EQRWildlifeAIState::Charging &&
			         CurState != EQRWildlifeAIState::Attacking)
			{
				// Keep a pushed target (damage / herd alert) through its
				// memory window instead of overwriting it with "nothing".
				AActor* Seen = ScanForPrey();
				if (Seen || Now >= PushedTargetUntilSec) CurrentTarget = Seen;
			}
		}
		else
		{
			// Prey & scavenger -- look for threats. Don't repeatedly
			// reset CurrentTarget while already fleeing.
			if (CurState != EQRWildlifeAIState::Fleeing &&
				CurState != EQRWildlifeAIState::Fleeing_Injured)
			{
				// Same memory rule as predators: a herd-mate told about a
				// threat outside its own perception keeps it for a while.
				AActor* Seen = ScanForThreat();
				if (Seen || Now >= PushedTargetUntilSec) CurrentTarget = Seen;
			}
		}
	}

	if (CurrentTarget) InvestigateUntil = 0;
	if (Errand != EErrand::None && RunErrand(Now, bFleeingBiggerFish)) return;
	// Chasers check contact and sight before steering, including while
	// detouring. A stuck path must never defer the pursuit timeout.
	const bool bPursuit = CurrentTarget && (CurState == EQRWildlifeAIState::Stalking ||
		CurState == EQRWildlifeAIState::Charging || CurState == EQRWildlifeAIState::Attacking);
	if (!bPursuit)
	{
		// The stall timer measures one chase only.
		ChaseSince = -1;
		ChasePathFails = 0;
	}
	if (!bPursuit && RecoverRoam(Now,CurState)) return;
	if (CurrentTarget || WaterSource.IsValid() ||
		(CurState!=EQRWildlifeAIState::Idle && CurState!=EQRWildlifeAIState::Wandering &&
		 CurState!=EQRWildlifeAIState::Scavenging))
	{
		FoodSite.Reset();
	}
	else if (FollowScent(Now)) return;

	// A predator that just spotted a bigger predator drops everything and
	// bolts -- it's the same behaviour prey runs when threatened.
	if (bFleeingBiggerFish && CurrentTarget && CurState!=EQRWildlifeAIState::Fleeing && CurState!=EQRWildlifeAIState::Fleeing_Injured)
	{
		StopMovement();
		RequestRoam(PickFleeTarget(CurrentTarget));
		SetState(EQRWildlifeAIState::Fleeing);
		bMoveOutstanding = true;
		return;
	}

	bool bHuntVisible = false;
	// Break pursuit after lost sight or a long chase. Don't cancel an
	// explicit defensive reaction until the pushed-threat memory expires.
	if (bPursuit && IsPredatorRole())
	{
		if (Pursued.Get() != CurrentTarget.Get())
		{
			Pursued = CurrentTarget.Get();
			HuntStart = LastSeen = Now;
			LastKnown = CurrentTarget->GetActorLocation();
		}
		bHuntVisible = LineOfSightTo(CurrentTarget);
		if (bHuntVisible)
		{
			LastSeen = Now;
			LastKnown = CurrentTarget->GetActorLocation();
		}
		if (QRForaging::AbandonHunt(Now,LastSeen,HuntStart,PushedTargetUntilSec))
		{
			// Still in sight after the whole chase: it cannot be caught
			// from here, so do not pick it straight back up after resting.
			DisengageTarget(Now, Now - LastSeen < 1.f, false, TEXT("hunt timed out"));
			return;
		}
	}
	else Pursued.Reset();

	// Apply state. Each branch is a single tick of the FSM; movement is
	// driven via MoveToLocation which itself does the navmesh pathing
	// asynchronously over many frames -- we don't tick the actor per
	// frame, just kick a move and re-evaluate on the next think.

	switch (CurState)
	{
	case EQRWildlifeAIState::Idle:
	{
		if (CurrentTarget && !bAmbient)
		{
			SetState(IsPredatorRole()
				? EQRWildlifeAIState::Stalking
				: EQRWildlifeAIState::Alert);
			// Detection edge: let the species react (its override used to
			// run only on herd-mates, never on the animal that saw the
			// threat) and alert the herd. After our SetState so the
			// override's choice wins.
			WildlifePawn->NotifyThreat(CurrentTarget);
			OnHuntSpotted(Now);
			break;
		}
		if (Now >= DwellUntilSec || bTrekking)
		{
			if (Now < InvestigateUntil)
			{
				InvestigateUntil = 0;
				RequestRoam(NoiseOrigin);
				SetState(EQRWildlifeAIState::Wandering);
				break;
			}
			if (!bTrekking && CanForage() && StayRadius <= 0.f && Now >= NextWaterSec && StartWaterTrip(Now)) break;
			if (!bTrekking && Now >= NextRestSec && StartRest(Now)) break;
			RequestRoam(PickWanderTarget());
			SetState(EQRWildlifeAIState::Wandering);
			bMoveOutstanding = true;
		}
		break;
	}

	case EQRWildlifeAIState::Wandering:
	{
		if (CurrentTarget && !bAmbient)
		{
			StopMovement();
			SetState(IsPredatorRole()
				? EQRWildlifeAIState::Stalking
				: EQRWildlifeAIState::Alert);
			bMoveOutstanding = false;
			WildlifePawn->NotifyThreat(CurrentTarget);   // detection edge
			OnHuntSpotted(Now);
			break;
		}
		if (WaterSource.IsStale() || (WaterSource.IsValid() && Now>WaterDeadline))
		{
			WaterSource.Reset();
			StopMovement();
		}
		if (GetMoveStatus() == EPathFollowingStatus::Idle) FinishRoam(Now);
		break;
	}

	case EQRWildlifeAIState::Alert:
	{
		if (!CurrentTarget)
		{
			AlertStartSec = 0.0f;
			SetState(EQRWildlifeAIState::Wandering);
			break;
		}
		// Brief alert before transitioning to flee -- gives the player
		// a beat to read what's happening. ~0.5s from ENTERING the state.
		// (The old check reused the stale idle DwellUntilSec, which could
		// freeze prey ~6.5s or skip the beat entirely.)
		if (AlertStartSec <= 0.0f) AlertStartSec = Now;
		if (Now >= AlertStartSec + 0.5f)
		{
			AlertStartSec = 0.0f;
			RequestRoam(PickFleeTarget(CurrentTarget));
			SetState(EQRWildlifeAIState::Fleeing);
			bMoveOutstanding = true;
			// (The herd was already alerted by NotifyThreat on the
			// detection edge.)
		}
		break;
	}

	case EQRWildlifeAIState::Fleeing:
	case EQRWildlifeAIState::Fleeing_Injured:
	{
		// Hit from OUTSIDE perception (sniped): no CurrentTarget. Flee
		// blind for a fixed window — the old code stood down on the very
		// next 0.25s think, so long-range shots barely moved the animal.
		if (!CurrentTarget)
		{
			if (NoTargetFleeUntilSec <= 0.0f)
			{
				NoTargetFleeUntilSec = Now + BlindFleeSeconds;
				RequestRoam(PickWanderTarget());
				bMoveOutstanding = true;
			}
			if (Now < NoTargetFleeUntilSec)
			{
				if (GetMoveStatus() == EPathFollowingStatus::Idle)
				{
					RequestRoam(bStartled ? EscapeFrom(NoiseOrigin) : PickWanderTarget());
					bMoveOutstanding = true;
				}
				break;
			}
			NoTargetFleeUntilSec = 0.0f;
			// fall through into the stand-down below
		}
		else
		{
			NoTargetFleeUntilSec = 0.0f;
		}

		// Reached safe distance? Stand down. A pushed threat (damage / herd
		// alert) keeps the animal running for its memory window even when
		// the source is already beyond SafeFleeDistance (a long-range shot).
		bStartled = false;
		const bool bPushedLive = Now < PushedTargetUntilSec;
		const double Separation = CurrentTarget ?
			FVector::Dist(CurrentTarget->GetActorLocation(), WildlifePawn->GetActorLocation()) : 0.;
		// A canyon wall can permanently prevent reaching the straight-line
		// safe radius. Break contact once memory and sensory evidence expire.
		const APawn* Pursuer = Cast<APawn>(CurrentTarget.Get());
		if (!CurrentTarget || (!bPushedLive && (Separation > SafeFleeDistance ||
			(Pursuer && Separation > 500. && !Senses(Pursuer, Separation)) ||
			(!Pursuer && !LineOfSightTo(CurrentTarget)))))
		{
			// Re-anchor home wherever we ended up so wandering resumes
			// here rather than dragging us back into the threat zone. A tame
			// animal goes back to where it was left.
			if (StayRadius <= 0.f) HomeLocation = WildlifePawn->GetActorLocation();
			CurrentTarget = nullptr;
			SetState(EQRWildlifeAIState::Wandering);
			RequestRoam(PickWanderTarget());
			bMoveOutstanding = true;
			break;
		}
		// Still in danger -- repick flee target periodically.
		if (GetMoveStatus() == EPathFollowingStatus::Idle)
		{
			RequestRoam(PickFleeTarget(CurrentTarget));
			bMoveOutstanding = true;
		}
		break;
	}

	case EQRWildlifeAIState::Stalking:
	case EQRWildlifeAIState::Charging:
	case EQRWildlifeAIState::Attacking:
	{
		if (!CurrentTarget)
		{
			StopMovement();
			SetState(EQRWildlifeAIState::Wandering);
			break;
		}
		const FVector Here = WildlifePawn->GetActorLocation();
		const bool Visible = IsPredatorRole() ? bHuntVisible : LineOfSightTo(CurrentTarget);
		const FVector Goal = IsPredatorRole() ? LastKnown : CurrentTarget->GetActorLocation();
		const FReach Contact = MeasureReach(CurrentTarget, Goal);
		const double Distance = Contact.Distance;
		const double Rise = Contact.Rise;
		const double Height = Contact.Height;
		const double Reach = Contact.Reach;
		if (Visible && QRWildlifeEcology::InReach(Distance,Rise,Height,Reach))
		{
			ProgressAt = -1.f;
			ChaseSince = -1;
			ChasePathFails = 0;
			SetActorTickEnabled(false);
			StopMovement();
			WildlifePawn->SetActorRotation((Goal-Here).GetSafeNormal2D().Rotation());
			SetState(EQRWildlifeAIState::Attacking);
			if (CurState == EQRWildlifeAIState::Attacking) TryAttack(CurrentTarget);
			break;
		}
		// A target it already gave up on (still standing where it was out
		// of reach) is not chased again. One that hurt it is fled from.
		// After the contact test, so nothing in biting distance is ignored.
		if (IsUnreachable(CurrentTarget, Now))
		{
			DisengageTarget(Now, false, WasHurtBy(CurrentTarget, Now), TEXT("target still out of reach"));
			break;
		}
		// Just outside reach after a swing: stay in the attack, close the
		// gap without a fresh charge. Switching Attacking/Charging on every
		// think as the target shifted at the edge of reach was a jitter.
		if (CurState == EQRWildlifeAIState::Attacking && Visible &&
			QRWildlifeEcology::InReach(Distance,Rise,Height*1.15,Reach*1.3))
		{
			// Still timed: a target that stays just out of reach (wading
			// past the bank) ends the attack like any stalled chase.
			if (QRLocomotion::ChaseStalled(ChaseAnchor, ChaseSince, Now, Distance))
			{
				DisengageTarget(Now, true, WasHurtBy(CurrentTarget, Now), TEXT("held just out of reach"));
				break;
			}
			if (GetMoveStatus() == EPathFollowingStatus::Idle)
				MoveToLocation(Goal, float(Reach*.45), false, true, true, false, nullptr, true);
			break;
		}
		if (Distance > PerceptionRadius * 4. && Now >= PushedTargetUntilSec)
		{
			StopMovement();
			CurrentTarget = nullptr;
			SetState(EQRWildlifeAIState::Wandering);
			break;
		}
		if (CurState == EQRWildlifeAIState::Attacking ||
			(Distance <= PerceptionRadius * .5 && Now >= StalkHoldUntil))
		{
			// The charge is announced, whatever it is after.
			if (CurState == EQRWildlifeAIState::Stalking && IsPredatorRole())
				WildlifePawn->Voice(AQRWildlifeBase::EVoice::Charge);
			SetState(EQRWildlifeAIState::Charging);
		}
		if (!Visible && Distance < 80.)
		{
			StopMovement();
			SetActorTickEnabled(false);
			break;
		}
		// No ground gained for a while (target in deep water, up a ledge, on
		// the far side of a wall), or the path keeps failing: give up and
		// go back to wandering instead of swaying at the edge.
		if (QRLocomotion::ChaseStalled(ChaseAnchor, ChaseSince, Now, Distance) || ChasePathFails >= 8)
		{
			DisengageTarget(Now, true, WasHurtBy(CurrentTarget, Now),
				ChasePathFails >= 8 ? TEXT("no path") : TEXT("no progress"));
			break;
		}
		if (RecoverRoam(Now,CurState)) break;

		// Path to a point with explicit centre tolerance. MoveToActor also
		// adds capsule radii, which let a hunt finish short of contact.
		if (GetMoveStatus() == EPathFollowingStatus::Idle ||
			FVector::DistSquared2D(PathGoal,Goal) > 125.*125.)
		{
			PathGoal = Goal;
			const auto Result = MoveToLocation(Goal, float(Reach*.45), false, true, true, false, nullptr, true);
			if (Result == EPathFollowingRequestResult::RequestSuccessful) ChasePathFails = 0;
			else
			{
				// Failed, or "already there" while still out of reach: the
				// nav mesh ends short of the target.
				++ChasePathFails;
				SteerAround(Goal);
			}
		}
		break;
	}

	case EQRWildlifeAIState::Dead:
	{
		// Nothing to do; pawn's OnDied detaches the controller, but if
		// for some reason we're still possessing, just stop.
		StopMovement();
		break;
	}

	case EQRWildlifeAIState::Resting:
	case EQRWildlifeAIState::Sleeping:
	case EQRWildlifeAIState::Grazing:
	case EQRWildlifeAIState::Drinking:
	case EQRWildlifeAIState::Scavenging:
	{
		const auto* GM = CurState == EQRWildlifeAIState::Sleeping ?
			GetWorld()->GetAuthGameMode<AQRGameMode>() : nullptr;
		if (Now >= DwellUntilSec || (GM && !GM->IsCurrentlyNight()) ||
			(CurState==EQRWildlifeAIState::Drinking && !WaterSource.IsValid()))
		{
			WaterSource.Reset();
			SetState(EQRWildlifeAIState::Idle);
			DwellUntilSec = Now;
		}
		// Bail to flee if threat appears.
		if (CurrentTarget && !bAmbient)
		{
			WaterSource.Reset();
			SetState(IsPredatorRole() ? EQRWildlifeAIState::Stalking : EQRWildlifeAIState::Alert);
			DwellUntilSec = Now;
			WildlifePawn->NotifyThreat(CurrentTarget);   // detection edge
			OnHuntSpotted(Now);
		}
		break;
	}

	default:
		break;
	}
}
