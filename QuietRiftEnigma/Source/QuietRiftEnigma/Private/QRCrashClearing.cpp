#include "QRCrashClearing.h"
#include "QRClearingLayout.h"
#include "QRWildlands.h"
#include "QRWoodland.h"
#include "CollisionQueryParams.h"
#include "Engine/StaticMeshActor.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/Pawn.h"
#include "QRGameMode.h"
#include "QRBootLog.h"
#include "ProceduralMeshComponent.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"
#include "Net/UnrealNetwork.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"

namespace QRClearing
{
	template<class T>
	T* Asset(const TCHAR* Path)
	{
		return LoadObject<T>(nullptr, Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
	}

	// Scale by actual mesh bounds, including off-centre pivots on the
	// imported wrecks. Tilted sections sink slightly into their impact bed.
	FTransform Fit(UStaticMesh* Mesh, const FVector& Base, const FRotator& Rotation,
		double SizeCm, bool bHeight, double Sink)
	{
		const FBox Box = Mesh->GetBoundingBox();
		const FVector Size = Box.GetSize();
		const double Scale = SizeCm / FMath::Max(1.0, bHeight ? Size.Z : Size.GetMax());
		FTransform T(Rotation, FVector::ZeroVector, FVector(Scale));
		const FBox Placed = Box.TransformBy(T);
		const FVector Center = Placed.GetCenter();
		T.SetTranslation(Base - FVector(Center.X, Center.Y, Placed.Min.Z + Sink));
		return T;
	}
}

AQRCrashClearing::AQRCrashClearing()
{
	bReplicates = true;
	bAlwaysRelevant = true;
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
	PrimaryActorTick.TickInterval = .08f;
	Ground = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("ImpactTerrain"));
	SetRootComponent(Ground);
	Ground->SetCollisionProfileName(TEXT("BlockAll"));
	Ground->SetCollisionObjectType(ECC_WorldStatic);
	Ground->bUseComplexAsSimpleCollision = true;
	Ground->bUseAsyncCooking = false; // POIs and wildlife trace it on the next step
	Ground->SetCanEverAffectNavigation(true);
}

void AQRCrashClearing::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const
{
	Super::GetLifetimeReplicatedProps(Out);
	DOREPLIFETIME(AQRCrashClearing, LayoutSeed);
	DOREPLIFETIME(AQRCrashClearing, Pads);
	DOREPLIFETIME(AQRCrashClearing, GroveMap);
}

void AQRCrashClearing::BeginPlay()
{
	Super::BeginPlay();
	SetActorTickEnabled(HasWildlands() && GetNetMode() != NM_DedicatedServer);
	BuildGround();
	const AQRGameMode* GM = GetWorld()->GetAuthGameMode<AQRGameMode>();
	if (!GM || !GM->IsWorldBuildActive())
	{
		while (!BuildNextSector()) {}
		while (!DressNextLayer()) {}
	}
}

