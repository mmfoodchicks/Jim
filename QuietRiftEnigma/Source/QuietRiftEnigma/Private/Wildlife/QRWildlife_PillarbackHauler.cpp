#include "Wildlife/QRWildlife_PillarbackHauler.h"
#include "Wildlife/QREliteRules.h"
#include "QRWildlifeAIController.h"
#include "CollisionQueryParams.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "Kismet/GameplayStatics.h"

AQRWildlife_PillarbackHauler::AQRWildlife_PillarbackHauler()
{
	SpeciesId          = FName("ANI_PILLARBACK_HAULER");
	SpeciesDisplayName = FText::FromString("Pillarback Hauler");
	BehaviorRole       = EQRWildlifeBehaviorRole::Prey;
	MaxHealth          = 800.0f;
	MassKg             = 2400.0f;
	MoveSpeedWalk      = 200.0f;
	MoveSpeedFlee      = 350.0f;
	ThreatDetectionRadius = 1200.0f;
	NoiseFactor        = 0.8f;

	// Real-world size + attack tuning (colossal ~10m megafauna; stomps)
	BodyLengthMeters   = 10.0f;
	BodyHeightMeters   = 5.5f;
	AttackDamage       = 55.0f;
	AttackRange        = 500.0f;
	bArmoredHead       = true;   // bone-plated megafauna -- flank/belly only

	DeathDrops.Add({ FName("FOD_HAULER_MEAT_LARGE"), 8, 16, 1.0f });
	DeathDrops.Add({ FName("MAT_PILLAR_BONE"),        4,  8, 0.9f });
	DeathDrops.Add({ FName("MAT_HAULER_HIDE_HEAVY"),  2,  4, 0.8f });
	// What had grown in the cavities along the back.
	DeathDrops.Add({ FName("MAT_MINERAL_SHARD"),      2,  6, 0.75f });
	DeathDrops.Add({ FName("MAT_BONE_DENSE"),         1,  3, 0.6f });
}

void AQRWildlife_PillarbackHauler::OnThreatDetected_Implementation(AActor* /*Threat*/)
{
	// It leaves; whoever is at its feet at that moment gets the stamp.
	SetAIState(EQRWildlifeAIState::Fleeing);
}

bool AQRWildlife_PillarbackHauler::SpeciesThink(AQRWildlifeAIController& Brain, float Now)
{
	const AActor* Threat = Brain.HuntTarget();
	if (Threat && Now >= NextStampAt && AIState != EQRWildlifeAIState::Alert &&
		FVector::Dist(Threat->GetActorLocation(), GetActorLocation()) < StompDamageRadius * 0.8f)
	{
		Stamp(Now);
	}
	return false;
}

void AQRWildlife_PillarbackHauler::Stamp(double Now)
{
	if (!HasAuthority() || IsDead() || !GetWorld()) return;
	NextStampAt = Now + StompEverySeconds;
	Voice(EVoice::Charge);
	const FVector Middle = GetActorLocation();
	// Hurting somebody can run other code, so find them all first.
	TArray<TPair<ACharacter*, float>> Shaken;
	for (TActorIterator<ACharacter> It(GetWorld()); It; ++It)
	{
		if (It->IsA<AQRWildlife_PillarbackHauler>()) continue;   // its own kind keeps its feet
		const FVector At = It->GetActorLocation();
		const double Share = QRElites::StompShare(FVector::Dist2D(At, Middle), StompDamageRadius);
		if (Share <= 0.0 || FMath::Abs(At.Z - Middle.Z) > BodyHeightMeters * 100.0) continue;
		FCollisionQueryParams Query(SCENE_QUERY_STAT(QRStamp), false, this);
		Query.AddIgnoredActor(*It);
		if (GetWorld()->LineTraceTestByChannel(Middle, At, ECC_Visibility, Query)) continue;   // a wall in between
		Shaken.Emplace(*It, StompDamage * float(Share));
	}
	for (const TPair<ACharacter*, float>& Hit : Shaken)
	{
		if (IsValid(Hit.Key)) UGameplayStatics::ApplyDamage(Hit.Key, Hit.Value, GetController(), this, nullptr);
	}
	AQRWildlifeAIController::ReportDisturbance(GetWorld(), this, Middle, 4000.0f, false);
}
