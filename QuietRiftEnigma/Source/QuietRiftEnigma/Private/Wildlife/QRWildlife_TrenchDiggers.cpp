#include "Wildlife/QRWildlife_TrenchDiggers.h"
#include "QRColonyBoardComponent.h"
#include "QRDefenceRules.h"
#include "QRFramePiece.h"
#include "QRMeshFit.h"
#include "QRPredatorDirector.h"
#include "QRWildlifeAIController.h"
#include "Wildlife/QRPressureRules.h"
#include "CollisionQueryParams.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Net/UnrealNetwork.h"
#include "Particles/ParticleSystemComponent.h"

AQRWildlife_TrenchDiggers::AQRWildlife_TrenchDiggers()
{
	SpeciesId          = FName("PRD_TRENCH_DIGGERS");
	SpeciesDisplayName = FText::FromString("Trench Digger");
	BehaviorRole       = EQRWildlifeBehaviorRole::Predator;
	MaxHealth          = 200.0f;
	MassKg             = 250.0f;
	MoveSpeedWalk      = 220.0f;
	MoveSpeedFlee      = 300.0f;
	ThreatDetectionRadius = 2000.0f;
	NoiseFactor        = 0.6f;

	// Real-world size + attack tuning (low-slung burrowing pack predator)
	BodyLengthMeters   = 2.6f;
	BodyHeightMeters   = 1.0f;
	AttackDamage       = 26.0f;

	DeathDrops.Add({ FName("MAT_MINERAL_TOOTH"),   2, 4, 1.0f });
	DeathDrops.Add({ FName("MAT_DIGGER_CARAPACE"), 1, 2, 0.8f });
}

void AQRWildlife_TrenchDiggers::StartDigging(AActor* TargetStructure)
{
	if (!TargetStructure || !HasAuthority() || bIsTunneling) return;
	bIsTunneling = true;
	OnRep_Tunneling();
}

void AQRWildlife_TrenchDiggers::SurfaceErupt()
{
	if (!HasAuthority() || !bIsTunneling) return;
	bIsTunneling = false;
	OnRep_Tunneling();
}

void AQRWildlife_TrenchDiggers::OnRep_Tunneling()
{
	if (GetNetMode() == NM_DedicatedServer) return;
	if (bIsTunneling && !Dust)
	{
		const UCapsuleComponent* Body = GetCapsuleComponent();
		Dust = QRMeshFit::Emit(GetRootComponent(), TEXT("P_Dust"),
			FVector(Body->GetScaledCapsuleRadius(), 0.0, 20.0 - Body->GetScaledCapsuleHalfHeight()), FRotator::ZeroRotator, 0.8);
	}
	if (!Dust) return;
	if (bIsTunneling) Dust->Activate(true);
	else Dust->Deactivate();
}

void AQRWildlife_TrenchDiggers::OnDied_Implementation(AActor* Killer)
{
	SurfaceErupt();
	Super::OnDied_Implementation(Killer);
}

AQRFramePiece* AQRWildlife_TrenchDiggers::WallTowards(const FVector& Goal, FVector& OutAt) const
{
	const UWorld* World = GetWorld();
	if (!World) return nullptr;
	const FVector Here = GetActorLocation();
	const FVector To = Here + (Goal - Here).GetSafeNormal2D() * FMath::Min(FVector::Dist2D(Here, Goal), 3000.0);
	FHitResult Hit;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(QRDiggerWall), false, this);
	FCollisionResponseParams Answers;
	Answers.CollisionResponse.SetResponse(ECC_Pawn, ECR_Ignore);
	if (!World->SweepSingleByChannel(Hit, Here, To, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeSphere(30.0f), Query, Answers)) return nullptr;
	AQRFramePiece* Piece = Cast<AQRFramePiece>(Hit.GetActor());
	if (!Piece || !Piece->Breakable() || Piece->LetsThrough()) return nullptr;
	OutAt = Hit.Location;
	return Piece;
}

int32 AQRWildlife_TrenchDiggers::OthersAt(const AQRFramePiece& Piece) const
{
	int32 Many = 0;
	for (TActorIterator<AQRWildlife_TrenchDiggers> It(GetWorld()); It; ++It)
		if (*It != this && !It->IsDead() && It->Barrier.Get() == &Piece) ++Many;
	return Many;
}