void AQRCrashClearing::BuildGround()
{
	using namespace QRClearing;
	if (!Heights.IsEmpty()) return;
	FQRBootScope Boot(TEXT("Crash clearing terrain"));
	TArray<FVector> V, N;
	TArray<FVector2D> UV;
	TArray<FProcMeshTangent> Tangents;
	TArray<int32> Indices;
	constexpr int32 Count = Side * Side;
	V.Reserve(Count);
	N.Reserve(Count);
	UV.Reserve(Count);
	Heights.Reserve(Count);
	Tangents.Reserve(Count);
	Indices.Reserve((Side - 1) * (Side - 1) * 6);
	for (int32 J = 0; J < Side; ++J)
	{
		for (int32 I = 0; I < Side; ++I)
		{
			const int32 X = (I - Half) * Pitch;
			const int32 Y = (J - Half) * Pitch;
			const float Z = static_cast<float>((HasWildlands() ? QRWildlands::LocalHeight(LayoutSeed,X,Y) : Height(LayoutSeed, X, Y)) * 100);
			Heights.Add(Z);
			V.Emplace(X * 100.0, Y * 100.0, Z);
			UV.Emplace(X * .25, Y * .25);
			if (I + 1 == Side || J + 1 == Side) continue;
			const int32 A = J * Side + I;
			Indices.Append({A, A + Side, A + 1, A + 1, A + Side, A + Side + 1});
		}
	}
	for (int32 K = 0; K < Count; ++K)
	{
		const FVector DX = V[K % Side == Side - 1 ? K : K + 1] - V[K % Side == 0 ? K : K - 1];
		const FVector DY = V[K + Side >= Count ? K : K + Side] - V[K < Side ? K : K - Side];
		N.Add(FVector::CrossProduct(DX, DY).GetSafeNormal());
		Tangents.Emplace(DX.GetSafeNormal(), false);
	}
	UMaterialInterface* Mat = Asset<UMaterialInterface>(TEXT("/Game/QuietRift/Materials/Ground/MI_QR_Ground_MossMat.MI_QR_Ground_MossMat"));
	if (!Mat) Mat = Asset<UMaterialInterface>(TEXT("/Game/QuietRift/Materials/Ground/MI_QR_Ground_Basalt.MI_QR_Ground_Basalt"));
	if (!Mat) Mat = Asset<UMaterialInterface>(TEXT("/Game/ScifiJungle/Materials/Nature/Ground/MI_Soil_Jungle.MI_Soil_Jungle"));
	if (Mat) Ground->SetMaterial(0, Mat);
	else UE_LOG(LogTemp, Warning, TEXT("[QRClearing] No scanned surface found. Check the nature import."));
	Ground->CreateMeshSection_LinearColor(0, V, Indices, N, UV, TArray<FLinearColor>(), Tangents, true, false);
	UE_LOG(LogTemp, Log, TEXT("[QRClearing] seed %d at %s, %d terrain triangles, material %s"),
		LayoutSeed, *GetActorLocation().ToString(), Indices.Num() / 3, *GetNameSafe(Mat));
}

// Exact interpolation on the same triangle diagonal as the collision mesh.
// This avoids thousands of traces and never plants a bush on another bush.
double AQRCrashClearing::GroundCm(double X, double Y) const
{
	using namespace QRClearing;
	const double GX = X / Pitch + Half, GY = Y / Pitch + Half;
	const int32 I = FMath::FloorToInt32(GX), J = FMath::FloorToInt32(GY);
	if (I < 0 || J < 0 || I >= Side - 1 || J >= Side - 1) return 0;
	const int32 A = J * Side + I;
	const double U = GX - I, V = GY - J;
	if (U + V <= 1)
		return Heights[A] * (1 - U - V) + Heights[A + 1] * U + Heights[A + Side] * V;
	return Heights[A + Side + 1] * (U + V - 1) + Heights[A + 1] * (1 - V) + Heights[A + Side] * (1 - U);
}

bool AQRCrashClearing::DressNextLayer()
{
	switch (NextLayer++)
	{
	case 0: BuildWreck(); return false;
	case 1: BuildForest(false); return false;
	case 2: BuildForest(true); break;
	default: break;
	}
	return true;
}

