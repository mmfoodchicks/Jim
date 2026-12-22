#include "Wildlife/QRWildlife_Crackrunner.h"
#include "Wildlife/QRFaunaTraits.h"
#include "QRWildlifeAIController.h"
#include "GameFramework/CharacterMovementComponent.h"

AQRWildlife_Crackrunner::AQRWildlife_Crackrunner()
{
	SpeciesId          = FName("ANI_CRACKRUNNER");
	SpeciesDisplayName = FText::FromString("Crackrunner");
	BehaviorRole       = EQRWildlifeBehaviorRole::Prey;
	PreferredBiome     = EQRBiomeType::RockyHighland;
	MaxHealth          = 30.0f;                                   // bible
	MassKg             = 0.7f;                                    // from the bible yields (0.39 kg of cuts)
	MoveSpeedWalk      = 200.0f;                                  // ours: the crawl
	MoveSpeedFlee      = float(QRFaunaTraits::FleeCm(5.8));       // bible 5.8 m/s, the roll
	ThreatDetectionRadius = 1500.0f;
	NoiseFactor        = 0.20f;                                   // bible

	// Model: 66 x 21 x 66 cm, the hoop.
	BodyLengthMeters   = 0.66f;
	BodyHeightMeters   = 0.66f;
	AttackDamage       = 0.0f;

	DeathDrops.Add({ FName("FOD_RAW_MEAT"),     1, 1, 0.3f });    // 0.3 kg of meat each
	DeathDrops.Add({ FName("MAT_SINEW_STRAND"), 1, 1, 0.3f });
}

bool AQRWildlife_Crackrunner::SpeciesThink(AQRWildlifeAIController& /*Brain*/, float /*Now*/)
{
	UCharacterMovementComponent* Move = GetCharacterMovement();
	if (!Move || (AIState != EQRWildlifeAIState::Fleeing && AIState != EQRWildlifeAIState::Fleeing_Injured))
		return false;
	// The floor normal leans the way the ground falls.
	const FVector Way = GetVelocity().GetSafeNormal2D();
	const FVector Floor = Move->CurrentFloor.HitResult.ImpactNormal;
	const double Downhill = Move->CurrentFloor.bBlockingHit ? FVector::DotProduct(Floor, Way) : 0.0;
	Move->MaxWalkSpeed = MoveSpeedFlee * float(QRFaunaTraits::RollScale(Downhill)) * SlowScale;
	return false;
}
