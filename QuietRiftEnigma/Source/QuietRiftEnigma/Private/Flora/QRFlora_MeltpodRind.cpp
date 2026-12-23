#include "Flora/QRFlora_MeltpodRind.h"
#include "Engine/StaticMesh.h"
#include "Net/UnrealNetwork.h"
#include "QRCharacter.h"
#include "QRGameMode.h"
#include "QRPlantRules.h"
#include "QRPlantTouch.h"
#include "Components/PointLightComponent.h"
#include "Engine/World.h"

AQRFlora_MeltpodRind::AQRFlora_MeltpodRind()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 2.0f;
	SpeciesId      = FName("PLT_MELTPOD_RIND");
	DisplayName    = FText::FromString("Meltpod Rind");
	MaxHarvestCharges = 3;
	RegrowthTimeHours = 24.0f;
	// Body (2026-12-10): mesh, height, walk-through.
	// Photoreal nature-pass mesh (qr_flora_catalog.py); the old mesh is the
	// fallback until qr_apply_pbr_manifest.py has imported it.
	DefaultMesh    = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/Meshes/Flora/SM_FLR_MELTPOD_RIND.SM_FLR_MELTPOD_RIND")));
	FallbackMesh   = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/ScifiJungle/Models/Nature/Foliage/Jungle/SM_Jungle_PolypeFlower2.SM_Jungle_PolypeFlower2")));
	TargetHeightCm = 100.0f;

	HarvestYields.Add({ FName("FOD_MELTPOD_GEL"), 1, 2, 1.0f, FGameplayTag() });
}

void AQRFlora_MeltpodRind::BeginPlay()
{
	ShutYields = HarvestYields;
	Super::BeginPlay();
}

void AQRFlora_MeltpodRind::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (const AQRGameMode* Mode = HasAuthority() ? GetWorld()->GetAuthGameMode<AQRGameMode>() : nullptr)
	{
		const bool bOpen = QRPlant::SeamsOpen(Mode->GetDayProgress());
		if (bOpen != bSeamsOpen)
		{
			bSeamsOpen = bOpen;
			HarvestYields = ShutYields;
			for (FQRHarvestYield& Y : HarvestYields)
			{
				Y.MinQuantity = QRPlant::Gel(Y.MinQuantity, bOpen);
				Y.MaxQuantity = QRPlant::Gel(Y.MaxQuantity, bOpen);
			}
		}
	}
	if (GetNetMode() == NM_DedicatedServer) return;
	// A glow in the seams, so that somebody sees it from afar at dusk.
	const bool bGlow = bSeamsOpen && !bIsDepleted;
	if (bGlow && !Seam)
	{
		Seam = NewObject<UPointLightComponent>(this);
		Seam->SetupAttachment(GetRootComponent());
		Seam->SetRelativeLocation(FVector(0.0, 0.0, TargetHeightCm * 0.7));
		Seam->SetLightColor(FLinearColor(1.0f, 0.42f, 0.10f));
		Seam->SetIntensity(320.0f);
		Seam->SetAttenuationRadius(320.0f);
		Seam->SetCastShadows(false);
		Seam->RegisterComponent();
	}
	if (Seam) Seam->SetVisibility(bGlow);
}

FText AQRFlora_MeltpodRind::GetInteractVerb() const
{
	return bSeamsOpen ? NSLOCTEXT("QR", "MeltpodOpen", "Scoop the open") : NSLOCTEXT("QR", "MeltpodShut", "Pry open the");
}

void AQRFlora_MeltpodRind::OnHarvest_Implementation(AActor* Harvester)
{
	Super::OnHarvest_Implementation(Harvester);
	if (bSeamsOpen)
		QRPlantTouch::Reach(Harvester, HarvestHeatDamage,
			NSLOCTEXT("QR", "MeltpodHand", "The gel is hot and burns your hands. Work gloves would stop that."));
	else if (AQRCharacter* Person = Cast<AQRCharacter>(Harvester))
		Person->NotifyHUD(NSLOCTEXT("QR", "MeltpodEarly", "The seams are shut and half the gel stays in. They part around sunset."));
}

void AQRFlora_MeltpodRind::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AQRFlora_MeltpodRind, bSeamsOpen);
}