void AQRCrashClearing::BuildWreck()
{
	using namespace QRClearing;
	FQRBootScope Boot(TEXT("First Impact Cryo Fan"));
	// A torn-off cradle at the end of a narrowing skid. Visual remains
	// only. No third hero POI, key, loot roll or mission id.
	auto Piece = [this](const TCHAR* Name, double X, double Y, double Width, FRotator R, double Sink)
	{
		const FString Path = FString::Printf(TEXT("/Game/Meshes/POIProps/%s.%s"), Name, Name);
		UStaticMesh* Mesh = QRClearing::Asset<UStaticMesh>(*Path);
		if (!Mesh)
		{
			UE_LOG(LogTemp, Warning, TEXT("[QRClearing] Missing %s"), *Path);
			return;
		}
		UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
		C->SetupAttachment(Ground);
		C->SetStaticMesh(Mesh);
		C->SetRelativeTransform(QRClearing::Fit(Mesh, FVector(X * 100, Y * 100, GroundCm(X,Y)), R, Width, false, Sink));
		C->SetCollisionProfileName(TEXT("BlockAllDynamic"));
		C->RegisterComponent();
	};
	Piece(TEXT("SM_POI_CryoPodCluster"), 15, -6.6, 560, FRotator(-7, 58, 11), 34);
	Piece(TEXT("SM_POI_AvionicsWreck"), 23, -11, 1130, FRotator(15, -29, -21), 180);
	Piece(TEXT("SM_POI_CommsRelayDebris"), 30, -17, 580, FRotator(-15, 20, 31), 95);
	Piece(TEXT("SM_POI_LuggageWreck"), 35, -13, 305, FRotator(8, 35, -7), 31);
	if (GetNetMode() == NM_DedicatedServer) return;
	if (UNiagaraSystem* FX = Asset<UNiagaraSystem>(TEXT("/Game/Vefects/Free_Fire/Shared/Particles/NS_Fire_Medium_Smoke.NS_Fire_Medium_Smoke")))
	{
		UNiagaraFunctionLibrary::SpawnSystemAttached(FX, Ground, NAME_None, FVector(2140,-890,70),
			FRotator::ZeroRotator, EAttachLocation::KeepRelativeOffset, true);
	}
	UMaterialInterface* Scar = Asset<UMaterialInterface>(TEXT("/Game/QuietRift/Materials/Ground/MI_QR_Ground_WetSilt.MI_QR_Ground_WetSilt"));
	if (!Scar) Scar = Asset<UMaterialInterface>(TEXT("/Game/ScifiJungle/Materials/Nature/Ground/MI_Soil.MI_Soil"));
	if (!Scar) return;
	UProceduralMeshComponent* Trail = NewObject<UProceduralMeshComponent>(this);
	Trail->SetupAttachment(Ground);
	Trail->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Trail->SetCanEverAffectNavigation(false);
	Trail->SetMaterial(0, Scar);
	TArray<FVector> V, N;
	TArray<FVector2D> UV;
	TArray<int32> Indices;
	FRandomStream R(LayoutSeed ^ 0x351c);
	for (int32 I = 0; I <= 36; ++I)
	{
		const double X = 11 + .90 * I;
		const double Width = .1 + FMath::Sin(PI * I / 36.0) * (4.8 - .085 * I);
		for (const double Edge : {-1.0, 1.0})
		{
			const double Y = -.48 * X + Edge * Width * R.FRandRange(.77f, 1.25f);
			V.Emplace(X * 100, Y * 100, GroundCm(X,Y) + 3);
			N.Add(FVector::UpVector);
			UV.Emplace(X * .25, Y * .25);
		}
		const int32 A = I * 2;
		if (I < 36) Indices.Append({A,A+1,A+2,A+2,A+1,A+3});
	}
	Trail->CreateMeshSection_LinearColor(0, V, Indices, N, UV, TArray<FLinearColor>(), TArray<FProcMeshTangent>(), false, false);
	Trail->RegisterComponent();
}

