#include "QRRaidPartyAI.h"
#include "QRNPCActor.h"
#include "QRNPCBrainComponent.h"
#include "QRSurvivalComponent.h"
#include "QRFactionCamp.h"
#include "QRCampSimComponent.h"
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

	// Survival check — if our survival component is dead, transition.
	if (UQRSurvivalComponent* Surv = Owner->FindComponentByClass<UQRSurvivalComponent>())
	{
		if (Surv->bIsDead && State != EQRRaidPartyState::Dead)
		{
			// Report the loss back to the source camp.
			if (UWorld* W = GetWorld())
			{
				for (TActorIterator<AQRFactionCamp> It(W); It; ++It)
				{
					if (AQRFactionCamp* Camp = *It)
					{
						if (Camp->Sim && Camp->Sim->CampId == SourceCampId)
						{
							Camp->Sim->ReportRaidDefeated(1);
							break;
						}
					}
				}
			}
			SetState(EQRRaidPartyState::Dead);
			return;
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
		// different altitude would never satisfy a 3D check.
		if (FVector::DistSquared2D(Owner->GetActorLocation(), TargetLocation) < 200.0f * 200.0f)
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
		const float DistSq = FVector::DistSquared(T->GetActorLocation(), Owner->GetActorLocation());
		if (DistSq > PerceptionRadius * PerceptionRadius * 1.5f * 1.5f)
		{
			// Lost line of sight — break and march again.
			CurrentTarget = nullptr;
			SetState(EQRRaidPartyState::Marching);
			break;
		}
		if (DistSq > AttackRadius * AttackRadius)
		{
			MoveToward(T->GetActorLocation(), EngageSpeed, DeltaTime);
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
		if (FVector::DistSquared2D(Owner->GetActorLocation(), CampOrigin) < 300.0f * 300.0f)
		{
			// Made it home — report success (survivors return) and despawn.
			if (UWorld* W = GetWorld())
			{
				for (TActorIterator<AQRFactionCamp> It(W); It; ++It)
				{
					if (AQRFactionCamp* Camp = *It)
					{
						if (Camp->Sim && Camp->Sim->CampId == SourceCampId)
						{
							Camp->Sim->ReportRaidSuccessful(1, 0.0f);
							break;
						}
					}
				}
			}
			Owner->Destroy();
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

	FVector Cur = Owner->GetActorLocation();
	FVector To  = Destination - Cur;
	To.Z = 0.0f;
	if (To.SizeSquared() < 1.0f) return true;

	const FVector Dir = To.GetSafeNormal();
	FVector NewLoc = Cur + Dir * Speed * DeltaTime;
	// Follow the terrain instead of freezing Z at spawn height — the old
	// Z-lock left raiders hovering or stuck against the first slope while
	// the 3D arrival checks never triggered.
	NewLoc.Z = Cur.Z;
	if (UWorld* W = GetWorld())
	{
		FHitResult Ground;
		FCollisionQueryParams QP(SCENE_QUERY_STAT(QRRaidGround), false, Owner);
		if (W->LineTraceSingleByChannel(Ground,
			NewLoc + FVector(0, 0, 300.0f), NewLoc - FVector(0, 0, 1000.0f),
			ECC_Visibility, QP))
		{
			// AQRNPCActor capsule half-height is 90.
			NewLoc.Z = Ground.ImpactPoint.Z + 90.0f;
		}
	}
	Owner->SetActorLocation(NewLoc);
	if (!Dir.IsNearlyZero())
	{
		Owner->SetActorRotation(FRotator(0, Dir.Rotation().Yaw, 0));
	}
	return false;
}


AActor* UQRRaidPartyAI::ScanForHostile() const
{
	UWorld* W = GetWorld();
	if (!W) return nullptr;
	AActor* Owner = GetOwner();
	if (!Owner) return nullptr;
	const FVector Loc = Owner->GetActorLocation();
	const float R2 = PerceptionRadius * PerceptionRadius;

	// Player pawn first.
	if (APlayerController* PC = W->GetFirstPlayerController())
	{
		if (APawn* P = PC->GetPawn())
		{
			if (FVector::DistSquared(P->GetActorLocation(), Loc) <= R2) return P;
		}
	}

	// Villagers next — raids now threaten the colony, not just the
	// player (villagers are killable since the NPC health model landed).
	AActor* Nearest = nullptr;
	float   NearestD2 = R2;
	for (TActorIterator<AQRNPCActor> It(W); It; ++It)
	{
		AQRNPCActor* NPC = *It;
		if (!NPC || NPC == Owner) continue;
		if (NPC->FindComponentByClass<UQRRaidPartyAI>()) continue;   // fellow raider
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
