#include "Wildlife/QRWildlife_RidgeCourser.h"
#include "QRInventoryComponent.h"
#include "QRMountHusbandryComponent.h"

AQRWildlife_RidgeCourser::AQRWildlife_RidgeCourser()
{
	SpeciesId          = FName("ANI_RIDGE_COURSER");
	SpeciesDisplayName = FText::FromString("Ridge Courser");
	BehaviorRole       = EQRWildlifeBehaviorRole::Prey;
	MaxHealth          = 200.0f;
	MassKg             = 280.0f;
	MoveSpeedWalk      = 400.0f;
	MoveSpeedFlee      = 550.0f;
	ThreatDetectionRadius = 2200.0f;
	NoiseFactor        = 0.2f;

	// Real-world size + attack tuning (rideable horse-analogue, kicks)
	BodyLengthMeters   = 2.6f;
	BodyHeightMeters   = 1.8f;
	AttackDamage       = 14.0f;

	Husbandry = CreateDefaultSubobject<UQRMountHusbandryComponent>(TEXT("Husbandry"));
	// Coursers are a high-strung breed -- shorter taming, twitchier.
	Husbandry->BaseTameDays         = 5.0f;
	Husbandry->P_tameFailPerDay     = 0.2f;
	Husbandry->StressFromRidingPerHour = 4.0f;
	// Mounts addendum ANI-12: 120 kg rider and cargo, tame in 8 days there;
	// 5 here until days are longer than 20 minutes.
	Husbandry->CarryCapacityKg      = 120.0f;
	Husbandry->RideWalkSpeed        = MoveSpeedWalk;
	Husbandry->RideRunSpeed         = MoveSpeedWalk * MountedSpeedMultiplier;   // 8.8 m/s; a person sprints at 6
	Husbandry->StaminaDrainRun      = 4.0f;    // about 25 s flat out
	Husbandry->BaseTrainDays        = 10.0f;
	Packs = CreateDefaultSubobject<UQRInventoryComponent>(TEXT("Packs"));   // with a pack frame on

	DeathDrops.Add({ FName("FOD_COURSER_MEAT"),  3, 5, 1.0f });
	DeathDrops.Add({ FName("MAT_COURSER_HIDE"),  1, 2, 0.8f });
	DeathDrops.Add({ FName("MAT_VANE_QUILL"),    2, 4, 0.7f });
}

bool AQRWildlife_RidgeCourser::TryMount(AActor* Rider)
{
	return Husbandry && Husbandry->TryMount(Rider);
}

void AQRWildlife_RidgeCourser::Dismount()
{
	if (Husbandry) Husbandry->Dismount();
}