void AQRCrashClearing::BuildForest(bool bUnderstory)
{
	using namespace QRClearing;
	if (GetNetMode() == NM_DedicatedServer) return;
	FQRBootScope Boot(bUnderstory ? TEXT("Crash clearing understory") : TEXT("Crash clearing canopy"));
	FRandomStream R(LayoutSeed ^ (bUnderstory ? 0x3d7531 : 0x123ef4));
	// One batched component per mesh. Only the close, resource-streamed
	// trees are solid. Decorative ground cover never intercepts F or nav.
	struct FBatch
	{
		UStaticMesh* Mesh = nullptr;
		TArray<FTransform> Instances;
	};
	FBatch Batches[4];
	if (bUnderstory)
	{
		Batches[0].Mesh = Asset<UStaticMesh>(TEXT("/Game/MWLandscapeAutoMaterial/Meshes/Plants/SM_MWAM_GrassA.SM_MWAM_GrassA"));
		Batches[1].Mesh = Asset<UStaticMesh>(TEXT("/Game/ScifiJungle/Models/Nature/Foliage/Jungle/SM_Jungle_FernBush1.SM_Jungle_FernBush1"));
		Batches[2].Mesh = Asset<UStaticMesh>(TEXT("/Game/Meshes/Flora/SM_FLR_FERRIC_BLOOM.SM_FLR_FERRIC_BLOOM"));
		Batches[3].Mesh = Asset<UStaticMesh>(TEXT("/Game/Meshes/Rocks/SM_NAT_BOULDER_BASALT.SM_NAT_BOULDER_BASALT"));
	}
	else
	{
		Batches[0].Mesh = Asset<UStaticMesh>(TEXT("/Game/ScifiJungle/Models/Nature/Foliage/Jungle/SM_Jungle_Pine1.SM_Jungle_Pine1"));
		Batches[1].Mesh = Asset<UStaticMesh>(TEXT("/Game/ScifiJungle/Models/Nature/Foliage/Jungle/SM_Jungle_Pine2.SM_Jungle_Pine2"));
		Batches[2].Mesh = Asset<UStaticMesh>(TEXT("/Game/Meshes/Flora/SM_FLR_GLASSBARK.SM_FLR_GLASSBARK"));
		if (!Batches[2].Mesh) Batches[2].Mesh = Asset<UStaticMesh>(TEXT("/Game/Meshes/Flora/Trees/SM_TRE_GLASSBARK.SM_TRE_GLASSBARK"));
		Batches[3].Mesh = Asset<UStaticMesh>(TEXT("/Game/Meshes/Flora/SM_FLR_GLASSBARK_SAPLING.SM_FLR_GLASSBARK_SAPLING"));
	}

	auto Add = [&](int32 Kind, double X, double Y, double HeightCm, double Sink)
	{
		const float Yaw = R.FRandRange(0.f, 360.f);
		if (HasWildlands() && (QRWildlands::Bank(LayoutSeed,X,Y) < (bUnderstory ? 1.5 : 4.0)
			|| ((!bUnderstory || Kind != 0) && QRWildlands::CreekPath(X,Y)))) return;
		if (!Batches[Kind].Mesh) Kind = bUnderstory ? 0 : 2;
		FBatch& Batch = Batches[Kind];
		if (!Batch.Mesh) return;
		const FVector Base(X * 100, Y * 100, GroundCm(X,Y));
		Batch.Instances.Add(QRClearing::Fit(Batch.Mesh, Base, FRotator(0,Yaw,0), HeightCm, true, Sink));
	};

	if (!bUnderstory)
	{
		for (int32 I = -29; I <= 29; ++I)
		for (int32 J = -29; J <= 29; ++J)
		{
			const double X = I * 7.5 + R.FRandRange(-2.8f,2.8f);
			const double Y = J * 7.5 + R.FRandRange(-2.8f,2.8f);
			const double D2 = X*X + Y*Y;
			if (D2 < 69*69 || D2 > 218*218) continue;
			const double Grove = Noise(LayoutSeed ^ 0x52a7u, X / 36, Y / 36);
			if (R.FRand() > .24 + .88 * Grove) continue;
			const double Size = R.FRandRange(960.f,1820.f) * (.78 + .43 * Grove);
			const int32 Kind = R.RandRange(0,2);
			Add(Kind, X, Y, Size, Size * .055);
			if (D2 < 125*125 && R.FRand() < .35f)
				Add(3, X + 2.1, Y - 2.7, R.FRandRange(170.f, 425.f), 16);
		}
		// A broken inner fringe leaves sight lines past the original village.
		for (int32 I = 0; I < 230; ++I)
		{
			const double X = R.FRandRange(-65.f,65.f);
			const double Y = R.FRandRange(-65.f,65.f);
			const double D2 = X*X + Y*Y;
			if (D2 < 27*27 || D2 > 65*65 || Open(X,Y) || (D2 > 36*36 && D2 < 45*45)) continue;
			Add(3, X, Y, R.FRandRange(135.f,320.f), 12);
		}
	}
	else
	{
		// Correlated patches instead of uniformly peppering the surface.
		for (int32 I = 0; I < 930; ++I)
		{
			const double X = R.FRandRange(-98.f,98.f);
			const double Y = R.FRandRange(-98.f,98.f);
			if (X*X + Y*Y > 98*98) continue;
			const double Bank = Noise(LayoutSeed ^ 0x6b99u, X / 15, Y / 15);
			const int32 Count = 3 + int32(10 * Bank);
			for (int32 J = 0; J < Count; ++J)
			{
				const double PX = X + R.FRandRange(-3.7f,3.7f);
				const double PY = Y + R.FRandRange(-3.7f,3.7f);
				const double D2 = PX*PX + PY*PY;
				if (D2 < 6*6 || (PX > 10 && PX < 45 && std::abs(PY + .48 * PX) < 5)) continue;
				if (std::abs(PX - 23) < 3 && std::abs(PY - 19) < 3) continue;
				const bool bLow = D2 < 22*22 || Open(PX,PY);
				const float Choice = R.FRand();
				if (bLow || Choice < .74f) Add(0, PX,PY, R.FRandRange(19.f,bLow ? 33.f : 62.f), 4);
				else if (Choice < .92f) Add(1, PX,PY, R.FRandRange(42.f,125.f), 8);
				else if (Choice < .965f) Add(2, PX,PY, R.FRandRange(49.f,110.f), 5);
				else Add(3, PX,PY, R.FRandRange(20.f,140.f), 16);
			}
		}
	}
	int32 Total = 0;
	for (FBatch& Batch : Batches)
	{
		if (Batch.Instances.IsEmpty()) continue;
		UHierarchicalInstancedStaticMeshComponent* H = NewObject<UHierarchicalInstancedStaticMeshComponent>(this);
		H->SetupAttachment(Ground);
		H->SetStaticMesh(Batch.Mesh);
		H->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		H->SetCanEverAffectNavigation(false);
		H->SetCastShadow(!bUnderstory);
		H->SetCullDistances(bUnderstory ? 6500 : 24000, bUnderstory ? 10500 : 31000);
		H->RegisterComponent();
		H->AddInstances(Batch.Instances, false, false, false);
		Total += Batch.Instances.Num();
	}
	UE_LOG(LogTemp, Log, TEXT("[QRClearing] %s: %d instances"),
		bUnderstory ? TEXT("understory") : TEXT("canopy and saplings"), Total);
}