bool AQRWildlife_TrenchDiggers::DigTowards(AActor& Goal)
{
	const float Now = GetWorld()->GetTimeSeconds();
	if (Now < LeavesItUntil || Barrier.IsValid()) return false;
	FVector At;
	AQRFramePiece* Piece = WallTowards(Goal.GetActorLocation(), At);
	if (!Piece || OthersAt(*Piece) >= QRPressure::DigTogether) return false;
	Barrier = Piece;
	Beyond = &Goal;
	BarrierAt = At;
	DigUntil = Now + QRPressure::DigSeconds;
	UE_LOG(LogTemp, Log, TEXT("[QRHunters] %s digs at %s"), *GetName(), *Piece->GetName());
	return true;
}

bool AQRWildlife_TrenchDiggers::SpeciesThink(AQRWildlifeAIController& Brain, float Now)
{
	const FVector Here = GetActorLocation();
	UQRPredatorDirector* Keeper = UQRPredatorDirector::Get(this);
	const bool bRuns = AIState == EQRWildlifeAIState::Fleeing || AIState == EQRWildlifeAIState::Fleeing_Injured;
	const bool bShy = bRuns || (Keeper && Keeper->IsLit(Here));
	const bool bErrand = Brain.GetErrand() == AQRWildlifeAIController::EErrand::Goal;
	AActor* const Prey = Brain.HuntTarget();

	if (Barrier.IsValid() || bIsTunneling)
	{
		AQRFramePiece* Piece = Barrier.Get();
		AActor* const Goal = Beyond.Get();
		const bool bThrough = !Piece || Piece->LetsThrough();
		// Bitten, shot at, dazzled, or what it wanted has gone elsewhere.
		const bool bOver = bShy || !Goal || (Prey && Prey != Goal) || Now > DigUntil ||
			FVector::DistSquared2D(Goal->GetActorLocation(), BarrierAt) > 3500.0 * 3500.0;
		if (bThrough || bOver)
		{
			SurfaceErupt();
			Barrier.Reset();
			Beyond.Reset();
			HeldSince = 0.0f;
			LeavesItUntil = bThrough ? 0.0f : Now + 20.0f;
			if (bShy || !Goal || (Prey && Prey != Goal)) return false;
			// On with it: through the gap, or it looks for another way.
			if (bErrand && Brain.GetErrandGoal() == Goal)
			{
				if (bThrough) Brain.SendTo(Goal);
				else if (Keeper) Keeper->NoWay(*this, Goal);
			}
			else if (bThrough) Brain.SetThreatTarget(Goal);
			return false;
		}
		if (FVector::Dist2D(Here, BarrierAt) > QRPressure::DigReachCm)
		{
			Brain.WalkTo(BarrierAt);
			return true;
		}
		if (!bIsTunneling)
		{
			Brain.Halt();
			StartDigging(Piece);
			NextBlow = Now + DigCycleSeconds;
		}
		SetAIState(EQRWildlifeAIState::Attacking);
		SetActorRotation(FRotator(0.0, (Piece->GetActorLocation() - Here).Rotation().Yaw, 0.0));
		if (Now < NextBlow) return true;
		NextBlow = Now + DigCycleSeconds;
		UQRColonyBoardComponent::Noise(this, BarrierAt, QRDefence::Sound::Blow);
		if (Piece->TakeBlow(WallDamagePerCycle))
		{
			UQRColonyBoardComponent::Noise(this, BarrierAt, QRDefence::Sound::Breach);
			if (Keeper) Keeper->DugThrough(*this);
		}
		return true;
	}

	AActor* const Want = Prey ? Prey : bErrand ? const_cast<AActor*>(Brain.GetErrandGoal()) : nullptr;
	if (!Want || bShy || Now < LeavesItUntil)
	{
		HeldSince = 0.0f;
		return false;
	}
	if (HeldSince <= 0.0f || FVector::DistSquared2D(Here, HeldAt) > 150.0 * 150.0)
	{
		HeldAt = Here;
		HeldSince = Now;
		return false;
	}
	if (Now - HeldSince < QRPressure::HeldUpSeconds) return false;
	HeldSince = Now;
	return DigTowards(*Want);
}

void AQRWildlife_TrenchDiggers::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AQRWildlife_TrenchDiggers, bIsTunneling);
}
