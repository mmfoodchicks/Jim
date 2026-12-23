#include "Wildlife/QRWildlife_NeedleMaw.h"
#include "Wildlife/QRFaunaTraits.h"
#include "QRWildlifeAIController.h"
#include "QRCharacter.h"
#include "QRNPCActor.h"
#include "QRSurvivalComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"

AQRWildlife_NeedleMaw::AQRWildlife_NeedleMaw()
{
	SpeciesId          = FName("PRD_NEEDLE_MAW");
	SpeciesDisplayName = FText::FromString("Needle Maw");
	BehaviorRole       = EQRWildlifeBehaviorRole::Predator;
	PreferredBiome     = EQRBiomeType::Grassland;
	MaxHealth          = 160.0f;                                  // bible
	MassKg             = 60.0f;                                   // ours
	// Rooted: the v15 species table gives it speed 0 (the older bestiary 2.0 m/s).
	Lurk               = ELurk::Herd;                             // so it lies where animals walk
	MoveSpeedWalk      = 0.0f;
	MoveSpeedFlee      = 0.0f;
	MoveSpeedCharge    = 0.0f;
	BuriedDetectionRadius   = 200.0f;
	SurfacedDetectionRadius = 200.0f;
	ThreatDetectionRadius   = BuriedDetectionRadius;
	NoiseFactor        = 0.05f;                                   // bible

	// Model: 170 cm across the ring; it stands 160 cm out of the ground when
	// it erupts and its pivot is at ground level.
	BodyLengthMeters   = 1.7f;
	BodyHeightMeters   = 1.6f;
	bAutoFitMeshToBody = false;
	bGroundBodyToFeet  = false;
	AttackDamage       = 22.0f;                                   // bible
	MawSnapDamage      = 0.0f;                                    // it stabs through Strike

	// The soft throat inside the ring, open only while it is up.
	bArmoredHead        = false;
	bAutoCritFromBody   = false;
	CritZoneCenterLocal = FVector(0.0f, 0.0f, 55.0f);
	CritZoneRadiusCm    = 35.0f;

	// The bible gives hunters no yields; these are ours.
	DeathDrops.Reset();
	DeathDrops.Add({ FName("FOD_RAW_MEAT"),        1, 2, 0.8f });
	DeathDrops.Add({ FName("MAT_THORN_QUILL"),     4, 8, 1.0f });
	DeathDrops.Add({ FName("MAT_PREDATOR_GLAND"),  1, 1, 0.4f });
}

void AQRWildlife_NeedleMaw::BeginPlay()
{
	Super::BeginPlay();
	HealthSeen = CurrentHealth;
}

bool AQRWildlife_NeedleMaw::SpeciesThink(AQRWildlifeAIController& Brain, float Now)
{
	if (CurrentHealth < HealthSeen - 0.5f)
		AngryUntil = Now + QRFaunaTraits::NeedleRetractSec + QRFaunaTraits::NeedleRearmSec + 1.0;
	HealthSeen = CurrentHealth;

	if (!bIsBuried)
	{
		if (Now - SurfacedAt < QRFaunaTraits::NeedleRetractSec) return true;
		Rebury();
		ReadyAt = Now + QRFaunaTraits::NeedleRearmSec;
	}
	Brain.Halt();
	if (Now >= ReadyAt) Strike(Now < AngryUntil);
	return true;   // it never walks, so the controller has nothing to do
}