void AQRCrashClearing::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const AQRGameMode* GM = GetWorld()->GetAuthGameMode<AQRGameMode>();
	if (GM && GM->IsWorldBuildActive()) return;
	if (const APawn* Viewer = UGameplayStatics::GetPlayerPawn(this,0))
		StepForest(Viewer->GetActorLocation(),false);
}

void AQRCrashClearing::RefreshForest(const FIntPoint& Center)
{
	using namespace QRWoodland;
	ForestCenter = Center;
	ForestQueue.Reset();
	// Layer 0 carries the canopy three tiles out. Layer 1 carries dense
	// ground cover one tile out. Even a teleport never retains old batches.
	for (auto It = ForestTiles.CreateIterator(); It; ++It)
	{
		const FIntVector K = It->Key;
		const int32 Limit = K.Z == 0 ? Radius : 1;
		if (FMath::Abs(K.X-Center.X) <= Limit && FMath::Abs(K.Y-Center.Y) <= Limit) continue;
		for (auto& Weak : It->Value)
			if (auto* H = Weak.Get()) H->DestroyComponent();
		It.RemoveCurrent();
	}
	// Nearest ring first, with stable ties and no stale pending work.
	EachTile(Center.X,Center.Y,[&](int32 I,int32 J,int32 Layer)
	{
		const FIntVector Key(I,J,Layer);
		if (!ForestTiles.Contains(Key)) ForestQueue.Add(Key);
	});
}

bool AQRCrashClearing::StepForest(const FVector& Viewer, bool bPrime)
{
	if (!HasWildlands() || GetNetMode() == NM_DedicatedServer) return true;
	constexpr double Edge = QRWoodland::Tile * 100.0;
	const FIntPoint Center(FMath::FloorToInt32(Viewer.X/Edge),FMath::FloorToInt32(Viewer.Y/Edge));
	if (Center != ForestCenter) RefreshForest(Center);
	if (ForestQueue.IsEmpty()) return true;
	const FIntVector Key = ForestQueue[0];
	if (bPrime && (FMath::Abs(Key.X-Center.X)>1 || FMath::Abs(Key.Y-Center.Y)>1)) return true;
	ForestQueue.RemoveAt(0);
	BuildForestTile(Key);
	return ForestQueue.IsEmpty();
}

