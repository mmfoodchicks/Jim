#include "Prologue/QRSignalFlare.h"
#include "Prologue/QRSurfaceWakeRules.h"
#include "QRMeshFit.h"
#include "QRUISound.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"

namespace QRFlare
{
	static constexpr float LightStrength = 90000.f, LightReachCm = 24000.f;
	static const FLinearColor Red(1.f, 0.045f, 0.02f);
	static constexpr double FireCm = 60.0;   // the borrowed flame at scale 1
}

AQRSignalFlare::AQRSignalFlare()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	bAlwaysRelevant = true;   // a light in the sky, wherever the guest stands
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Burner = CreateDefaultSubobject<USceneComponent>(TEXT("Burner"));
	Burner->SetupAttachment(RootComponent);
	Glow = CreateDefaultSubobject<UPointLightComponent>(TEXT("Glow"));
	Glow->SetupAttachment(Burner);
	Glow->SetLightColor(QRFlare::Red);
	Glow->SetAttenuationRadius(QRFlare::LightReachCm);
	Glow->SetIntensity(0.f);
	Glow->SetCastShadows(false);
}

AQRSignalFlare* AQRSignalFlare::Launch(UWorld* World, const FVector& Ground)
{
	if (!World || World->GetNetMode() == NM_Client) return nullptr;
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AQRSignalFlare* Flare = World->SpawnActor<AQRSignalFlare>(StaticClass(), FTransform(Ground), Params);
	if (Flare) Flare->SetLifeSpan(QRSurfaceWake::FlareBurnSeconds + 1.f);
	return Flare;
}

void AQRSignalFlare::BeginPlay()
{
	Super::BeginPlay();
	if (GetNetMode() == NM_DedicatedServer) return;
	// Stand-in: a painted ball in a borrowed flame (ART_NEEDED.md, signal flare).
	if (UStaticMesh* Ball = QRMeshFit::Mesh(TEXT("/Engine/BasicShapes/Sphere")))
	{
		Body = QRMeshFit::Bar(this, Burner, Ball, FVector::ZeroVector, FVector::ForwardVector, FVector::UpVector, FVector(1.0));
		QRMeshFit::Paint(Body, QRFlare::Red);
		if (Body) Body->SetCastShadow(false);
	}
	if (UNiagaraSystem* Fire = LoadObject<UNiagaraSystem>(nullptr,
		TEXT("/Game/Vefects/Free_Fire/Shared/Particles/NS_Fire_Small_Simple.NS_Fire_Small_Simple"), nullptr, LOAD_NoWarn | LOAD_Quiet))
	{
		UNiagaraFunctionLibrary::SpawnSystemAttached(Fire, Burner, NAME_None, FVector::ZeroVector, FRotator::ZeroRotator,
			EAttachLocation::KeepRelativeOffset, true);
	}
	QRUISound::PlayCue(this, GetActorLocation(), TEXT("Whoosh_4-1"), 0.9f, 0.7f);
}

void AQRSignalFlare::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;
	const float Bright = QRSurfaceWake::FlareGlow(Age);
	// It hangs from a small parachute: a slow swing once it is up.
	const double Swing = Age < QRSurfaceWake::FlareClimbSeconds ? 0.0 : 260.0 * FMath::Sin(0.7 * (Age - QRSurfaceWake::FlareClimbSeconds));
	Burner->SetRelativeLocation(FVector(Swing, 0.4 * Swing, QRSurfaceWake::FlareHeightCm(Age)));

	const APlayerController* Viewer = GetWorld()->GetFirstPlayerController();
	const double Off = Viewer && Viewer->PlayerCameraManager
		? FVector::Dist(Viewer->PlayerCameraManager->GetCameraLocation(), Burner->GetComponentLocation()) : 0.0;
	const float Size = QRSurfaceWake::FlareBodyCm(Off);
	Burner->SetRelativeScale3D(FVector(FMath::Max(0.01, Size / QRFlare::FireCm)));
	if (Body) Body->SetWorldScale3D(FVector(FMath::Max(0.001, 0.5 * Size * Bright / 100.0)));
	const float Flicker = 0.85f + 0.15f * FMath::Sin(23.f * Age) * FMath::Sin(9.1f * Age);
	Glow->SetIntensity(QRFlare::LightStrength * Bright * Flicker);
	if (Bright <= 0.f && Age > QRSurfaceWake::FlareClimbSeconds) Burner->SetVisibility(false, true);
}
