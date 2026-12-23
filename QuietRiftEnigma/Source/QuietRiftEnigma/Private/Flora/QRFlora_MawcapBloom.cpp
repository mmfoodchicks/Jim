#include "Flora/QRFlora_MawcapBloom.h"
#include "QRCharacter.h"
#include "QRExposureComponent.h"
#include "QRMeshFit.h"
#include "QRSurvivalComponent.h"
#include "QRUISound.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Particles/ParticleSystemComponent.h"
#include "Camera/PlayerCameraManager.h"

AQRFlora_MawcapBloom::AQRFlora_MawcapBloom()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.5f;

	SpeciesId      = FName("PLT_MAWCAP_BLOOM");
	DisplayName    = FText::FromString("Mawcap Bloom");
	MaxHarvestCharges = 2;
	RegrowthTimeHours = 48.0f;
	// Body (2026-12-10): mesh, height, walk-through.
	// Photoreal nature-pass mesh (qr_flora_catalog.py); the old mesh is the
	// fallback until qr_apply_pbr_manifest.py has imported it.
	DefaultMesh    = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/Meshes/Flora/SM_FLR_MAWCAP_BLOOM.SM_FLR_MAWCAP_BLOOM")));
	FallbackMesh   = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/Meshes/Flora/Flora/SM_PLT_MAWCAP_BLOOM.SM_PLT_MAWCAP_BLOOM")));
	TargetHeightCm = 90.0f;
	TreadLine      = NSLOCTEXT("QR", "MawcapCough", "The plant coughs spores at you. Step back until they settle. Crouched, you get past it.");

	HarvestYields.Add({ FName("MAT_MAWCAP_CAP"),   1, 1, 1.0f,  FGameplayTag::RequestGameplayTag("Tool.Knife") });
	HarvestYields.Add({ FName("MAT_SPORE_DUST"),    1, 3, 0.9f,  FGameplayTag::RequestGameplayTag("Tool.Knife") });
}

void AQRFlora_MawcapBloom::OnHarvest_Implementation(AActor* Harvester)
{
	Super::OnHarvest_Implementation(Harvester);
	TriggerSporeBurst();
}

void AQRFlora_MawcapBloom::TriggerSporeBurst()
{
	const UWorld* World = GetWorld();
	if (!World || !HasAuthority()) return;
	const double Now = World->GetTimeSeconds();
	CloudUntil = Now + SporeCloudDuration;
	NextCoughAt = Now + SporeCloudDuration * 2.0;   // it has to draw breath first
	bCloudHangs = true;
	Multicast_Cough();
}

void AQRFlora_MawcapBloom::Multicast_Cough_Implementation()
{
	if (GetNetMode() == NM_DedicatedServer) return;
	QRUISound::PlayCue(this, GetActorLocation(), TEXT("Creature_1-21"), 0.35f, 0.55f);
	if (UParticleSystemComponent* Puff = QRMeshFit::Emit(GetRootComponent(), TEXT("P_Indoor_Myst_Yellow"),
		FVector(0.0f, 0.0f, TargetHeightCm * 0.7f), FRotator::ZeroRotator, 0.55))
	{
		// It drifts off by itself once nothing feeds it any more.
		Puff->bAutoDestroy = true;
		FTimerHandle Done;
		TWeakObjectPtr<UParticleSystemComponent> Weak = Puff;
		GetWorldTimerManager().SetTimer(Done, FTimerDelegate::CreateLambda([Weak]()
		{
			if (Weak.IsValid()) Weak->Deactivate();
		}), FMath::Max(1.0f, SporeCloudDuration - 3.0f), false);
	}
}

