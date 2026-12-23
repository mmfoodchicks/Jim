#include "Flora/QRFlora_ResinChimney.h"
#include "QRCharacter.h"
#include "QRExposureComponent.h"
#include "QRMeshFit.h"
#include "QRPlantRules.h"
#include "QRPlantTouch.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "Particles/ParticleSystemComponent.h"
#include "Net/UnrealNetwork.h"

AQRFlora_ResinChimney::AQRFlora_ResinChimney()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.5f;
	SpeciesId      = FName("PLT_RESIN_CHIMNEY");
	DisplayName    = FText::FromString("Resin Chimney");
	MaxHarvestCharges = 4;
	RegrowthTimeHours = 16.0f;
	// Body (2026-12-10): mesh, height, walk-through.
	// Photoreal nature-pass mesh (qr_flora_catalog.py); the old mesh is the
	// fallback until qr_apply_pbr_manifest.py has imported it.
	DefaultMesh    = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/Meshes/Flora/SM_FLR_RESIN_CHIMNEY.SM_FLR_RESIN_CHIMNEY")));
	FallbackMesh   = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/ScifiJungle/Models/Nature/Foliage/Jungle/SM_Jungle_Spore2.SM_Jungle_Spore2")));
	TargetHeightCm = 140.0f;

	HarvestYields.Add({ FName("MAT_RESIN_BLOCK"), 1, 3, 1.0f, FGameplayTag::RequestGameplayTag("Tool.Knife") });
}

bool AQRFlora_ResinChimney::Blows() const
{
	const AGameStateBase* State = GetWorld()->GetGameState();
	const FVector At = GetActorLocation();
	return !bIsDepleted && State && QRPlant::Vents(State->GetServerWorldTimeSeconds(),
		uint32(FMath::Abs(FMath::RoundToInt64(At.X * 0.01) * 31 + FMath::RoundToInt64(At.Y * 0.01) * 17)));
}

void AQRFlora_ResinChimney::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	const bool bBlows = Blows();
	if (HasAuthority() && bBlows)
	{
		TArray<AQRCharacter*> People;
		QRPlantTouch::Near(this, ResinMistRadius, People);
		for (AQRCharacter* Person : People)
		{
			if (!Person->Exposure) continue;
			FQRDangers What;
			What.Air = QRPlant::MistAir;
			Person->Exposure->Feel(What, 0.9f, QRAir::EFrom::Vents);
			if (GetWorld()->GetTimeSeconds() < NextWordAt) continue;
			NextWordAt = GetWorld()->GetTimeSeconds() + 60.0;
			Person->NotifyHUD(NSLOCTEXT("QR", "ResinMist", "The chimney blows warm resin mist and you can't breathe in it. Cut the resin between two puffs."), EQRNote::Refused);
		}
	}
	if (GetNetMode() == NM_DedicatedServer) return;
	const APlayerController* Eyes = GetWorld()->GetFirstPlayerController();
	const bool bSeen = bBlows && Eyes && Eyes->PlayerCameraManager &&
		FVector::DistSquared(Eyes->PlayerCameraManager->GetCameraLocation(), GetActorLocation()) < FMath::Square(6000.0);
	if (bSeen && !Mist) Mist = QRMeshFit::Emit(GetRootComponent(), TEXT("P_Steam"), FVector(0.0f, 0.0f, TargetHeightCm), FRotator::ZeroRotator, 0.8);
	else if (bSeen && !Mist->IsActive()) Mist->Activate(false);
	else if (!bSeen && Mist && Mist->IsActive()) Mist->Deactivate();
}

void AQRFlora_ResinChimney::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AQRFlora_ResinChimney, CollarThickness);
}
