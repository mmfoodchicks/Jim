#include "Wildlife/QRWildlife_BasinTreader.h"
#include "Wildlife/QRFaunaTraits.h"
#include "QRWildlifeAIController.h"
#include "QRGameMode.h"
#include "Engine/World.h"

AQRWildlife_BasinTreader::AQRWildlife_BasinTreader()
{
	SpeciesId          = FName("ANI_BASIN_TREADER");
	SpeciesDisplayName = FText::FromString("Basin Treader");
	BehaviorRole       = EQRWildlifeBehaviorRole::Prey;
	PreferredBiome     = EQRBiomeType::OpenField;
	MaxHealth          = 460.0f;                                  // bible
	MassKg             = 420.0f;                                  // ours, from the model; the bible lists 100 kg of cuts
	MoveSpeedWalk      = float(QRFaunaTraits::WalkCm(1.8));       // bible 1.8 m/s
	MoveSpeedFlee      = float(QRFaunaTraits::FleeCm(1.8));
	ThreatDetectionRadius = 700.0f;                               // placid: it lets things come close
	NoiseFactor        = 0.28f;                                   // bible

	// Model: a 2.5 x 4.2 m disc, 1.0 m high.
	BodyLengthMeters   = 4.2f;
	BodyHeightMeters   = 1.0f;
	AttackDamage       = 20.0f;

	DeathDrops.Add({ FName("FOD_RAW_MEAT"),     6, 9, 1.0f });
	DeathDrops.Add({ FName("MAT_RAW_HIDE"),     2, 3, 0.9f });
	DeathDrops.Add({ FName("MAT_BONE_LARGE"),   1, 2, 0.8f });
	DeathDrops.Add({ FName("MAT_SINEW_STRAND"), 2, 4, 0.7f });
}

void AQRWildlife_BasinTreader::OnThreatDetected_Implementation(AActor* Threat)
{
	if (AIState != EQRWildlifeAIState::Fleeing && AIState != EQRWildlifeAIState::Fleeing_Injured)
		SetAIState(EQRWildlifeAIState::Fleeing);
	AlertHerd(Threat);
}

bool AQRWildlife_BasinTreader::SpeciesThink(AQRWildlifeAIController& Brain, float Now)
{
	if (Now < NextTrekAt) return false;
	NextTrekAt = Now + 5.0;
	const AQRGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<AQRGameMode>() : nullptr;
	if (!GM) return false;
	double X = 0.0, Y = 0.0;
	QRFaunaTraits::TrekOffset(HerdGroupId, double(GM->GetTotalGameHours()), X, Y);
	if (!bTrekSet)
	{
		// The circuit passes through where the herd was first met.
		bTrekSet = true;
		TrekCentre = Brain.Home() - FVector(X, Y, 0.0);
	}
	Brain.MoveHome(TrekCentre + FVector(X, Y, 0.0));
	return false;
}
