#include "Wildlife/QRWildlife_MilkbladderHerdling.h"
#include "Wildlife/QRFaunaTraits.h"
#include "QRCharacter.h"
#include "QRGameMode.h"
#include "QRInventoryComponent.h"
#include "QRItemDefinition.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"

AQRWildlife_MilkbladderHerdling::AQRWildlife_MilkbladderHerdling()
{
	SpeciesId          = FName("ANI_MILKBLADDER_HERDLING");
	SpeciesDisplayName = FText::FromString("Milkbladder Herdling");
	BehaviorRole       = EQRWildlifeBehaviorRole::Prey;
	PreferredBiome     = EQRBiomeType::Grassland;
	MaxHealth          = 120.0f;                                  // bible
	MassKg             = 45.0f;                                   // ours; the bible lists 23.5 kg of cuts
	MoveSpeedWalk      = float(QRFaunaTraits::WalkCm(2.6));       // bible 2.6 m/s
	MoveSpeedFlee      = float(QRFaunaTraits::FleeCm(2.6));
	ThreatDetectionRadius = 1100.0f;
	NoiseFactor        = 0.24f;                                   // bible

	// Model: 166 x 57 x 98 cm.
	BodyLengthMeters   = 1.66f;
	BodyHeightMeters   = 0.98f;
	AttackDamage       = 4.0f;

	DeathDrops.Add({ FName("FOD_RAW_MEAT"),     2, 3, 1.0f });
	DeathDrops.Add({ FName("MAT_RAW_HIDE"),     1, 1, 0.8f });
	DeathDrops.Add({ FName("MAT_SINEW_STRAND"), 1, 2, 0.5f });

	MilkDrops.Add({ FName("FOD_HERDLING_MILK"), 1, 1, 1.0f });
}

void AQRWildlife_MilkbladderHerdling::BeginPlay()
{
	Super::BeginPlay();
	if (!HasAuthority()) return;
	// A herd that streams in again must not be a fresh round of milk: four
	// in ten have some, the rest are part of the way there.
	const AQRGameMode* GM = GetWorld()->GetAuthGameMode<AQRGameMode>();
	const double Hours = GM ? double(GM->GetTotalGameHours()) : 0.0;
	if (FMath::FRand() >= 0.4f) LastMilkedHour = Hours - FMath::FRand() * QRFaunaTraits::MilkEveryHours();
}

void AQRWildlife_MilkbladderHerdling::OnThreatDetected_Implementation(AActor* Threat)
{
	if (AIState != EQRWildlifeAIState::Fleeing && AIState != EQRWildlifeAIState::Fleeing_Injured)
		SetAIState(EQRWildlifeAIState::Fleeing);
	AlertHerd(Threat);
}

bool AQRWildlife_MilkbladderHerdling::ToleratesPerson(const APawn* Person, bool bHurtByThem) const
{
	// Docile: anyone who is not running at it and has not hurt it.
	return Person && !bHurtByThem && CurrentHealth >= MaxHealth * 0.99f && Person->GetVelocity().Size2D() <= 450.0;
}

bool AQRWildlife_MilkbladderHerdling::CanInteract_Implementation(AQRCharacter* By) const
{
	return By && !IsDead();
}

FText AQRWildlife_MilkbladderHerdling::GetInteractPrompt_Implementation(AQRCharacter* /*By*/) const
{
	return FText::FromString(TEXT("Milk"));
}

void AQRWildlife_MilkbladderHerdling::Interact_Implementation(AQRCharacter* By)
{
	if (!By || !HasAuthority() || IsDead() || !By->Inventory) return;
	// The client picked the target; check the reach here.
	const double Reach = By->InteractDistance + GetCapsuleComponent()->GetScaledCapsuleRadius() + 250.0;
	if (FVector::Dist(By->GetActorLocation(), GetActorLocation()) > Reach) return;

	const AQRGameMode* GM = GetWorld()->GetAuthGameMode<AQRGameMode>();
	const double Hours = GM ? double(GM->GetTotalGameHours()) : 0.0;
	if (AIState == EQRWildlifeAIState::Fleeing || AIState == EQRWildlifeAIState::Fleeing_Injured)
	{
		Tell(By, FText::FromString(TEXT("The Herdling will not stand still.")));
		return;
	}
	if (bJuvenile)
	{
		Tell(By, FText::FromString(TEXT("This one is too young to give milk.")));
		return;
	}
	if (GetWorld()->GetTimeSeconds() < MitesUntil)
	{
		Tell(By, FText::FromString(TEXT("Latchfin Mites are on it. It gives no milk until they are gone.")));
		return;
	}
	if (!QRFaunaTraits::MilkReady(Hours, LastMilkedHour))
	{
		const int32 HoursLeft = QRFaunaTraits::MilkHoursLeft(Hours, LastMilkedHour);
		Tell(By, FText::FromString(HoursLeft > 1
			? FString::Printf(TEXT("No milk yet. Try this one again in about %d hours."), HoursLeft)
			: FString(TEXT("No milk yet. Try this one again in about an hour."))));
		return;
	}
	int32 Taken = 0;
	for (const FQRWildlifeDrop& Drop : MilkDrops)
	{
		const UQRItemDefinition* Milk = UQRItemDefinition::FindById(Drop.ItemId);
		const int32 Wanted = FMath::Max(1, FMath::RandRange(Drop.MinQuantity, Drop.MaxQuantity));
		int32 Left = Wanted;
		if (Milk) By->Inventory->TryAddByDefinition(Milk, Wanted, Left);
		Taken += Wanted - Left;
	}
	if (Taken <= 0)
	{
		Tell(By, FText::FromString(TEXT("You have no room for the milk.")));
		return;
	}
	LastMilkedHour = Hours;
	Tell(By, FText::FromString(TEXT("You milk the Herdling. It will have more in about a day.")));
}
