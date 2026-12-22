#include "Wildlife/QRWildlife_LatchfinMite.h"
#include "Wildlife/QRWildlife_MilkbladderHerdling.h"
#include "Wildlife/QRFaunaTraits.h"
#include "QRWildlifeAIController.h"
#include "QRMountHusbandryComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"

AQRWildlife_LatchfinMite::AQRWildlife_LatchfinMite()
{
	SpeciesId          = FName("ANI_LATCHFIN_MITE");
	SpeciesDisplayName = FText::FromString("Latchfin Mites");
	BehaviorRole       = EQRWildlifeBehaviorRole::Ambient;
	PreferredBiome     = EQRBiomeType::Swamp;
	MaxHealth          = 1.0f;                                    // ours; the bible gives it no health
	MassKg             = 0.02f;
	MoveSpeedWalk      = 180.0f;                                  // ours: the suction hop
	MoveSpeedFlee      = 180.0f;
	ThreatDetectionRadius = 100.0f;
	NoiseFactor        = 0.02f;
	Lurk               = ELurk::Herd;                             // hosts pass by there

	// Model: 3.9 x 2.6 x 1.0 cm. Kept at that size, not fitted to the capsule.
	BodyLengthMeters   = 0.04f;
	BodyHeightMeters   = 0.01f;
	bAutoFitMeshToBody = false;
	AttackDamage       = 0.0f;

	Patch = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Patch"));
	Patch->SetupAttachment(RootComponent);
	Patch->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Patch->SetCastShadow(false);
}

void AQRWildlife_LatchfinMite::BeginPlay()
{
	Super::BeginPlay();
	UStaticMesh* One = LoadObject<UStaticMesh>(nullptr,
		TEXT("/Game/Meshes/wildlife/SM_ANI_LATCHFIN_MITE.SM_ANI_LATCHFIN_MITE"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!Patch || !One) return;
	Patch->SetStaticMesh(One);
	Patch->SetCullDistance(6000.0f);
	// Same patch on every machine: seeded by where it stands.
	const FVector Here = GetActorLocation();
	FRandomStream Rng(int32(Here.X * 0.37) ^ int32(Here.Y * 0.73));
	const float Floor = -GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	for (int32 I = 0; I < PatchCount; ++I)
	{
		const float Turn = Rng.FRandRange(0.0f, 360.0f);
		const float Out = Rng.FRandRange(4.0f, 35.0f);
		const FVector At(FMath::Cos(FMath::DegreesToRadians(Turn)) * Out, FMath::Sin(FMath::DegreesToRadians(Turn)) * Out, Floor);
		Patch->AddInstance(FTransform(FRotator(0.0f, Rng.FRandRange(0.0f, 360.0f), 0.0f), At));
	}
}

bool AQRWildlife_LatchfinMite::SpeciesThink(AQRWildlifeAIController& Brain, float Now)
{
	const double Step = LastThinkAt > 0.0 ? FMath::Min(double(Now) - LastThinkAt, 2.0) : 0.0;
	LastThinkAt = Now;
	const FVector Here = GetActorLocation();

	AQRWildlifeBase* On = Host.Get();
	if (On && (On->IsDead() || FVector::DistSquared(On->GetActorLocation(), Here) >
		QRFaunaTraits::MiteSeekCm * QRFaunaTraits::MiteSeekCm * 4.0)) On = nullptr;
	if (!On && Now >= NextSeekAt)
	{
		// Nearest large animal that is not a hunter.
		NextSeekAt = Now + 2.0;
		double Best = QRFaunaTraits::MiteSeekCm * QRFaunaTraits::MiteSeekCm;
		for (TActorIterator<AQRWildlifeBase> It(GetWorld()); It; ++It)
		{
			if (It->IsDead() || It->BehaviorRole == EQRWildlifeBehaviorRole::Predator ||
				It->MassKg < QRFaunaTraits::MiteHostMinKg) continue;
			const double D2 = FVector::DistSquared(It->GetActorLocation(), Here);
			if (D2 < Best) { Best = D2; On = *It; }
		}
	}
	Host = On;
	if (!On)
	{
		Brain.WanderRadius = 400.0f;
		return false;
	}

	const FVector There = On->GetActorLocation();
	const double Reach = QRFaunaTraits::MiteLatchCm + On->GetCapsuleComponent()->GetScaledCapsuleRadius();
	Brain.MoveHome(There);
	Brain.WanderRadius = 150.0f;
	if (FVector::Dist2D(There, Here) > Reach)
	{
		// Hop after it.
		SetAIState(EQRWildlifeAIState::Wandering);
		Brain.WalkTo(There);
		return true;
	}
	if (UQRMountHusbandryComponent* Care = On->FindComponentByClass<UQRMountHusbandryComponent>())
	{
		if (Care->bIsTamed) Care->ApplyStress(float(QRFaunaTraits::MiteStress(Step)));
	}
	if (AQRWildlife_MilkbladderHerdling* Milker = Cast<AQRWildlife_MilkbladderHerdling>(On)) Milker->NoteMites(Now);
	return false;
}

void AQRWildlife_LatchfinMite::OnDied_Implementation(AActor* Killer)
{
	// Nothing is left of a crushed patch.
	if (Patch) Patch->SetVisibility(false);
	Super::OnDied_Implementation(Killer);
}