int32 AQRCrashClearing::ForestInstanceCount() const
{
	int32 Total = 0;
	for (const auto& Pair : ForestTiles)
		for (const auto& Weak : Pair.Value)
			if (const auto* H = Weak.Get()) Total += H->GetInstanceCount();
	return Total;
}

void AQRCrashClearing::BuildForestTile(const FIntVector& TileKey)
{
	using namespace QRWoodland;
	const bool bLow = TileKey.Z != 0;
	FForestBatch& Live = ForestTiles.Add(TileKey);
	if (ForestMeshes.IsEmpty())
	{
		for (const TCHAR* Path : {
			TEXT("/Game/ScifiJungle/Models/Nature/Foliage/Jungle/SM_Jungle_Pine1.SM_Jungle_Pine1"),
			TEXT("/Game/ScifiJungle/Models/Nature/Foliage/Jungle/SM_Jungle_Pine2.SM_Jungle_Pine2"),
			TEXT("/Game/Meshes/Flora/SM_FLR_GLASSBARK.SM_FLR_GLASSBARK"),
			TEXT("/Game/Meshes/Flora/SM_FLR_GLASSBARK_SAPLING.SM_FLR_GLASSBARK_SAPLING"),
			TEXT("/Game/MWLandscapeAutoMaterial/Meshes/Plants/SM_MWAM_GrassA.SM_MWAM_GrassA"),
			TEXT("/Game/ScifiJungle/Models/Nature/Foliage/Jungle/SM_Jungle_FernBush1.SM_Jungle_FernBush1"),
			TEXT("/Game/ScifiJungle/Models/Nature/Foliage/Jungle/SM_Jungle_FernBush2.SM_Jungle_FernBush2"),
			TEXT("/Game/Meshes/Rocks/SM_NAT_BOULDER_BASALT.SM_NAT_BOULDER_BASALT")})
		{
			ForestMeshes.Add(QRClearing::Asset<UStaticMesh>(Path));
		}
		if (!ForestMeshes[2]) ForestMeshes[2] = QRClearing::Asset<UStaticMesh>(
			TEXT("/Game/Meshes/Flora/Trees/SM_TRE_GLASSBARK.SM_TRE_GLASSBARK"));
		if (!ForestMeshes[0]) ForestMeshes[0] = ForestMeshes[2];
		if (!ForestMeshes[1]) ForestMeshes[1] = ForestMeshes[0];
		if (!ForestMeshes[2]) ForestMeshes[2] = ForestMeshes[0];
		if (!ForestMeshes[3]) ForestMeshes[3] = QRClearing::Asset<UStaticMesh>(
			TEXT("/Game/ScifiJungle/Models/Nature/Foliage/Jungle/SM_Jungle_Bush1.SM_Jungle_Bush1"));
		if (!ForestMeshes[7]) ForestMeshes[7] = QRClearing::Asset<UStaticMesh>(
			TEXT("/Game/ScifiJungle/Models/Nature/Rocks/SM_Rock_Boulder_1.SM_Rock_Boulder_1"));
	}

	TArray<FTransform> Groups[8];
	const FVector Pod = GetActorLocation()*.01;
	const FCollisionObjectQueryParams StaticGround(ECC_WorldStatic);
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(QRForestGround),false);
	auto Add = [&](int32 Kind, double X, double Y, double HeightCm, double Yaw)
	{
		UStaticMesh* Mesh = ForestMeshes[Kind];
		if (!Mesh || FMath::Abs(X)>=QRWildlands::HalfMap || FMath::Abs(Y)>=QRWildlands::HalfMap) return;
		const FVector Top(X*100,Y*100,15000);
		FHitResult Hit;
		if (!GetWorld()->LineTraceSingleByObjectType(Hit,Top,Top-FVector(0,0,30000),StaticGround,Params)
			|| Hit.ImpactNormal.Z < (Kind < 4 ? .78 : .68) || !Hit.GetComponent() ||
			Hit.GetComponent()->GetCollisionResponseToChannel(ECC_Pawn) != ECR_Block) return;
		if (Hit.GetActor() == this)
		{
			if (!IsTerrain(Hit.GetComponent())) return;
		}
		else if (!Cast<AStaticMeshActor>(Hit.GetActor())) return;
		const double Sink = HeightCm * (Kind == 7 ? .28 : Kind < 4 ? .052 : .11);
		Groups[Kind].Add(QRClearing::Fit(Mesh,Hit.ImpactPoint-GetActorLocation(),
			FRotator(0,Yaw,0),HeightCm,true,Sink));
	};

	const int32 N = bLow ? Width*2 : Width;
	for (int32 J=TileKey.Y*N; J<(TileKey.Y+1)*N; ++J)
	for (int32 I=TileKey.X*N; I<(TileKey.X+1)*N; ++I)
	{
		if (!bLow)
		{
			const auto P = QRWoodland::Cell(LayoutSeed,I,J);
			if (P.Harvest || !Grow(LayoutSeed,I,J,P,Pod.X,Pod.Y,
				GroveDensity(P.X,P.Y),PadDistance(P.X,P.Y))) continue;
			const double H = Noise(LayoutSeed ^ 0xd142u,P.X/65,P.Y/65);
			const double Pick = Random(LayoutSeed ^ 0x983u,I,J);
			const int32 Kind = Pick < .28 ? 0 : Pick < .56 ? 1 : Pick < .88 ? 2 : 3;
			const double Size = Random(LayoutSeed ^ 0xcfa9u,I,J);
			Add(Kind,P.X,P.Y,Kind == 3 ? 220 + 250*Size : 780 + 610*H + 650*Size,
				Random(LayoutSeed ^ 0x447au,I,J)*360);
			continue;
		}

		const double X = (I+Random(LayoutSeed ^ 0x7f24u,I,J))*4;
		const double Y = (J+Random(LayoutSeed ^ 0x12afu,I,J))*4;
		const double DX = X-Pod.X, DY = Y-Pod.Y, R = std::hypot(DX,DY);
		if (R<101 || PadDistance(X,Y)<4 || QRWildlands::Bank(LayoutSeed,DX,DY)<1.5) continue;
		const double Patch = Noise(LayoutSeed ^ 0x8915u,X/18,Y/18);
		const double Lush = Density(GroveDensity(X,Y),R);
		const double Roll = Random(LayoutSeed ^ 0x4282u,I,J);
		const double Size = Random(LayoutSeed ^ 0x57d1u,I,J);
		const double Yaw = Random(LayoutSeed ^ 0xabc6u,I,J)*360;
		if (Roll < .034 && !QRWildlands::CreekPath(DX,DY))
		{
			Add(7,X,Y,25+Size*140,Yaw);
		}
		else if (Roll < Patch*Lush*1.6)
		{
			const bool bFern = Size > .65 && !QRWildlands::CreekPath(DX,DY);
			Add(bFern ? (Size>.83 ? 5 : 6) : 4,X,Y,bFern ? 60+90*Patch : 18+41*Patch,Yaw);
			if (Patch>.53)
				Add(4,X+.74,Y-.58,17+28*Size,Yaw+72);
		}
	}

	for (int32 K=0; K<8; ++K)
	{
		if (Groups[K].IsEmpty()) continue;
		auto* H = NewObject<UHierarchicalInstancedStaticMeshComponent>(this);
		H->SetupAttachment(Ground);
		H->SetStaticMesh(ForestMeshes[K]);
		H->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		H->SetGenerateOverlapEvents(false);
		H->SetCanEverAffectNavigation(false);
		H->SetCastShadow(!bLow);
		H->SetCullDistances(bLow ? 6500 : 28000,bLow ? 9800 : 36000);
		H->RegisterComponent();
		H->AddInstances(Groups[K],false,false,false);
		Live.Add(H);
	}
}
