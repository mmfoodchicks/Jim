#include "Wildlife/QRWildlife_DriftStalker.h"
#include "Wildlife/QRFaunaTraits.h"
#include "QRWildlifeAIController.h"
#include "QRCharacter.h"
#include "QRSurvivalComponent.h"
#include "GameFramework/CharacterMovementComponent.h"

AQRWildlife_DriftStalker::AQRWildlife_DriftStalker()
{
	SpeciesId          = FName("PRD_DRIFT_STALKER");
	SpeciesDisplayName = FText::FromString("Drift Stalker");
	BehaviorRole       = EQRWildlifeBehaviorRole::Predator;
	PreferredBiome     = EQRBiomeType::OpenField;
	MaxHealth          = 260.0f;                                  // bible
	MassKg             = 95.0f;                                   // ours
	MoveSpeedWalk      = float(QRFaunaTraits::WalkCm(4.2));       // bible 4.2 m/s
	MoveSpeedFlee      = float(QRFaunaTraits::FleeCm(4.2));
	MoveSpeedCharge    = float(QRFaunaTraits::FleeCm(4.2));       // before the gust takes it
	ThreatDetectionRadius = 2600.0f;                              // ours: open country
	NoiseFactor        = 0.18f;                                   // bible

	// Model: 264 x 151 x 87 cm, held 38 cm off the ground.
	BodyLengthMeters   = 2.64f;
	BodyHeightMeters   = 1.25f;
	bAutoFitMeshToBody = false;
	bGroundBodyToFeet  = false;
	AttackDamage       = 24.0f;                                   // bible
	AttackIntervalSeconds = 1.8f;                                 // ours

	// The bible gives hunters no yields; these are ours.
	DeathDrops.Add({ FName("FOD_RAW_MEAT"),     3, 5, 1.0f });
	DeathDrops.Add({ FName("MAT_RAW_HIDE"),     1, 2, 0.8f });
	DeathDrops.Add({ FName("MAT_MEMBRANE_FIN"), 2, 4, 0.8f });    // the vent vanes
	DeathDrops.Add({ FName("MAT_SINEW_STRAND"), 2, 3, 0.6f });
}

bool AQRWildlife_DriftStalker::SpeciesThink(AQRWildlifeAIController& /*Brain*/, float Now)
{
	const double Step = LastThinkAt > 0.0 ? FMath::Min(double(Now) - LastThinkAt, 1.0) : 0.0;
	LastThinkAt = Now;
	UCharacterMovementComponent* Move = GetCharacterMovement();
	if (!Move) return false;

	const FVector Going = GetVelocity();
	const bool bRunning = Going.Size2D() > 50.0;
	const double Heading = bRunning ? FMath::RadiansToDegrees(FMath::Atan2(Going.Y, Going.X)) : LastHeading;
	const double Turn = FMath::FindDeltaAngleDegrees(LastHeading, Heading);
	LastHeading = Heading;
	const bool bChasing = AIState == EQRWildlifeAIState::Charging;
	GustScale = QRFaunaTraits::Gust(GustScale, Turn, Step, bChasing && bRunning);
	if (bChasing) Move->MaxWalkSpeed = MoveSpeedCharge * float(GustScale) * SlowScale;
	return false;
}

void AQRWildlife_DriftStalker::OnAttackLanded(AActor* Target)
{
	if (AQRWildlifeBase* Animal = Cast<AQRWildlifeBase>(Target))
	{
		Animal->Slow(float(QRFaunaTraits::HamstringScale), float(QRFaunaTraits::HamstringSeconds));
		return;
	}
	const AQRCharacter* Person = Cast<AQRCharacter>(Target);
	UQRSurvivalComponent* Vitals = Person ? Person->Survival.Get() : nullptr;
	// Never on top of a broken leg: a second one would count as a worse one.
	if (!Vitals || Vitals->bIsDead || Vitals->HasInjury(EQRInjuryType::Fracture) ||
		FMath::FRand() >= QRFaunaTraits::HamstringPersonChance) return;
	Vitals->AddInjury(EQRInjuryType::Fracture, EQRInjurySeverity::Minor);
	Tell(Person, FText::FromString(TEXT("The Drift Stalker takes your leg out. A splint will set it.")));
}
