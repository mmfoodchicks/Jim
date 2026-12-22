#include "Wildlife/QRWildlife_IronstagStalker.h"
#include "../QRSky.h"
#include "Wildlife/QRWildlife_ColonyDog.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"

namespace
{
	// Area hit for the stag's swipe / discharge. A pawn-channel sphere
	// overlap instead of GetAllActorsOfClass(AActor) -- that was a scan of
	// every actor in the world per swing, and it hurt build pieces,
	// herd-mates and the colony dog too.
	void IronstagAreaDamage(AQRWildlife_IronstagStalker* Self, const FVector& Origin,
		float Radius, float Damage)
	{
		UWorld* World = Self ? Self->GetWorld() : nullptr;
		if (!World || Radius <= 0.0f || Damage <= 0.0f) return;

		TArray<FOverlapResult> Overlaps;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(QRIronstagArea), false, Self);
		World->OverlapMultiByObjectType(Overlaps, Origin, FQuat::Identity,
			FCollisionObjectQueryParams(ECC_Pawn), FCollisionShape::MakeSphere(Radius), Params);

		TSet<AActor*> Hit;
		for (const FOverlapResult& O : Overlaps)
		{
			AActor* Target = O.GetActor();
			if (!Target || Target == Self || Hit.Contains(Target)) continue;
			Hit.Add(Target);
			if (const AQRWildlifeBase* W = Cast<AQRWildlifeBase>(Target))
			{
				if (W->IsDead()) continue;
				if (Self->HerdGroupId > 0 && W->HerdGroupId == Self->HerdGroupId) continue;
				if (W->IsA<AQRWildlife_ColonyDog>()) continue;
			}
			UGameplayStatics::ApplyDamage(Target, Damage, Self->GetController(), Self, nullptr);
		}
	}
}

AQRWildlife_IronstagStalker::AQRWildlife_IronstagStalker()
{
	SpeciesId          = FName("PRD_IRONSTAG_STALKER");
	SpeciesDisplayName = FText::FromString("Ironstag Stalker");
	BehaviorRole       = EQRWildlifeBehaviorRole::Predator;
	MaxHealth          = 450.0f;
	MassKg             = 600.0f;
	MoveSpeedWalk      = 280.0f;
	MoveSpeedFlee      = 420.0f;
	ThreatDetectionRadius = 3000.0f;
	NoiseFactor        = 0.3f;

	// Real-world size + attack tuning (apex armoured stag, antler swipes)
	BodyLengthMeters   = 3.2f;
	BodyHeightMeters   = 2.3f;
	AttackDamage       = 40.0f;
	bArmoredHead       = true;   // iron chest plate + ferric antlers -- hit the flank

	DeathDrops.Add({ FName("FOD_IRONSTAG_MEAT"),    4, 7, 1.0f });
	DeathDrops.Add({ FName("MAT_FERRIC_ANTLER"),     2, 2, 1.0f });
	DeathDrops.Add({ FName("MAT_CHEST_PLATE_IRON"),  1, 1, 0.9f });
	DeathDrops.Add({ FName("MAT_IRONSTAG_HIDE"),     2, 3, 0.8f });
	DeathDrops.Add({ FName("MAT_RAW_HIDE"),      1, 2, 0.9f });   // Tanning research supply
	DeathDrops.Add({ FName("FOD_RAW_MEAT"),      1, 3, 1.0f });   // Cookfire / jerky input
	DeathDrops.Add({ FName("MAT_SINEW_STRAND"),  1, 3, 0.9f });
}

void AQRWildlife_IronstagStalker::TriggerAntlerSwipe()
{
	if (!GetWorld()) return;
	const FVector SwipeOrigin = GetActorLocation() + GetActorForwardVector() * AntlerSwipeRadius * 0.5f;
	IronstagAreaDamage(this, SwipeOrigin, AntlerSwipeRadius, AntlerSwipeDamage);
}

void AQRWildlife_IronstagStalker::TriggerStaticDischarge()
{
	if (!GetWorld()) return;
	float Strength = 0.0f;
	const bool bCharged = bMagneticStormActive || QRSky::Now(this, Strength) == QRWeather::ESky::MagneticStorm;
	const float Damage = bCharged ? StaticDischargeDamage * 2.0f : StaticDischargeDamage;
	const FVector Origin = GetActorLocation();
	IronstagAreaDamage(this, Origin, StaticDischargeRadius, Damage);
}

void AQRWildlife_IronstagStalker::OnThreatDetected_Implementation(AActor* Threat)
{
	// Territorial: charges intruders within territory, does not retreat
	SetAIState(EQRWildlifeAIState::Attacking);
}
