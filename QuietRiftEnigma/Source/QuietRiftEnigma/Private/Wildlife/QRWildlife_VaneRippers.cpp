#include "Wildlife/QRWildlife_VaneRippers.h"
#include "Wildlife/QREliteRules.h"
#include "QRWildlifeAIController.h"
#include "Navigation/PathFollowingComponent.h"

AQRWildlife_VaneRippers::AQRWildlife_VaneRippers()
{
	SpeciesId          = FName("PRD_VANE_RIPPERS");
	SpeciesDisplayName = FText::FromString("Vane Rippers");
	BehaviorRole       = EQRWildlifeBehaviorRole::Predator;
	MaxHealth          = 90.0f;
	MassKg             = 55.0f;
	MoveSpeedWalk      = 380.0f;
	MoveSpeedFlee      = 600.0f;
	ThreatDetectionRadius = 1600.0f;
	NoiseFactor        = 0.2f;

	// Real-world size + attack tuning (fast bladed flock predator)
	BodyLengthMeters   = 1.3f;
	BodyHeightMeters   = 1.0f;
	AttackDamage       = 16.0f;

	DeathDrops.Add({ FName("MAT_VANE_BLADE"),   1, 2, 0.9f });
	DeathDrops.Add({ FName("FOD_RIPPER_MEAT"),  1, 2, 1.0f });
}

void AQRWildlife_VaneRippers::OnThreatDetected_Implementation(AActor* /*Threat*/)
{
	SetAIState(EQRWildlifeAIState::Attacking);
}

float AQRWildlife_VaneRippers::AttackDamageAgainst(const AActor* Target, float Base) const
{
	if (!Target) return Base;
	const FVector Facing = Target->GetActorForwardVector();
	const FVector To = GetActorLocation() - Target->GetActorLocation();
	return QRElites::FromBehind(Facing.X, Facing.Y, To.X, To.Y) ? Base * FlankDamageMultiplier : Base;
}

bool AQRWildlife_VaneRippers::SpeciesThink(AQRWildlifeAIController& Brain, float Now)
{
	AActor* Prey = Brain.HuntTarget();
	const bool bHunting = AIState == EQRWildlifeAIState::Stalking || AIState == EQRWildlifeAIState::Charging ||
		AIState == EQRWildlifeAIState::Attacking;
	const int Side = HerdGroupId ? QRElites::Wing(HerdMember, bDoubleFlank) : 0;
	if (!bHunting || !Prey || Side == 0)
	{
		FlankUntil = 0.0;
		return false;
	}
	const FVector Here = GetActorLocation();
	const FVector There = Prey->GetActorLocation();
	const double Gap = FVector::Dist2D(Here, There);
	if (FlankUntil <= 0.0)
	{
		if (Gap > QRElites::FlankFromCm || Gap < QRElites::FlankTillCm) return false;
		FlankUntil = Now + QRElites::FlankSec;
		FlankGoal = FVector::ZeroVector;
	}
	// Close enough, or it has taken too long: in it goes.
	if (Now >= FlankUntil || Gap < QRElites::FlankTillCm) return false;

	double X = 0.0, Y = 0.0;
	QRElites::FlankPoint(Here.X, Here.Y, There.X, There.Y, Side, X, Y);
	const FVector Goal(X, Y, There.Z);
	if (FVector::DistSquared2D(Goal, Here) < 200.0 * 200.0)
	{
		FlankUntil = Now;
		return false;
	}
	SetAIState(EQRWildlifeAIState::Charging);
	if (FlankGoal.IsZero() || FVector::DistSquared2D(Goal, FlankGoal) > 250.0 * 250.0 ||
		Brain.GetMoveStatus() == EPathFollowingStatus::Idle)
	{
		FlankGoal = Goal;
		const auto Asked = Brain.MoveToLocation(Goal, 120.0f, false, true, true, false, nullptr, true);
		if (Asked != EPathFollowingRequestResult::RequestSuccessful)
		{
			FlankUntil = Now;   // no way round: the straight one
			return false;
		}
	}
	return true;
}
