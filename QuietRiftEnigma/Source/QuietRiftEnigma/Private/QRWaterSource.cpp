#include "QRWaterSource.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Math/RandomStream.h"

namespace
{
	const TCHAR* const QRWaterPlanePath =
		TEXT("/Game/ScifiJungle/Models/Nature/Terrain/SM_Water_Plane.SM_Water_Plane");

	const TCHAR* const QRLilyPaths[] = {
		TEXT("/Game/ScifiJungle/Models/Nature/Foliage/Jungle/SM_Jungle_Waterlily1.SM_Jungle_Waterlily1"),
		TEXT("/Game/ScifiJungle/Models/Nature/Foliage/Jungle/SM_Jungle_Waterlily2.SM_Jungle_Waterlily2"),
		TEXT("/Game/ScifiJungle/Models/Nature/Foliage/Jungle/SM_Jungle_Waterlily3.SM_Jungle_Waterlily3"),
		TEXT("/Game/ScifiJungle/Models/Nature/Foliage/Jungle/SM_Jungle_Waterlily4.SM_Jungle_Waterlily4"),
	};

	constexpr float QRLilyWidthCm = 60.0f;

	void InitLily(UStaticMeshComponent* C)
	{
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetGenerateOverlapEvents(false);
		C->SetCanEverAffectNavigation(false);
		C->SetCastShadow(false);
		C->SetVisibility(false);
	}
}

AQRWaterSource::AQRWaterSource()
{
	SpeciesId      = FName(TEXT("WTR_FreshPool"));
	DisplayName    = NSLOCTEXT("QR", "FreshPool", "Fresh Pool");
	PreferredBiome = EQRBiomeType::RiverFlat;

	// Never harvested (the character's water branch runs first), so the
	// charges never move and the streamer stores nothing for a pool.
	MaxHarvestCharges        = 1;
	RegrowthTimeHours        = 0.0f;
	ResearchPointsPerHarvest = 0.0f;

	DefaultMesh   = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(QRWaterPlanePath));
	TargetWidthCm = 350.0f;
	MeshZOffsetCm = 3.0f;   // above the ground: no z-fighting (Fable W1)

	LilyA = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("LilyA"));
	LilyA->SetupAttachment(NodeRoot);
	InitLily(LilyA);
	LilyB = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("LilyB"));
	LilyB->SetupAttachment(NodeRoot);
	InitLily(LilyB);
}

AQRWaterSource_Brine::AQRWaterSource_Brine()
{
	SpeciesId   = FName(TEXT("WTR_BrinePool"));
	DisplayName = NSLOCTEXT("QR", "BrinePool", "Brine Pool");
	PreferredBiome = EQRBiomeType::BurnZone;
	bBrine = true;
}

FText AQRWaterSource::GetInteractVerb() const
{
	return NSLOCTEXT("QR", "VerbDrink", "Drink");
}

void AQRWaterSource::GetMeshPaths(TArray<FSoftObjectPath>& Out)
{
	Out.AddUnique(FSoftObjectPath(QRWaterPlanePath));
	for (const TCHAR* P : QRLilyPaths) Out.AddUnique(FSoftObjectPath(P));
}

void AQRWaterSource::BeginPlay()
{
	Super::BeginPlay();   // ApplyBodyMesh: plane scaled to TargetWidthCm
	PlaceLilies();
}

void AQRWaterSource::PlaceLilies()
{
	if (bBrine || !LilyA || !LilyB) return;

	// Seeded from the location (replicated in the spawn), not NodeId
	// (server-only), so every machine floats the same lilies.
	const FVector L = GetActorLocation();
	FRandomStream Rng(static_cast<int32>(HashCombine(
		GetTypeHash(FMath::RoundToInt(L.X)), GetTypeHash(FMath::RoundToInt(L.Y)))));
	const int32 Count = Rng.RandRange(1, 2);
	UStaticMeshComponent* Lilies[] = { LilyA.Get(), LilyB.Get() };
	const float PoolRadius = TargetWidthCm * 0.5f;

	for (int32 i = 0; i < 2; ++i)
	{
		UStaticMeshComponent* C = Lilies[i];
		const int32 Pick = Rng.RandRange(0, static_cast<int32>(UE_ARRAY_COUNT(QRLilyPaths)) - 1);
		const float Ang  = Rng.FRandRange(0.0f, 2.0f * PI);
		const float Rad  = Rng.FRandRange(0.25f, 0.6f) * PoolRadius;
		const float Yaw  = Rng.FRandRange(0.0f, 360.0f);
		if (i >= Count) { C->SetVisibility(false); continue; }

		UStaticMesh* M = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(QRLilyPaths[Pick])).LoadSynchronous();
		if (!M) { C->SetVisibility(false); continue; }
		C->SetStaticMesh(M);

		// Uniform scale to ~60 cm across, base on the water surface.
		const FBoxSphereBounds B = M->GetBounds();
		const float W = FMath::Max(1.0f, FMath::Max(B.BoxExtent.X, B.BoxExtent.Y) * 2.0f);
		const float S = FMath::Clamp(QRLilyWidthCm / W, 0.01f, 100.0f);
		const float BaseZ = (B.Origin.Z - B.BoxExtent.Z) * S;
		C->SetRelativeScale3D(FVector(S));
		C->SetRelativeLocationAndRotation(
			FVector(FMath::Cos(Ang) * Rad, FMath::Sin(Ang) * Rad, MeshZOffsetCm + 0.5f - BaseZ),
			FRotator(0.0f, Yaw, 0.0f));
		C->SetVisibility(true);
	}
}
