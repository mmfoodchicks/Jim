#include "Wildlife/QRWildlife_PebbleSkitter.h"
#include "Wildlife/QRFaunaTraits.h"
#include "Engine/World.h"
#include "EngineUtils.h"

AQRWildlife_PebbleSkitter::AQRWildlife_PebbleSkitter()
{
	SpeciesId          = FName("ANI_PEBBLE_SKITTER");
	SpeciesDisplayName = FText::FromString("Pebble Skitter");
	BehaviorRole       = EQRWildlifeBehaviorRole::Prey;
	PreferredBiome     = EQRBiomeType::RockyHighland;
	MaxHealth          = 18.0f;                                   // bible
	MassKg             = 0.6f;                                    // from the bible yields (0.33 kg of cuts)
	MoveSpeedWalk      = float(QRFaunaTraits::WalkCm(4.2));       // bible 4.2 m/s
	MoveSpeedFlee      = float(QRFaunaTraits::FleeCm(4.2));
	ThreatDetectionRadius = 900.0f;
	NoiseFactor        = 0.15f;                                   // bible

	// Model: 18 x 28 x 10 cm. Too small to refit to the capsule's 20 cm floor.
	BodyLengthMeters   = 0.28f;
	BodyHeightMeters   = 0.10f;
	bAutoFitMeshToBody = false;
	AttackDamage       = 0.0f;

	// A quarter of a kilo each: about one cut of meat per four.
	DeathDrops.Add({ FName("FOD_RAW_MEAT"), 1, 1, 0.25f });
}

void AQRWildlife_PebbleSkitter::OnThreatDetected_Implementation(AActor* Threat)
{
	if (!Threat || !GetWorld()) return;
	if (AIState == EQRWildlifeAIState::Fleeing || AIState == EQRWildlifeAIState::Fleeing_Injured) return;
	const double Now = GetWorld()->GetTimeSeconds();
	const bool bBroke = Now < ScatterUntil;
	const double Gap = FVector::Dist(Threat->GetActorLocation(), GetActorLocation());
	if (QRFaunaTraits::Skitter(Gap, CurrentHealth < MaxHealth, bBroke) == QRFaunaTraits::ESkitter::Freeze)
	{
		// Idle with a threat in view: the controller asks again each think
		// and the animal does not move.
		SetAIState(EQRWildlifeAIState::Idle);
		return;
	}
	ScatterUntil = Now + QRFaunaTraits::SkitterScatterSec;
	SetAIState(EQRWildlifeAIState::Fleeing);
	if (bBroke || HerdGroupId == 0) return;
	// This one broke first: the whole swarm goes. Told directly, the herd
	// alert is on a cooldown the frozen swarm keeps using up.
	for (TActorIterator<AQRWildlife_PebbleSkitter> It(GetWorld()); It; ++It)
	{
		AQRWildlife_PebbleSkitter* Mate = *It;
		if (Mate == this || Mate->IsDead() || Mate->HerdGroupId != HerdGroupId || Mate->IsDormant() ||
			FVector::DistSquared(Mate->GetActorLocation(), GetActorLocation()) > 2500.0 * 2500.0) continue;
		Mate->ScatterUntil = ScatterUntil;
		Mate->NotifyThreat(Threat);
	}
}
