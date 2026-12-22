#include "QRSmokeCloud.h"
#include "QRFieldEffects.h"
#include "QRMeshFit.h"
#include "QRSky.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"
#include "Particles/ParticleSystemComponent.h"
#include "Sound/SoundBase.h"

namespace QRSmokeLocal
{
	// Where the puffs sit, in shares of the cloud's radius, and how big.
	struct FPuff { double X, Y, Z, Size; };
	static constexpr FPuff Layout[] =
	{
		{ 0.00,  0.00, -0.15, 2.2},
		{ 0.55,  0.00, -0.20, 1.7}, {-0.28,  0.48, -0.20, 1.7}, {-0.28, -0.48, -0.20, 1.7},
		{ 0.25,  0.45,  0.15, 1.6}, {-0.50,  0.00,  0.15, 1.6}, { 0.25, -0.45,  0.15, 1.6},
	};

	// How long smoke stands in this weather.
	static float LifeIn(const UWorld* World, const FVector& At)
	{
		float Strength = 0.0f;
		const QRWeather::ESky Sky = QRSky::Now(World, Strength);
		const float Torn = Sky == QRWeather::ESky::DustStorm ? 0.6f : Sky == QRWeather::ESky::AcidRain ? 0.5f :
			Sky == QRWeather::ESky::VentEruption ? 0.3f : 0.0f;
		if (Torn <= 0.0f) return 1.0f;
		return 1.0f - Torn * FMath::Clamp(Strength, 0.0f, 1.0f) * (1.0f - QRSky::Cover(World, At));
	}
}

AQRSmokeCloud::AQRSmokeCloud()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.1f;
	bReplicates = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void AQRSmokeCloud::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(AQRSmokeCloud, Life, COND_InitialOnly);
}

AQRSmokeCloud* AQRSmokeCloud::Raise(UWorld* World, const FVector& At)
{
	UQRFieldEffects* Field = World ? World->GetSubsystem<UQRFieldEffects>() : nullptr;
	if (!Field || World->GetNetMode() == NM_Client) return nullptr;
	// The middle hangs a little over the shaft, so standing people are in it.
	const FTransform Where(FRotator::ZeroRotator, At + FVector(0.0, 0.0, 130.0));
	AQRSmokeCloud* Cloud = World->SpawnActorDeferred<AQRSmokeCloud>(StaticClass(), Where, nullptr, nullptr,
		ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!Cloud) return nullptr;
	Cloud->Life = QRSmokeLocal::LifeIn(World, At);
	Cloud->FinishSpawning(Where);
	Cloud->SetLifeSpan(QRField::SmokeSeconds(Cloud->Life));
	Field->AddSmoke(Cloud, Cloud->Life);
	return Cloud;
}

void AQRSmokeCloud::BeginPlay()
{
	Super::BeginPlay();
	if (GetNetMode() == NM_DedicatedServer) return;
	for (const QRSmokeLocal::FPuff& P : QRSmokeLocal::Layout)
		if (UParticleSystemComponent* Puff = QRMeshFit::Emit(GetRootComponent(), TEXT("P_Myst_Strong"),
			FVector(P.X, P.Y, P.Z) * double(QRField::SmokeCm), FRotator::ZeroRotator, P.Size)) Puffs.Add(Puff);
	if (USoundBase* Hiss = LoadObject<USoundBase>(nullptr, TEXT("/Game/Free_Sounds_Pack/cue/Whoosh_4-1_Cue.Whoosh_4-1_Cue"),
		nullptr, LOAD_NoWarn | LOAD_Quiet))
		UGameplayStatics::PlaySoundAtLocation(this, Hiss, GetActorLocation(), 0.6f, 0.6f);
}

void AQRSmokeCloud::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	Age += DeltaTime;
	if (!bThinning && Age >= QRField::SmokeGrow + QRField::SmokeStand * Life) Thin();
}

void AQRSmokeCloud::Thin()
{
	// No new puffs; those in the air fade by themselves.
	bThinning = true;
	for (const TObjectPtr<UParticleSystemComponent>& Puff : Puffs)
		if (Puff) Puff->Deactivate();
	SetActorTickEnabled(false);
}
