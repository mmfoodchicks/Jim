#include "QRWaterSource.h"
#include "QRWildlands.h"
#include "ProceduralMeshComponent.h"
#include "Components/SphereComponent.h"
#include "Materials/MaterialInterface.h"
#include "Net/UnrealNetwork.h"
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
		// The authored lily includes a SingleLayerWater slot. Select
		// the conventional mesh path before SetStaticMesh builds a proxy.
		C->bDisallowNanite=true;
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

	NodeMesh->bDisallowNanite=true;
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
	if (bBrine || IsA<AQRWaterSource_Runoff>() || !LilyA || !LilyB) return;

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

AQRWaterSource_Runoff::AQRWaterSource_Runoff()
{
	bAlwaysRelevant = true;
	SpeciesId = TEXT("WTR_Runoff");
	DisplayName = NSLOCTEXT("QR","RunoffName","Meltwater Creek");
}

void AQRWaterSource_Runoff::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AQRWaterSource_Runoff, LayoutSeed);
}

bool AQRWaterSource_Runoff::WithinReach(const FVector& Viewer, double Range) const
{
	const FVector P = (Viewer - GetActorLocation()) * .01;
	return QRWildlands::Bank(LayoutSeed,P.X,P.Y) <= Range*.01 + 1.0 &&
		FMath::Abs(P.Z - QRWildlands::Level(P.Y)) <= Range*.01 + 1.0;
}

void AQRWaterSource_Runoff::BeginPlay()
{
	Super::BeginPlay();
	// The replicated actor is anchored at the pod. Remove every pool
	// target at that pivot, including the default QRInteract sphere.
	InteractSphere->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	NodeMesh->SetVisibility(false);
	LilyA->SetVisibility(false);
	LilyB->SetVisibility(false);

	UProceduralMeshComponent* Sheet = NewObject<UProceduralMeshComponent>(this);
	Sheet->SetupAttachment(NodeRoot);
	Sheet->SetCastShadow(false);
	Sheet->SetCanEverAffectNavigation(false);
	Sheet->SetGenerateOverlapEvents(false);
	Sheet->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Sheet->SetCollisionObjectType(ECC_WorldDynamic);
	Sheet->SetCollisionResponseToAllChannels(ECR_Ignore);
	Sheet->SetCollisionResponseToChannel(InteractTraceChannel,ECR_Block);
	Sheet->bUseComplexAsSimpleCollision = true;
	Sheet->bUseAsyncCooking = false;
	// A flat plane can have a default or non-water first slot. Resolve
	// the creek material directly on the procedural (non-Nanite) sheet.
	UMaterialInterface* Mat = LoadObject<UMaterialInterface>(nullptr,
		TEXT("/Game/ScifiJungle/Materials/Nature/Ground/MI_Water_Jungle.MI_Water_Jungle"));
	if (!Mat && NodeMesh->GetStaticMesh()) Mat=NodeMesh->GetMaterial(0);
	if (Mat) Sheet->SetMaterial(0,Mat);
	else UE_LOG(LogTemp,Warning,TEXT("[QRWater] No creek material found"));

	TArray<FVector> V, N;
	TArray<FVector2D> UV;
	TArray<int32> Indices;
	TArray<FProcMeshTangent> Tangents;
	using QRWildlands::WaterVertex;
	QRWildlands::WaterSurface(LayoutSeed,[&](const WaterVertex& A, const WaterVertex& B, const WaterVertex& C)
	{
		const double Area2 = (B.X-A.X)*(C.Y-A.Y) - (C.X-A.X)*(B.Y-A.Y);
		if (FMath::Abs(Area2) < .0001) return;
		const FVector Normal = FVector::CrossProduct(FVector(C.X-A.X,C.Y-A.Y,C.Z-A.Z),
			FVector(B.X-A.X,B.Y-A.Y,B.Z-A.Z)).GetSafeNormal();
		for (const WaterVertex& P : {A,B,C})
		{
			Indices.Add(V.Num());
			V.Emplace(P.X*100,P.Y*100,P.Z*100);
			N.Add(Normal);
			UV.Emplace(P.X*.125,P.Y*.125);
			Tangents.Emplace(FVector::ForwardVector,false);
		}
	});
	Sheet->CreateMeshSection_LinearColor(0,V,Indices,N,UV,TArray<FLinearColor>(),Tangents,true,false);
	Sheet->RegisterComponent();
	UE_LOG(LogTemp,Log,TEXT("[QRWild] Meltwater Creek: %d triangles, material %s"),
		Indices.Num()/3,*GetNameSafe(Mat));
}
