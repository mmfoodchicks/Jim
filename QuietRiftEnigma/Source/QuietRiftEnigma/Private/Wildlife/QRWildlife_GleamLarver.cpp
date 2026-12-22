#include "Wildlife/QRWildlife_GleamLarver.h"
#include "Wildlife/QRFaunaTraits.h"
#include "QRWildlifeAIController.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Engine/World.h"
#include "Net/UnrealNetwork.h"

AQRWildlife_GleamLarver::AQRWildlife_GleamLarver()
{
	SpeciesId          = FName("ANI_GLEAM_LARVER");
	SpeciesDisplayName = FText::FromString("Gleam Larver");
	BehaviorRole       = EQRWildlifeBehaviorRole::Prey;
	PreferredBiome     = EQRBiomeType::Swamp;
	MaxHealth          = 26.0f;                                   // bible
	MassKg             = 0.9f;                                    // from the bible yields (0.48 kg of cuts)
	MoveSpeedWalk      = float(QRFaunaTraits::WalkCm(3.4));       // bible 3.4 m/s
	MoveSpeedFlee      = float(QRFaunaTraits::FleeCm(3.4));
	ThreatDetectionRadius = 700.0f;
	NoiseFactor        = 0.08f;                                   // bible

	// Model: 72 x 23 x 22 cm.
	BodyLengthMeters   = 0.72f;
	BodyHeightMeters   = 0.22f;
	AttackDamage       = 0.0f;

	DeathDrops.Add({ FName("FOD_RAW_MEAT"), 1, 1, 0.4f });        // 0.4 kg of meat each
}

void AQRWildlife_GleamLarver::OnThreatDetected_Implementation(AActor* Threat)
{
	if (bBurrowed || !Threat || !GetWorld()) return;
	if (SnapAt <= 0.0)
	{
		SnapAt = GetWorld()->GetTimeSeconds();
		FVector Away = (GetActorLocation() - Threat->GetActorLocation()).GetSafeNormal2D();
		if (Away.IsNearlyZero()) Away = GetActorForwardVector();
		LaunchCharacter(Away * 520.0f + FVector(0.0f, 0.0f, 220.0f), true, true);
	}
	SetAIState(EQRWildlifeAIState::Fleeing);
}

bool AQRWildlife_GleamLarver::SpeciesThink(AQRWildlifeAIController& Brain, float Now)
{
	if (bBurrowed)
	{
		if (QRFaunaTraits::LarverSurfaces(Now, BurrowedAt, NearestPersonCm())) SetBurrowed(false);
		return true;
	}
	const UCharacterMovementComponent* Move = GetCharacterMovement();
	if (SnapAt > 0.0 && Now - SnapAt >= QRFaunaTraits::LarverSnapSec && Move && Move->IsMovingOnGround())
	{
		Brain.Halt();
		SetBurrowed(true);
		return true;
	}
	return false;
}

double AQRWildlife_GleamLarver::NearestPersonCm() const
{
	double Best = 1.0e9;
	for (auto It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		const APlayerController* PC = It->Get();
		const APawn* Person = PC ? PC->GetPawn() : nullptr;
		if (Person) Best = FMath::Min(Best, FVector::Dist(Person->GetActorLocation(), GetActorLocation()));
	}
	return Best;
}

void AQRWildlife_GleamLarver::SetBurrowed(bool bDown)
{
	if (bBurrowed == bDown || IsDead()) return;
	bBurrowed = bDown;
	BurrowedAt = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	SnapAt = 0.0;
	if (UCharacterMovementComponent* Move = GetCharacterMovement())
	{
		// No collision under the ground, so it must not fall either.
		if (bDown)
		{
			Move->StopMovementImmediately();
			Move->DisableMovement();
		}
		else Move->SetMovementMode(MOVE_Walking);
	}
	OnRep_Burrowed();
}

void AQRWildlife_GleamLarver::OnRep_Burrowed()
{
	SetActorHiddenInGame(bBurrowed);
	SetActorEnableCollision(!bBurrowed);
}

void AQRWildlife_GleamLarver::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AQRWildlife_GleamLarver, bBurrowed);
}