void AQRFlora_MawcapBloom::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	const UWorld* World = GetWorld();
	if (!World) return;
	const double Now = World->GetTimeSeconds();
	double ScreenGap = TNumericLimits<double>::Max();
	bCloudHangs = Now < CloudUntil;
	for (auto It = World->GetPlayerControllerIterator(); It; ++It)
	{
		const APlayerController* PC = It->Get();
		if (!PC) continue;
		if (PC->IsLocalController() && PC->PlayerCameraManager)
			ScreenGap = FMath::Min(ScreenGap, FVector::Dist(PC->PlayerCameraManager->GetCameraLocation(), GetActorLocation()));
		if (!HasAuthority()) continue;
		AQRCharacter* Person = Cast<AQRCharacter>(PC->GetPawn());
		if (!Person || (Person->Survival && Person->Survival->bIsDead)) continue;
		const FVector To = Person->GetActorLocation() - GetActorLocation();
		if (FMath::Abs(To.Z) < 350.0f) Near(*Person, To.Size2D(), Now);
	}
	if (GetNetMode() != NM_DedicatedServer) Show(ScreenGap);
}

void AQRFlora_MawcapBloom::Near(AQRCharacter& Person, double GapCm, double Now)
{
	if (!bIsDepleted && GapCm < TreadRadiusCm && Now >= NextCoughAt &&
		!(bCrouchHelps && Person.bIsCrouched) && Person.GetVelocity().SizeSquared2D() > FMath::Square(60.0f))
	{
		TriggerSporeBurst();
		Person.NotifyHUD(TreadLine, EQRNote::Refused);
	}
	if (bCloudHangs && GapCm < SporeBurstRadius && Person.Exposure)
	{
		FQRDangers What;
		What.Taint = SporeStrength;
		Person.Exposure->Feel(What, 0.9f);
	}
}

// ── Prime ──────────────────────────────────────────────────────

AQRFlora_MawcapBloomPrime::AQRFlora_MawcapBloomPrime()
{
	SpeciesId         = FName("PLT_MAWCAP_BLOOM_PRIME");
	DisplayName       = FText::FromString("Mawcap Bloom Prime");
	MaxHarvestCharges = 4;
	RegrowthTimeHours = 120.0f;
	TargetHeightCm    = 190.0f;
	SporeBurstRadius  = 700.0f;
	SporeStrength     = 0.9f;
	SporeCloudDuration = 16.0f;
	TreadRadiusCm     = 260.0f;
	for (FQRHarvestYield& Y : HarvestYields)
	{
		Y.MinQuantity += 1;
		Y.MaxQuantity += 2;
	}
}

void AQRFlora_MawcapBloomPrime::BeginPlay()
{
	Super::BeginPlay();
	// Rot green over the parent's body until it has rings of its own.
	for (int32 I = 0; NodeMesh && I < NodeMesh->GetNumMaterials(); ++I)
	{
		if (UMaterialInstanceDynamic* Skin = NodeMesh->CreateDynamicMaterialInstance(I))
			Skin->SetVectorParameterValue(TEXT("Tint"), FLinearColor(0.46f, 0.52f, 0.28f));
	}
}

void AQRFlora_MawcapBloomPrime::Near(AQRCharacter& Person, double GapCm, double Now)
{
	Super::Near(Person, GapCm, Now);
	if (bIsDepleted || GapCm > FogRadius || !Person.Exposure) return;
	if (Now >= NextWordAt)
	{
		NextWordAt = Now + 60.0;
		Person.NotifyHUD(NSLOCTEXT("QR", "MawcapPrime", "Spore fog hangs round the plant and doesn't settle. A respirator and a sealed suit keep it out."),
			EQRNote::Refused);
	}
	// Thinner than a cough, but it never ends.
	FQRDangers What;
	What.Taint = SporeStrength * 0.5f;
	Person.Exposure->Feel(What, 0.9f);
}

void AQRFlora_MawcapBloomPrime::Show(double GapCm)
{
	const bool bWanted = !bIsDepleted && GapCm < (Fog && Fog->IsActive() ? 9000.0 : 7500.0);
	if (bWanted && !Fog)
		Fog = QRMeshFit::Emit(GetRootComponent(), TEXT("P_Indoor_Myst_Yellow"), FVector(0.0f, 0.0f, 90.0f), FRotator::ZeroRotator, 1.4);
	else if (bWanted && !Fog->IsActive()) Fog->Activate(false);
	else if (!bWanted && Fog && Fog->IsActive()) Fog->Deactivate();
}