void AQRWildlife_NeedleMaw::Strike(bool bAngry)
{
	const FVector Here = GetActorLocation();
	const double Ground = Here.Z - GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	TArray<AActor*> Struck;
	auto Feel = [&](AActor* Walker, const UCapsuleComponent* Body, double Pace, double Kg, bool bCreeping)
	{
		const FVector There = Walker->GetActorLocation();
		// Feet on this ground: not on a rock above it, not falling past.
		if (FMath::Abs(There.Z - Body->GetScaledCapsuleHalfHeight() - Ground) > 120.0) return;
		const double Gap = FVector::Dist2D(There, Here) - Body->GetScaledCapsuleRadius();
		if (bAngry ? Gap <= QRFaunaTraits::NeedleReachCm
			: QRFaunaTraits::NeedleFeels(Gap, Pace, bCreeping, Kg)) Struck.Add(Walker);
	};

	for (auto It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		const APlayerController* PC = It->Get();
		AQRCharacter* Person = PC ? Cast<AQRCharacter>(PC->GetPawn()) : nullptr;
		// Someone in a saddle is not what touches the ground.
		if (!Person || Person->GetAttachParentActor() || !Person->Survival || Person->Survival->bIsDead) continue;
		Feel(Person, Person->GetCapsuleComponent(), Person->GetVelocity().Size2D(), 80.0, Person->bIsCrouched);
	}
	for (TActorIterator<AQRWildlifeBase> It(GetWorld()); It; ++It)
	{
		if (*It == this || It->IsDead() || It->IsDormant() || It->IsConcealed() || It->SpeciesId == SpeciesId) continue;
		Feel(*It, It->GetCapsuleComponent(), It->GetVelocity().Size2D(), It->MassKg, false);
	}
	const double Now = GetWorld()->GetTimeSeconds();
	for (auto It = Treads.CreateIterator(); It; ++It)
	{
		if (!It.Key().IsValid() || Now - It.Value().When > 2.0) It.RemoveCurrent();
	}
	for (TActorIterator<AQRNPCActor> It(GetWorld()); It; ++It)
	{
		const FVector There = It->GetActorLocation();
		if (FVector::DistSquared2D(There, Here) > FMath::Square(4.0 * QRFaunaTraits::NeedleReachCm)) continue;
		if (It->IsHidden() || !It->CapsuleComp || !It->Survival || It->Survival->bIsDead) continue;
		const FTread* Last = Treads.Find(*It);
		const double Pace = Last && Now > Last->When ? FVector::Dist2D(There, Last->At) / (Now - Last->When) : 0.0;
		Treads.Add(*It, FTread{ There, Now });
		Feel(*It, It->CapsuleComp, Pace, 80.0, false);
	}
	if (Struck.IsEmpty()) return;

	Emerge();
	SetAIState(EQRWildlifeAIState::Attacking);
	Voice(EVoice::Charge);
	for (AActor* Who : Struck)
	{
		if (IsValid(Who)) Stab(Who);
	}
}

void AQRWildlife_NeedleMaw::Stab(AActor* Who)
{
	if (AQRWildlifeBase* Animal = Cast<AQRWildlifeBase>(Who))
	{
		Animal->TakeDamage_Wildlife(AttackDamage, this);
		return;
	}
	const AQRCharacter* Person = Cast<AQRCharacter>(Who);
	const AQRNPCActor* Other = Cast<AQRNPCActor>(Who);
	UQRSurvivalComponent* Vitals = Person ? Person->Survival.Get() : Other ? Other->Survival.Get() : nullptr;
	const float Before = Vitals ? Vitals->Health : 0.0f;
	UGameplayStatics::ApplyDamage(Who, AttackDamage, GetController(), this, nullptr);
	// A shield or good armour that stopped the needles also stops the wound.
	if (!Vitals || Vitals->bIsDead || Before - Vitals->Health < Vitals->BleedInjuryMinDamage ||
		FMath::FRand() >= QRFaunaTraits::NeedleBleedChance) return;
	Vitals->AddInjury(EQRInjuryType::Bleeding, EQRInjurySeverity::Severe);
	if (Person) Tell(Person, FText::FromString(TEXT("A needle went deep. Bandage it before you bleed out.")));
}

void AQRWildlife_NeedleMaw::ShowBuried(bool bBuried)
{
	// 45 cm of needle tips stay above the ground.
	SinkBody(bBuried ? 0.72f : 0.0f, bBuried ? 0.35f : 0.08f);
	if (UCapsuleComponent* Body = GetCapsuleComponent())
	{
		// People and animals walk over the ring, up or down. While it is down
		// the lowered hull takes the shots, not the empty space above it.
		Body->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
		Body->SetCollisionResponseToChannel(ECC_Visibility, bBuried ? ECR_Ignore : ECR_Block);
	}
}
