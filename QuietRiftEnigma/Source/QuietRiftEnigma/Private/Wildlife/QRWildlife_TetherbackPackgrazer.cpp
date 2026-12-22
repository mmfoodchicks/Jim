#include "Wildlife/QRWildlife_TetherbackPackgrazer.h"
#include "Wildlife/QRFaunaTraits.h"
#include "QRInventoryComponent.h"
#include "QRMountHusbandryComponent.h"

AQRWildlife_TetherbackPackgrazer::AQRWildlife_TetherbackPackgrazer()
{
	SpeciesId          = FName("ANI_TETHERBACK_PACKGRAZER");
	SpeciesDisplayName = FText::FromString("Tetherback Packgrazer");
	BehaviorRole       = EQRWildlifeBehaviorRole::Prey;
	PreferredBiome     = EQRBiomeType::RockyHighland;
	MaxHealth          = 600.0f;                                  // bible
	MassKg             = 750.0f;                                  // ours
	MoveSpeedWalk      = float(QRFaunaTraits::WalkCm(2.0));       // bible 2.0 m/s
	MoveSpeedFlee      = float(QRFaunaTraits::FleeCm(2.0));
	// On a lead it goes faster than its own run; the run clip carries that.
	RunAnimSpeedThreshold = 260.0f;
	ThreatDetectionRadius = 900.0f;                               // ours: Docile_Slow
	NoiseFactor        = 0.30f;                                   // bible

	// Model: 427 x 110 x 222 cm.
	BodyLengthMeters   = 4.27f;
	BodyHeightMeters   = 2.22f;
	AttackDamage       = 20.0f;
	AttackRange        = 300.0f;

	Husbandry = CreateDefaultSubobject<UQRMountHusbandryComponent>(TEXT("Husbandry"));
	Husbandry->bRideable        = false;
	Husbandry->CarryCapacityKg  = 180.0f;                         // bible
	Husbandry->BaseTameDays     = 7.0f;                           // ours: between Courser and Dray
	Husbandry->P_tameFailPerDay = 0.08f;
	Husbandry->PanicThreshold   = 95.0f;                          // "even calmer than the Dray"

	Husbandry->BaseTrainDays    = 12.0f;                          // ours
	Packs = CreateDefaultSubobject<UQRInventoryComponent>(TEXT("Packs"));

	DeathDrops.Add({ FName("FOD_GRAZER_MEAT_LARGE"), 5, 9, 1.0f });
	DeathDrops.Add({ FName("MAT_RAW_HIDE"),          3, 5, 0.9f });
	DeathDrops.Add({ FName("MAT_BONE_HEAVY"),        2, 3, 0.75f });
	DeathDrops.Add({ FName("MAT_SINEW_STRAND"),      2, 4, 0.6f });
}
