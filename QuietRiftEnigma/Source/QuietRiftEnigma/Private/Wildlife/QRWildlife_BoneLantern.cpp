#include "Wildlife/QRWildlife_BoneLantern.h"
#include "QRWildlifeAIController.h"
#include "QRGameMode.h"
#include "Components/PointLightComponent.h"
#include "Engine/World.h"
#include "Net/UnrealNetwork.h"

AQRWildlife_BoneLantern::AQRWildlife_BoneLantern()
{
	SpeciesId          = FName("ANI_BONE_LANTERN");
	SpeciesDisplayName = FText::FromString("Bone Lantern");
	BehaviorRole       = EQRWildlifeBehaviorRole::Scavenger;
	PreferredBiome     = EQRBiomeType::OpenField;
	bGroundBodyToFeet  = false;                                   // it floats
	MaxHealth          = 22.0f;                                   // bible
	MassKg             = 1.2f;                                    // ours; the bible lists 0.15 kg of meat
	MoveSpeedWalk      = 90.0f;                                   // bible 2.0 m/s top
	MoveSpeedFlee      = 200.0f;
	ThreatDetectionRadius = 800.0f;
	NoiseFactor        = 0.10f;                                   // bible

	// Model: 63 cm across, 198 cm with the trailing ribs.
	BodyLengthMeters   = 0.63f;
	BodyHeightMeters   = 1.98f;
	AttackDamage       = 0.0f;

	DeathDrops.Add({ FName("MAT_BUOYANT_SAC"), 1, 1, 0.8f });
	DeathDrops.Add({ FName("MAT_BONE_MEDIUM"), 1, 1, 0.4f });

	Glow = CreateDefaultSubobject<UPointLightComponent>(TEXT("Glow"));
	Glow->SetupAttachment(RootComponent);
	Glow->SetRelativeLocation(FVector(0.0f, 0.0f, 55.0f));
	Glow->Intensity = 1200.0f;
	Glow->LightColor = FColor(120, 190, 255);
	Glow->AttenuationRadius = 700.0f;
	Glow->CastShadows = false;
	Glow->SetVisibility(false);
}

void AQRWildlife_BoneLantern::BeginPlay()
{
	Super::BeginPlay();
	OnRep_Glowing();
}

void AQRWildlife_BoneLantern::OnRep_Glowing()
{
	if (Glow) Glow->SetVisibility(bGlowing && !IsDead());
}

bool AQRWildlife_BoneLantern::SpeciesThink(AQRWildlifeAIController& Brain, float /*Now*/)
{
	const AQRGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<AQRGameMode>() : nullptr;
	const bool bNight = GM && GM->IsCurrentlyNight();
	if (bNight != bGlowing)
	{
		bGlowing = bNight;
		OnRep_Glowing();
	}
	Brain.WanderRadius = bNight ? 1800.0f : 300.0f;
	return false;
}

void AQRWildlife_BoneLantern::OnDied_Implementation(AActor* Killer)
{
	bGlowing = false;
	OnRep_Glowing();
	Super::OnDied_Implementation(Killer);
}

void AQRWildlife_BoneLantern::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AQRWildlife_BoneLantern, bGlowing);
}
