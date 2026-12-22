#include "Wildlife/QRWildlife_GlassjawCluster.h"
#include "Wildlife/QRFaunaTraits.h"
#include "QRWildlifeAIController.h"
#include "Engine/World.h"
#include "EngineUtils.h"

AQRWildlife_GlassjawCluster::AQRWildlife_GlassjawCluster()
{
	SpeciesId          = FName("PRD_GLASSJAW_CLUSTER");
	SpeciesDisplayName = FText::FromString("Glassjaw Cluster");
	BehaviorRole       = EQRWildlifeBehaviorRole::Predator;
	PreferredBiome     = EQRBiomeType::Ravine;
	MaxHealth          = 28.0f;                                   // bible
	MassKg             = 7.0f;                                    // ours: spills its drops, nothing to butcher
	MoveSpeedWalk      = float(QRFaunaTraits::WalkCm(3.8));       // bible 3.8 m/s
	MoveSpeedFlee      = float(QRFaunaTraits::FleeCm(3.8));
	MoveSpeedCharge    = float(QRFaunaTraits::FleeCm(3.8));
	ThreatDetectionRadius = 1400.0f;                              // ours
	NoiseFactor        = 0.25f;                                   // bible

	// Model: 78 x 89 x 30 cm, sixteen jaws.
	BodyLengthMeters   = 0.78f;
	BodyHeightMeters   = 0.30f;
	AttackDamage       = 6.0f;                                    // bible
	AttackRange        = 130.0f;
	AttackIntervalSeconds = 2.0f;                                 // ours

	// The bible gives hunters no yields; these are ours.
	DeathDrops.Add({ FName("MAT_MINERAL_TOOTH"), 2, 4, 0.9f });
	DeathDrops.Add({ FName("MAT_SINEW_STRAND"),  1, 1, 0.5f });
}

int32 AQRWildlife_GlassjawCluster::MatesWithin(const FVector& Spot, double Range) const
{
	int32 Count = 0;
	if (HerdGroupId == 0) return 0;
	for (TActorIterator<AQRWildlife_GlassjawCluster> It(GetWorld()); It; ++It)
	{
		if (*It != this && !It->IsDead() && It->HerdGroupId == HerdGroupId &&
			FVector::DistSquared(It->GetActorLocation(), Spot) <= Range * Range) ++Count;
	}
	return Count;
}

float AQRWildlife_GlassjawCluster::AttackDamageAgainst(const AActor* Target, float Base) const
{
	if (!Target) return Base;
	return float(QRFaunaTraits::Overwhelm(Base, MatesWithin(Target->GetActorLocation(), QRFaunaTraits::GlassjawMateCm)));
}

bool AQRWildlife_GlassjawCluster::SpeciesThink(AQRWildlifeAIController& Brain, float Now)
{
	if (Now < BrokenUntil)
	{
		// Scattered: it runs on whenever it would settle down.
		if (AIState != EQRWildlifeAIState::Fleeing && AIState != EQRWildlifeAIState::Fleeing_Injured) Brain.Bolt(BrokeAt);
		return false;
	}
	if (Now < NextCountAt) return false;
	NextCountAt = Now + 0.5;
	const int32 Alive = 1 + MatesWithin(GetActorLocation(), 1.0e6);
	MostSeen = FMath::Max(MostSeen, Alive);
	if (!QRFaunaTraits::PackBreaks(Alive, MostSeen)) return false;

	// What is left hunts again later, as the smaller group it is now.
	MostSeen = Alive;
	BrokenUntil = Now + QRFaunaTraits::GlassjawBrokenSec;
	const AActor* From = Brain.HuntTarget();
	BrokeAt = From ? From->GetActorLocation() : GetActorLocation();
	Brain.Bolt(BrokeAt);
	return false;
}
