#include "Wildlife/QRWildlife_SiltHounds.h"
#include "Wildlife/QRFaunaTraits.h"
#include "QRWildlifeAIController.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"

AQRWildlife_SiltHounds::AQRWildlife_SiltHounds()
{
	SpeciesId          = FName("PRD_SILT_HOUNDS");
	SpeciesDisplayName = FText::FromString("Silt Hound");
	BehaviorRole       = EQRWildlifeBehaviorRole::Predator;
	PreferredBiome     = EQRBiomeType::Swamp;
	MaxHealth          = 149.0f;                                  // bible 140 with 6% damage reduction
	MassKg             = 40.0f;                                   // ours
	MoveSpeedWalk      = float(QRFaunaTraits::WalkCm(3.2));       // bible 3.2 m/s
	MoveSpeedFlee      = float(QRFaunaTraits::FleeCm(3.2));
	MoveSpeedCharge    = float(QRFaunaTraits::FleeCm(3.2));       // after the burst
	BuriedDetectionRadius   = float(QRFaunaTraits::HoundRiseCm);
	SurfacedDetectionRadius = 1600.0f;                            // ours
	ThreatDetectionRadius   = BuriedDetectionRadius;
	ReburyCooldownSeconds   = 15.0f;                              // ours
	Lurk               = ELurk::Water;                            // bible: Waterline_Ambush
	NoiseFactor        = 0.10f;                                   // bible

	// Model: 158 x 30 x 62 cm.
	BodyLengthMeters   = 1.58f;
	BodyHeightMeters   = 0.62f;
	bArmoredHead       = false;
	AttackDamage       = 18.0f;                                   // bible
	AttackRange        = 180.0f;
	AttackIntervalSeconds = 2.5f;                                 // ours: seven of them bite at once
	MawSnapDamage      = 0.0f;

	// The bible gives hunters no yields; these are ours.
	DeathDrops.Reset();
	DeathDrops.Add({ FName("FOD_RAW_MEAT"),     2, 3, 1.0f });
	DeathDrops.Add({ FName("MAT_RAW_HIDE"),     1, 1, 0.7f });
	DeathDrops.Add({ FName("MAT_BONE_MEDIUM"),  1, 2, 0.6f });    // the stabbing limbs
	DeathDrops.Add({ FName("MAT_SINEW_STRAND"), 1, 2, 0.5f });
}

void AQRWildlife_SiltHounds::BeginPlay()
{
	Super::BeginPlay();
	HealthSeen = CurrentHealth;
}

void AQRWildlife_SiltHounds::CallPack(AActor* Threat, double Now)
{
	Voice(EVoice::Charge);
	if (HerdGroupId == 0) return;
	TArray<AQRWildlife_SiltHounds*> Pack;
	for (TActorIterator<AQRWildlife_SiltHounds> It(GetWorld()); It; ++It)
	{
		if (*It == this || It->HerdGroupId != HerdGroupId || It->IsDead() || It->IsDormant()) continue;
		It->CalledUntil = Now + 2.0;
		Pack.Add(*It);
	}
	// Told one by one: the base herd alert pauses between two waves, and a
	// hound that only listened a moment ago has used its wave up.
	for (AQRWildlife_SiltHounds* Mate : Pack)
	{
		if (IsValid(Mate)) Mate->NotifyThreat(Threat);
	}
}

void AQRWildlife_SiltHounds::OnThreatDetected_Implementation(AActor* Threat)
{
	if (!Threat || !GetWorld()) return;
	const double Now = GetWorld()->GetTimeSeconds();
	const bool bHurt = CurrentHealth < HealthSeen - 0.5f;
	HealthSeen = CurrentHealth;
	const bool bRunning = AIState == EQRWildlifeAIState::Fleeing || AIState == EQRWildlifeAIState::Fleeing_Injured;

	if (bIsBuried)
	{
		const FVector To = Threat->GetActorLocation() - GetActorLocation();
		const ACharacter* Walker = Cast<ACharacter>(Threat);
		const bool bCalled = Now < CalledUntil;
		if (!QRFaunaTraits::HoundRises(To.Size(), bCalled || bHurt, Walker && Walker->bIsCrouched))
		{
			// Lies low, unless something has found it from far away.
			if (!bHurt) return;
			Emerge();
			SetAIState(EQRWildlifeAIState::Fleeing);
			return;
		}
		const FVector Facing = To.GetSafeNormal2D();
		if (!Facing.IsNearlyZero()) SetActorRotation(Facing.Rotation());
		Emerge();
		if (!bCalled) CallPack(Threat, Now);
	}
	if (!bRunning) SetAIState(EQRWildlifeAIState::Charging);
}

bool AQRWildlife_SiltHounds::SpeciesThink(AQRWildlifeAIController& /*Brain*/, float Now)
{
	UCharacterMovementComponent* Move = GetCharacterMovement();
	if (!bIsBuried && Move && AIState == EQRWildlifeAIState::Charging)
		Move->MaxWalkSpeed = MoveSpeedCharge * float(QRFaunaTraits::HoundRush(Now - SurfacedAt)) * SlowScale;
	return false;
}

void AQRWildlife_SiltHounds::ShowBuried(bool bBuried)
{
	// About 20 cm of its back stays above the mud.
	SinkBody(bBuried ? 0.68f : 0.0f, bBuried ? 1.2f : 0.15f);
	if (UCapsuleComponent* Body = GetCapsuleComponent())
	{
		// Nobody trips over one that lies low, and the lowered hull takes the
		// shots instead of the empty space above it.
		Body->SetCollisionResponseToChannel(ECC_Pawn, bBuried ? ECR_Ignore : ECR_Block);
		Body->SetCollisionResponseToChannel(ECC_Visibility, bBuried ? ECR_Ignore : ECR_Block);
	}
}
