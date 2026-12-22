#include "Wildlife/QRWildlife_SutureWisp.h"
#include "Wildlife/QREliteRules.h"
#include "QRCharacter.h"
#include "QRWildlifeAIController.h"

AQRWildlife_SutureWisp::AQRWildlife_SutureWisp()
{
	SpeciesId          = FName("PRD_SUTURE_WISP");
	SpeciesDisplayName = FText::FromString("Suture Wisp");
	BehaviorRole       = EQRWildlifeBehaviorRole::Predator;
	// The ribbon stands on four legs (Visual World Bible, fauna table).
	bGroundBodyToFeet = true;
	MaxHealth          = 180.0f;
	MassKg             = 90.0f;
	MoveSpeedWalk      = 300.0f;
	MoveSpeedFlee      = 500.0f;
	ThreatDetectionRadius = 1800.0f;
	NoiseFactor        = 0.15f;

	// Real-world size + attack tuning (grounded filament predator)
	BodyLengthMeters   = 1.6f;
	BodyHeightMeters   = 1.4f;
	AttackDamage       = 20.0f;

	BindRangeCm        = float(QRElites::Bind.RangeCm);
	BindSeconds        = float(QRElites::Bind.Seconds);
	BindEverySeconds   = float(QRElites::Bind.EverySec);

	DeathDrops.Add({ FName("MAT_WISP_RIBBON"),   2, 4, 1.0f });
	DeathDrops.Add({ FName("MAT_FILAMENT_CORD"),  1, 3, 0.7f });
}

void AQRWildlife_SutureWisp::OnThreatDetected_Implementation(AActor* /*Threat*/)
{
	SetAIState(EQRWildlifeAIState::Attacking);
}

bool AQRWildlife_SutureWisp::SpeciesThink(AQRWildlifeAIController& Brain, float Now)
{
	const bool bClosing = AIState == EQRWildlifeAIState::Charging || AIState == EQRWildlifeAIState::Attacking;
	AActor* Prey = Brain.HuntTarget();
	if (!bClosing || !Prey || Now < NextBindAt) return false;
	const double Gap = FVector::Dist(Prey->GetActorLocation(), GetActorLocation());
	if (Gap > BindRangeCm || !Brain.LineOfSightTo(Prey)) return false;
	NextBindAt = Now + BindEverySeconds;
	Throw(Prey);
	return false;
}

void AQRWildlife_SutureWisp::Throw(AActor* At)
{
	Voice(EVoice::Charge);
	if (AQRCharacter* Person = Cast<AQRCharacter>(At))
	{
		if (Person->Ensnare(BindSeconds))
		{
			Held = Person;
			Tell(Person, FText::FromString(TEXT("Filaments wrap your legs. They let go in a few seconds, or when it dies.")));
		}
	}
	else if (AQRWildlifeBase* Animal = Cast<AQRWildlifeBase>(At))
	{
		Animal->Slow(float(QRElites::BindSpeed), BindSeconds);
	}
}

void AQRWildlife_SutureWisp::OnDied_Implementation(AActor* Killer)
{
	if (AQRCharacter* Person = Held.Get()) Person->ShakeOffSnare();
	Held.Reset();
	Super::OnDied_Implementation(Killer);
}
