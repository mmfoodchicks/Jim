#include "QRCrashClearing.h"
#include "QRCollisionCheck.h"
#include "QRClearingLayout.h"
#include "QRWildlands.h"
#include "QRWoodland.h"
#include "QRWildlandDressing.h"
#include "QRCodexArt.h"
#include "HAL/IConsoleManager.h"
#include "QRForaging.h"
#include "Components/PointLightComponent.h"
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
#include "Components/AudioComponent.h"
#include "Particles/ParticleSystem.h"
#include "Sound/SoundBase.h"
#include "EngineUtils.h"
#include "QRWildlifeBase.h"
#include "QRCharacter.h"
#include "Wildlife/QRWildlife_ColonyDog.h"

namespace QRClearing
{
	static TAutoConsoleVariable<float> GrassDensity(
		TEXT("qr.GrassDensity"),1.f,
		TEXT("Extra decorative tufts, 0 to 1. Set before starting a game or loading forest tiles."),
		ECVF_Scalability);

	template<class T>
	T* Asset(const TCHAR* Path)
	{
		return LoadObject<T>(nullptr, Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
	}

	// /Game/Meshes/<Bucket>/SM_QR_<Name> from Codex's packs (Art/Forest,
	// Art/Crash), or null when not imported or qr.CodexArt is 0 -- every
	// caller keeps its older mesh as the fallback.
	UStaticMesh* CodexArt(const TCHAR* Bucket, const TCHAR* Name)
	{
		return QRCodexArt::Mesh(Bucket, Name);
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

void AQRCrashClearing::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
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
	TArray<FLinearColor> Colors;
	const FVector Pod = GetActorLocation()*.01;
	if (HasWildlands()) Colors.Reserve(Count);
	for (int32 K = 0; K < Count; ++K)
	{
		const FVector DX = V[K % Side == Side - 1 ? K : K + 1] - V[K % Side == 0 ? K : K - 1];
		const FVector DY = V[K + Side >= Count ? K : K + Side] - V[K < Side ? K : K - Side];
		N.Add(FVector::CrossProduct(DX, DY).GetSafeNormal());
		Tangents.Emplace(DX.GetSafeNormal(), false);
		if (HasWildlands()) Colors.Add(Surface(Pod.X+V[K].X*.01,Pod.Y+V[K].Y*.01,N.Last().Z));
	}
	UMaterialInterface* Mat = HasWildlands() ? Asset<UMaterialInterface>(
		TEXT("/Game/QuietRift/Materials/Ground/M_QR_Wildlands_Detail.M_QR_Wildlands_Detail")) : nullptr;
	if (!Mat && HasWildlands()) Mat = Asset<UMaterialInterface>(
		TEXT("/Game/QuietRift/Materials/Ground/M_QR_Wildlands.M_QR_Wildlands"));
	if (!Mat) Mat = Asset<UMaterialInterface>(TEXT("/Game/QuietRift/Materials/Ground/MI_QR_Ground_MossMat.MI_QR_Ground_MossMat"));
	if (!Mat) Mat = Asset<UMaterialInterface>(TEXT("/Game/QuietRift/Materials/Ground/MI_QR_Ground_Basalt.MI_QR_Ground_Basalt"));
	if (!Mat) Mat = Asset<UMaterialInterface>(TEXT("/Game/ScifiJungle/Materials/Nature/Ground/MI_Soil_Jungle.MI_Soil_Jungle"));
	if (Mat) Ground->SetMaterial(0, Mat);
	else UE_LOG(LogTemp, Warning, TEXT("[QRClearing] No scanned surface found. Check the nature import."));
	Ground->CreateMeshSection_LinearColor(0, V, Indices, N, UV, Colors, Tangents, true, false);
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
	// Codex's First Impact pieces (Art/Crash/Impact01) replace the older
	// props at the same fit targets and sinks when imported.
	auto Piece = [this](const TCHAR* Name, const TCHAR* Codex, double X, double Y, double Width, FRotator R, double Sink)
	{
		const FString Path = FString::Printf(TEXT("/Game/Meshes/POIProps/%s.%s"), Name, Name);
		UStaticMesh* Mesh = QRClearing::CodexArt(TEXT("POIProps"), Codex);
		if (!Mesh) Mesh = QRClearing::Asset<UStaticMesh>(*Path);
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
		QRCollisionCheck::GuardPawnCollision(C);
	};
	Piece(TEXT("SM_POI_CryoPodCluster"), TEXT("CryoFan"), 15, -6.6, 560, FRotator(-7, 58, 11), 34);
	Piece(TEXT("SM_POI_AvionicsWreck"), TEXT("SpineBreach"), 23, -11, 1130, FRotator(15, -29, -21), 180);
	Piece(TEXT("SM_POI_CommsRelayDebris"), TEXT("TallfallRelay"), 30, -17, 580, FRotator(-15, 20, 31), 95);
	Piece(TEXT("SM_POI_LuggageWreck"), TEXT("LuggageSpill"), 35, -13, 305, FRotator(8, 35, -7), 31);
	DressCradle();
	if (HasWildlands()) DressCreekBanks();
	if (GetNetMode() == NM_DedicatedServer) return;
	if (UNiagaraSystem* FX = Asset<UNiagaraSystem>(TEXT("/Game/Vefects/Free_Fire/Shared/Particles/NS_Fire_Medium_Smoke.NS_Fire_Medium_Smoke")))
	{
		UNiagaraFunctionLibrary::SpawnSystemAttached(FX, Ground, NAME_None, FVector(2140,-890,70),
			FRotator::ZeroRotator, EAttachLocation::KeepRelativeOffset, true);
	}
	if (HasWildlands()) DressCamp();
	UMaterialInterface* Scar = Asset<UMaterialInterface>(TEXT("/Game/QuietRift/Materials/Ground/MI_QR_Ground_WetSilt.MI_QR_Ground_WetSilt"));
	if (!Scar) Scar = Asset<UMaterialInterface>(TEXT("/Game/ScifiJungle/Materials/Nature/Ground/MI_Soil.MI_Soil"));
	if (HasWildlands())
	{
		DressImpact(Scar);
		DressShore();
		return;
	}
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

// Additional cosmetic batches share the clearing's existing streaming and
// interaction rules. Gravel and reeds get the usual nearby gathering proxies.
namespace QRClearing
{
	static void DressBatch(AQRCrashClearing* Owner, UStaticMesh* Mesh, const TArray<FTransform>& Poses,
		bool bShadow, bool bFallback)
	{
		if (!Mesh || Poses.IsEmpty()) return;
		auto* Batch = NewObject<UHierarchicalInstancedStaticMeshComponent>(Owner);
		Batch->SetupAttachment(Owner->GetRootComponent());
		if (bFallback) Batch->bDisallowNanite = true;
		Batch->SetStaticMesh(Mesh);
		Batch->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Batch->SetCanEverAffectNavigation(false);
		Batch->SetGenerateOverlapEvents(false);
		Batch->SetCastShadow(bShadow);
		Batch->SetCullDistances(bShadow ? 8500 : 5200, bShadow ? 14500 : 8300);
		Batch->RegisterComponent();
		Batch->AddInstances(Poses,false,false,false);
	}
}

void AQRCrashClearing::DressShore()
{
	using namespace QRClearing;
	UStaticMesh* Meshes[] = {
		Asset<UStaticMesh>(TEXT("/Game/ScifiJungle/Models/Nature/Rocks/Debris/SM_Debris_Shore_Rocks_1.SM_Debris_Shore_Rocks_1")),
		Asset<UStaticMesh>(TEXT("/Game/ScifiJungle/Models/Nature/Rocks/Debris/SM_Debris_Shore_Rocks_3.SM_Debris_Shore_Rocks_3")),
		Asset<UStaticMesh>(TEXT("/Game/ScifiJungle/Models/Nature/Foliage/Jungle/SM_Jungle_PolypeGrass1.SM_Jungle_PolypeGrass1"))
	};
	TArray<FTransform> Poses[3];
	const FVector Pod = GetActorLocation()*.01;
	QRDressing::Shore(LayoutSeed,[&](bool bReed,double X,double Y,double Span,double Yaw)
	{
		if (QRForaging::Depth(LayoutSeed,X,Y)>0 || PadDistance(Pod.X+X,Pod.Y+Y)<5.) return;
		const int32 K = bReed ? 2 : Yaw<180. ? 0 : 1;
		UStaticMesh* Mesh = Meshes[K];
		if (!Mesh) return;
		const FVector Root(X*100,Y*100,GroundCm(X,Y));
		const double DX = GroundCm(X+.5,Y)-GroundCm(X-.5,Y);
		const double DY = GroundCm(X,Y+.5)-GroundCm(X,Y-.5);
		const FVector Normal = FVector(-DX,-DY,100).GetSafeNormal();
		if (Normal.Z<.82) return;
		FTransform T = Fit(Mesh,Root,FRotator(0,Yaw,0),Span,false,0.);
		const double Depth = Mesh->GetBoundingBox().TransformBy(T).GetSize().Z;
		T.AddToTranslation(FVector(0,0,-Depth*(bReed ? .09 : .29)));
		if (!bReed)
		{
			const FQuat Tilt = FQuat::FindBetweenNormals(FVector::UpVector,Normal);
			T.SetTranslation(Root+Tilt.RotateVector(T.GetTranslation()-Root));
			T.SetRotation(Tilt*T.GetRotation());
		}
		Poses[K].Add(T);
	});
	for (int32 K=0; K<3; ++K) DressBatch(this,Meshes[K],Poses[K],false,true);
	UE_LOG(LogTemp,Log,TEXT("[QRWild] creek shore gravel=%d reeds=%d"),Poses[0].Num()+Poses[1].Num(),Poses[2].Num());
}

void AQRCrashClearing::DressImpact(UMaterialInterface* Fallback)
{
	using namespace QRClearing;
	using QRDressing::Ribs;
	using QRDressing::Steps;
	UMaterialInterface* SurfaceMat = Ground->GetMaterial(0);
	if (!SurfaceMat || !SurfaceMat->GetName().StartsWith(TEXT("M_QR_Wildlands")))
		SurfaceMat = Fallback;
	if (SurfaceMat)
	{
		// Same world-space scans and tangent basis as the surrounding ground.
		auto* Strip = NewObject<UProceduralMeshComponent>(this);
		Strip->SetupAttachment(Ground);
		Strip->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Strip->SetCanEverAffectNavigation(false);
		Strip->SetMaterial(0,SurfaceMat);
		TArray<FVector> V,N;
		TArray<FVector2D> UV;
		TArray<FLinearColor> Colors;
		TArray<FProcMeshTangent> Tangents;
		TArray<int32> Indices;
		for (int32 I=0; I<=Steps; ++I)
		for (int32 J=0; J<Ribs; ++J)
		{
			const auto P = QRDressing::Track(LayoutSeed,I,J);
			V.Emplace(P.X*100,P.Y*100,GroundCm(P.X,P.Y)+P.LiftCm);
			UV.Emplace(P.X*.25,P.Y*.25);
			Colors.Emplace(0.f,float(P.Silt),0.f,float(P.Basalt));
			if (I==Steps || J==Ribs-1) continue;
			const int32 A=I*Ribs+J;
			Indices.Append({A,A+1,A+Ribs,A+Ribs,A+1,A+Ribs+1});
		}
		for (int32 K=0; K<V.Num(); ++K)
		{
			const FVector Along = V[K+Ribs<V.Num() ? K+Ribs : K]-V[K>=Ribs ? K-Ribs : K];
			const FVector Across = V[K%Ribs==Ribs-1 ? K : K+1]-V[K%Ribs==0 ? K : K-1];
			const FVector Normal = FVector::CrossProduct(Along,Across).GetSafeNormal();
			N.Add(Normal);
			Tangents.Emplace(FVector::VectorPlaneProject(FVector::ForwardVector,Normal).GetSafeNormal(),false);
		}
		Strip->CreateMeshSection_LinearColor(0,V,Indices,N,UV,Colors,Tangents,false,false);
		Strip->RegisterComponent();
	}

	// Fragments get progressively smaller along the skid, with soil and
	// shattered basalt pushed out onto either shoulder.
	UStaticMesh* Fragments[] = {
		Asset<UStaticMesh>(TEXT("/Game/Polar/Meshes/Architecture/SM_Wall_Tubes_Broken_Small.SM_Wall_Tubes_Broken_Small")),
		Asset<UStaticMesh>(TEXT("/Game/Polar/Meshes/Architecture/SM_Wall_Tubes_Rubble.SM_Wall_Tubes_Rubble")),
		Asset<UStaticMesh>(TEXT("/Game/Polar/Meshes/Props/SM_Pipe_Curve.SM_Pipe_Curve")),
		Asset<UStaticMesh>(TEXT("/Game/ScifiJungle/Models/Nature/Rocks/Debris/SM_Debris_Dry_Rocks_2.SM_Debris_Dry_Rocks_2"))
	};
	TArray<FTransform> Poses[4];
	FRandomStream Rand(LayoutSeed ^ 0x7f32ad);
	for (int32 I=0; I<94; ++I)
	{
		const int32 Row=Rand.RandRange(4,Steps-3);
		const int32 Lane=Rand.FRand()<.5f ? -1 : 1;   // not Side: QRClearing::Side (C4459)
		const int32 K=I<68 ? 3 : I%3;
		if (!Fragments[K]) continue;
		const auto P=QRDressing::Track(LayoutSeed,Row,Lane<0 ? 1 : 9);
		const double X=P.X, Y=P.Y+Lane*Rand.FRandRange(.1f,K==3 ? 1.5f : 2.4f);
		const double Span=K==3 ? Rand.FRandRange(48.f,145.f) :
			Rand.FRandRange(75.f,310.f)*(1.-.65*Row/Steps);
		const double Roll=Rand.FRandRange(-24.f,24.f), PitchAngle=Rand.FRandRange(-12.f,17.f);
		const FRotator R(PitchAngle,-26.+Rand.FRandRange(-45.f,45.f),Roll);
		FTransform T=Fit(Fragments[K],FVector(X*100,Y*100,GroundCm(X,Y)),R,Span,false,0.);
		const double Height=Fragments[K]->GetBoundingBox().TransformBy(T).GetSize().Z;
		T.AddToTranslation(FVector(0,0,2.-Height*(K==3 ? .26 : .39)));
		Poses[K].Add(T);
	}
	for (int32 K=0; K<4; ++K) DressBatch(this,Fragments[K],Poses[K],K!=3,K==3);

	auto* Light=NewObject<UPointLightComponent>(this);
	Light->SetupAttachment(Ground);
	Light->SetRelativeLocation(FVector(1440,-535,GroundCm(14.4,-5.35)+128));
	Light->SetLightColor(FLinearColor(1.f,.038f,.009f));
	Light->SetAttenuationRadius(475.f);
	Light->SetCastShadows(false);
	Light->SetIntensity(85.f);
	Light->RegisterComponent();
	PodBeacon=Light;
	if (auto* Fire=Asset<UNiagaraSystem>(TEXT("/Game/Vefects/Free_Fire/Shared/Particles/NS_Fire_Small_Simple.NS_Fire_Small_Simple")))
	{
		for (const FVector2D P : {FVector2D(19.6,-7.5),FVector2D(29.4,-15.4)})
			UNiagaraFunctionLibrary::SpawnSystemAttached(Fire,Ground,NAME_None,
				FVector(P.X*100,P.Y*100,GroundCm(P.X,P.Y)+5.),FRotator::ZeroRotator,
				EAttachLocation::KeepRelativeOffset,true);
	}
}

// Codex's First Impact props (Art/Crash/Impact01) at real scale, only
// once imported -- there is no older stand-in. Cradle 614 is the
// survivor's own pod (unique: its station in Ring B's Cryo Bay C stays
// empty), torn off between the wake spot and the cryo fan, lid thrown
// clear and the orange torpor kit still tethered, so the eye runs from
// the pod to supplies. The broken console and passenger cases dress the
// breach, the spill and the camp.
void AQRCrashClearing::DressCradle()
{
	using namespace QRClearing;
	auto Prop = [this](UStaticMesh* Mesh, const FTransform& T)
	{
		UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
		C->SetupAttachment(Ground);
		C->SetStaticMesh(Mesh);
		C->SetRelativeTransform(T);
		C->SetCollisionProfileName(TEXT("BlockAllDynamic"));
		C->SetGenerateOverlapEvents(false);
		C->RegisterComponent();
		QRCollisionCheck::GuardPawnCollision(C);
	};
	auto OnGround = [this](const FVector& Cm, double Lift)
	{
		return FVector(Cm.X, Cm.Y, GroundCm(Cm.X * .01, Cm.Y * .01) + Lift);
	};
	int32 Placed = 0;
	if (UStaticMesh* Cradle = CodexArt(TEXT("POIProps"), TEXT("Cradle614")))
	{
		// Origin = the frame's floor contact. Settled 6 cm into the silt.
		constexpr double Yaw = -26.0;   // along the skid
		const FTransform Pod(FRotator(1.5, Yaw, -3.0), OnGround(FVector(650, -260, 0), -6.0));
		Prop(Cradle, Pod);
		++Placed;
		if (UStaticMesh* Kit = CodexArt(TEXT("POIProps"), TEXT("TorporKit")))
		{
			// Codex's preview: Blender (54, -94, 0) cm and -9.2 deg from the
			// cradle; FBX import mirrors Y, so UE (54, 94) and +9.2 deg.
			Prop(Kit, FTransform(FRotator(0, Yaw + 9.2, 0), OnGround(Pod.TransformPosition(FVector(54, 94, 0)), 0.0)));
			++Placed;
		}
		if (UStaticMesh* Lid = CodexArt(TEXT("POIProps"), TEXT("Lid614")))
		{
			// Its origin is the cradle frame: 73 cm down to lie on the ground.
			Prop(Lid, FTransform(FRotator(4.0, Yaw + 31.0, 7.0),
				OnGround(Pod.TransformPosition(FVector(-60, -260, 0)), -73.0 + 6.0)));
			++Placed;
		}
	}
	if (UStaticMesh* Console = CodexArt(TEXT("POIProps"), TEXT("BrokenConsole")))
	{
		Prop(Console, FTransform(FRotator(-8, 140, 12), OnGround(FVector(2040, -960, 0), -10.0)));
		++Placed;
	}
	if (UStaticMesh* Case = CodexArt(TEXT("POIProps"), TEXT("PassengerCase")))
	{
		Prop(Case, FTransform(FRotator(0, 70, 84), OnGround(FVector(3340, -1040, 0), 30.0)));
		Prop(Case, FTransform(FRotator(0, 15, 0), OnGround(FVector(1330, 1235, 0), 0.0)));
		Placed += 2;
	}
	if (Placed)
	{
		UE_LOG(LogTemp, Log, TEXT("[QRClearing] First Impact props: %d Codex pieces (cradle 614, lid, kit, console, cases)"), Placed);
	}
}

void AQRCrashClearing::DressCreekBanks()
{
	using namespace QRClearing;
	UStaticMesh* Wet = CodexArt(TEXT("Rocks"), TEXT("CreekBar"));
	UStaticMesh* Dry = CodexArt(TEXT("Rocks"), TEXT("DryCutbank"));
	if (!Wet && !Dry) return;
	const FVector Pod = GetActorLocation() * .01;
	int32 Placed[2] = {0, 0};
	QRDressing::CreekBanks(LayoutSeed, [&](bool bDry, double X, double Y, double Yaw, double Scale)
	{
		UStaticMesh* Mesh = bDry && Dry ? Dry : Wet ? Wet : Dry;
		if (PadDistance(Pod.X + X, Pod.Y + Y) < 8.) return;
		// Z = 0 is the piece's contact plane (23 cm already buried). Tilt it
		// to the slope across its 4.2 x 2.2 m footprint; skip steep ground.
		const FVector Root(X * 100, Y * 100, GroundCm(X, Y) - 3.);
		const double DX = GroundCm(X + 1., Y) - GroundCm(X - 1., Y);
		const double DY = GroundCm(X, Y + 1.) - GroundCm(X, Y - 1.);
		const FVector Normal = FVector(-DX, -DY, 200.).GetSafeNormal();
		if (Normal.Z < .82) return;
		const FQuat Tilt = FQuat::FindBetweenNormals(FVector::UpVector, Normal);
		UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
		C->SetupAttachment(Ground);
		C->SetStaticMesh(Mesh);
		C->SetRelativeTransform(FTransform(Tilt * FRotator(0, Yaw, 0).Quaternion(), Root, FVector(Scale)));
		C->SetCollisionProfileName(TEXT("BlockAllDynamic"));
		C->SetGenerateOverlapEvents(false);
		C->SetCullDistance(16000.f);
		C->RegisterComponent();
		QRCollisionCheck::GuardPawnCollision(C);
		++Placed[Mesh == Dry ? 1 : 0];
	});
	UE_LOG(LogTemp, Log, TEXT("[QRClearing] Creek banks: %d CreekBar, %d DryCutbank"), Placed[0], Placed[1]);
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
		// Codex forest art when imported (Shelf01 fern, Shelf04 boulder).
		if (UStaticMesh* M = CodexArt(TEXT("Flora"), TEXT("OpalFern"))) Batches[1].Mesh = M;
		if (UStaticMesh* M = CodexArt(TEXT("Rocks"), TEXT("ShelfBoulder"))) Batches[3].Mesh = M;
	}
	else
	{
		Batches[0].Mesh = Asset<UStaticMesh>(TEXT("/Game/ScifiJungle/Models/Nature/Foliage/Jungle/SM_Jungle_Pine1.SM_Jungle_Pine1"));
		Batches[1].Mesh = Asset<UStaticMesh>(TEXT("/Game/ScifiJungle/Models/Nature/Foliage/Jungle/SM_Jungle_Pine2.SM_Jungle_Pine2"));
		Batches[2].Mesh = Asset<UStaticMesh>(TEXT("/Game/Meshes/Flora/SM_FLR_GLASSBARK.SM_FLR_GLASSBARK"));
		if (!Batches[2].Mesh) Batches[2].Mesh = Asset<UStaticMesh>(TEXT("/Game/Meshes/Flora/Trees/SM_TRE_GLASSBARK.SM_TRE_GLASSBARK"));
		Batches[3].Mesh = Asset<UStaticMesh>(TEXT("/Game/Meshes/Flora/SM_FLR_GLASSBARK_SAPLING.SM_FLR_GLASSBARK_SAPLING"));
		// Codex's Glassbark ages (Shelf02) replace the placeholder pines and
		// sapling. Kind 2 stays the harvest tree's own mesh so a stand
		// still matches the trees you can cut.
		if (UStaticMesh* M = CodexArt(TEXT("Flora"), TEXT("GlassbarkMature"))) Batches[0].Mesh = M;
		if (UStaticMesh* M = CodexArt(TEXT("Flora"), TEXT("GlassbarkYoung")))  Batches[1].Mesh = M;
		if (UStaticMesh* M = CodexArt(TEXT("Flora"), TEXT("GlassbarkWhip")))   Batches[3].Mesh = M;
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
			int32 Kind = R.RandRange(0,2);
			// Let related trees dominate a stand. Do not change the original
			// draws for placement, yaw, saplings or harvested resources.
			if (HasWildlands() && Grove>.56 && Batches[2].Mesh) Kind=2;
			Add(Kind, X, Y, Size, Size * .055);
			if (D2 < 125*125 && R.FRand() < .35f)
				Add(3, X + 2.1, Y - 2.7, R.FRandRange(170.f, 425.f), 16);
		}
		if (HasWildlands() && Batches[2].Mesh)
		{
			// Break the circular edge with a few irregular inward stands.
			// Use local samples only and leave the meadow and village open.
			const FVector Pod = GetActorLocation()*.01;
			QRDressing::Fringe(LayoutSeed,[&](double X,double Y,double Height,double Heading)
			{
				if (PadDistance(Pod.X+X,Pod.Y+Y)<5.) return;
				Batches[2].Instances.Add(Fit(Batches[2].Mesh,FVector(X*100,Y*100,GroundCm(X,Y)),
					FRotator(0,Heading,0),Height,true,.058*Height));
			});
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
		if (bUnderstory && Batch.Mesh==Batches[1].Mesh) H->bDisallowNanite=true;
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
	{
		TArray<FVector> Guests;
		if (GM)
			for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
				if (const APawn* Body = It->Get() ? It->Get()->GetPawn() : nullptr; Body && Body != Viewer)
					Guests.Add(Body->GetActorLocation());
		StepForest(Viewer->GetActorLocation(),false,Guests);
		UpdateAmbience(Viewer,DeltaSeconds);
	}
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
		if (ForestGuests.ContainsByPredicate([&K](const FIntPoint& G)
			{ return FMath::Abs(K.X-G.X) <= 1 && FMath::Abs(K.Y-G.Y) <= 1; })) continue;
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
	// After the host's own: the nine tiles round every guest.
	for (const FIntPoint& G : ForestGuests)
	for (int32 Layer=0; Layer<2; ++Layer)
	for (int32 J=-1; J<=1; ++J)
	for (int32 I=-1; I<=1; ++I)
	{
		const FIntVector Key(G.X+I,G.Y+J,Layer);
		if (!ForestTiles.Contains(Key)) ForestQueue.AddUnique(Key);
	}
}

bool AQRCrashClearing::StepForest(const FVector& Viewer, bool bPrime, const TArray<FVector>& Guests)
{
	if (!HasWildlands() || GetNetMode() == NM_DedicatedServer) return true;
	constexpr double Edge = QRWoodland::Tile * 100.0;
	const FIntPoint Center(FMath::FloorToInt32(Viewer.X/Edge),FMath::FloorToInt32(Viewer.Y/Edge));
	TArray<FIntPoint> GuestTiles;
	for (const FVector& G : Guests) GuestTiles.AddUnique(FIntPoint(FMath::FloorToInt32(G.X/Edge),FMath::FloorToInt32(G.Y/Edge)));
	if (Center != ForestCenter || GuestTiles != ForestGuests)
	{
		ForestGuests = MoveTemp(GuestTiles);
		RefreshForest(Center);
	}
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
	enum { Log=8, Fungi, Leaf, Reed, Gravel, Branches, GrassB, GrassC, GrassD, Kinds };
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
			TEXT("/Game/Meshes/Rocks/SM_NAT_BOULDER_BASALT.SM_NAT_BOULDER_BASALT"),
			TEXT("/Game/ScifiJungle/Models/Nature/Foliage/Jungle/SM_Jungle_Trunk1.SM_Jungle_Trunk1"),
			TEXT("/Game/ScifiJungle/Models/Nature/Foliage/Shrooms/SM_Shroom_Plate1.SM_Shroom_Plate1"),
			TEXT("/Game/ScifiJungle/Models/Nature/Foliage/Jungle/SM_Jungle_BroadLeaf1.SM_Jungle_BroadLeaf1"),
			TEXT("/Game/ScifiJungle/Models/Nature/Foliage/Jungle/SM_Jungle_PolypeGrass1.SM_Jungle_PolypeGrass1"),
			TEXT("/Game/ScifiJungle/Models/Nature/Rocks/Debris/SM_Debris_Dry_Rocks1.SM_Debris_Dry_Rocks1"),
			TEXT("/Game/WinterTown/Meshes/SM_TreeOld02Branches.SM_TreeOld02Branches"),
			TEXT("/Game/MWLandscapeAutoMaterial/Meshes/Plants/SM_MWAM_GrassB.SM_MWAM_GrassB"),
			TEXT("/Game/MWLandscapeAutoMaterial/Meshes/Plants/SM_MWAM_GrassC.SM_MWAM_GrassC"),
			TEXT("/Game/MWLandscapeAutoMaterial/Meshes/Plants/SM_MWAM_GrassD.SM_MWAM_GrassD")})
		{
			ForestMeshes.Add(QRClearing::Asset<UStaticMesh>(Path));
		}
		for (int32 K=GrassB; K<=GrassD; ++K)
			if (!ForestMeshes[K]) ForestMeshes[K]=ForestMeshes[4];
		if (!ForestMeshes[2]) ForestMeshes[2] = QRClearing::Asset<UStaticMesh>(
			TEXT("/Game/Meshes/Flora/Trees/SM_TRE_GLASSBARK.SM_TRE_GLASSBARK"));
		if (!ForestMeshes[0]) ForestMeshes[0] = ForestMeshes[2];
		if (!ForestMeshes[1]) ForestMeshes[1] = ForestMeshes[0];
		if (!ForestMeshes[2]) ForestMeshes[2] = ForestMeshes[0];
		if (!ForestMeshes[3]) ForestMeshes[3] = QRClearing::Asset<UStaticMesh>(
			TEXT("/Game/ScifiJungle/Models/Nature/Foliage/Jungle/SM_Jungle_Bush1.SM_Jungle_Bush1"));
		if (!ForestMeshes[7]) ForestMeshes[7] = QRClearing::Asset<UStaticMesh>(
			TEXT("/Game/ScifiJungle/Models/Nature/Rocks/SM_Rock_Boulder_1.SM_Rock_Boulder_1"));

		// Codex forest art (Art/Forest/Shelf01-04) in the slots its
		// handoffs name, once imported. Same kinds, so placement, density
		// and the seeded layout don't change. Kind 2 stays the harvest
		// tree's mesh.
		struct FSwap { int32 Kind; const TCHAR* Bucket; const TCHAR* Name; };
		static const FSwap Swaps[] = {
			{ 0,        TEXT("Flora"), TEXT("GlassbarkMature") },
			{ 1,        TEXT("Flora"), TEXT("GlassbarkYoung") },
			{ 3,        TEXT("Flora"), TEXT("GlassbarkWhip") },
			{ 5,        TEXT("Flora"), TEXT("OpalFern") },
			{ 6,        TEXT("Flora"), TEXT("TideFern") },
			{ 7,        TEXT("Rocks"), TEXT("ShelfBoulder") },
			{ Log,      TEXT("Flora"), TEXT("NurseLog") },
			{ Fungi,    TEXT("Flora"), TEXT("AmberShelf") },
			{ Leaf,     TEXT("Flora"), TEXT("CanalRosette") },
			{ Gravel,   TEXT("Flora"), TEXT("ShoreGravel") },
			{ Branches, TEXT("Flora"), TEXT("Deadfall") },
		};
		int32 Swapped = 0;
		for (const FSwap& S : Swaps)
		{
			if (UStaticMesh* M = QRClearing::CodexArt(S.Bucket, S.Name))
			{
				ForestMeshes[S.Kind] = M;
				++Swapped;
			}
		}
		UE_LOG(LogTemp, Log, TEXT("[QRClearing] forest tiles use %d of %d Codex art meshes%s"),
			Swapped, static_cast<int32>(UE_ARRAY_COUNT(Swaps)),
			Swapped ? TEXT("") : TEXT(" (run qr_import_art_packs.run() to import them)"));
	}

	check(ForestMeshes.Num()==Kinds);
	TArray<FTransform> Groups[Kinds];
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
		if (Kind >= Log)
		{
			// Orient the longest trunk axis along the hillside, independent
			// of the importer's axis convention. Keep ground litter low.
			const FVector Extent = Mesh->GetBoundingBox().GetSize();
			const bool bWood = Kind==Log || Kind==Branches;
			const FVector Axis = Extent.Z>=Extent.GetMax() ? FVector::UpVector :
				Extent.X>=Extent.Y ? FVector::ForwardVector : FVector::RightVector;
			const FVector Along = FVector::VectorPlaneProject(FRotator(0,Yaw,0).Vector(),Hit.ImpactNormal).GetSafeNormal();
			const FRotator Rotation = bWood ? FQuat::FindBetweenNormals(Axis,Along).Rotator() : FRotator(0,Yaw,0);
			FTransform T = QRClearing::Fit(Mesh,Hit.ImpactPoint-GetActorLocation(),Rotation,HeightCm,false,0);
			const double Thickness = Mesh->GetBoundingBox().TransformBy(T).GetSize().Z;
			T.AddToTranslation(FVector(0,0,-Thickness*(Kind==Branches ? .62 : bWood ? .32 : .12)));
			Groups[Kind].Add(T);
			return;
		}
		const double Sink = HeightCm * (Kind == 7 ? .28 : Kind < 4 ? .052 : .11);
		Groups[Kind].Add(QRClearing::Fit(Mesh,Hit.ImpactPoint-GetActorLocation(),
			FRotator(0,Yaw,0),HeightCm,true,Sink));
	};

	const double ExtraGrass = FMath::Clamp(QRClearing::GrassDensity.GetValueOnGameThread(),0.f,1.f);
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
			// Alternate stands of tall Glassbark with dense, younger pines.
			// Keep every tree anchor and reserved harvest slot unchanged.
			const double Pick = Random(LayoutSeed ^ 0x983u,I,J);
			const int32 Kind = Pick >= .88 ? 3 : H>.55 ? 2 : Pick<.28 ? 0 : Pick<.56 ? 1 : 2;
			const double Size = Random(LayoutSeed ^ 0xcfa9u,I,J);
			Add(Kind,P.X,P.Y,Kind == 3 ? 220 + 250*Size : 780 + 610*H + 650*Size,
				Random(LayoutSeed ^ 0x447au,I,J)*360);
			continue;
		}

		const double X = (I+Random(LayoutSeed ^ 0x7f24u,I,J))*4;
		const double Y = (J+Random(LayoutSeed ^ 0x12afu,I,J))*4;
		const double DX = X-Pod.X, DY = Y-Pod.Y, R = std::hypot(DX,DY);
		const double Bank = QRWildlands::Bank(LayoutSeed,DX,DY);
		// Gravel follows the terrain, including dry banks. HISM keeps
		// distant piles cheap. The resource streamer handles nearby F targets.
		const double PadGap = PadDistance(X,Y);
		const bool bLoose=R>10 && Bank>1.5 && PadGap>5 &&
			!(DX>10 && DX<45 && std::abs(DY+.48*DX)<5) &&
			QRWoodland::LooseStone(LayoutSeed,I,J);
		if (bLoose)
			Add(7,X,Y,19+15*Random(LayoutSeed ^ 0x918fu,I,J),Random(LayoutSeed ^ 0x4118u,I,J)*360);
		if (bLoose || PadGap<5 || Bank<1.5) continue;
		const double Lush = Density(GroveDensity(X,Y),R);
		const FLinearColor M = Surface(X,Y,1.);
		if (ExtraGrass>0. && PadGap>7 && std::abs(X)<QRWildlands::HalfMap-2 && std::abs(Y)<QRWildlands::HalfMap-2)
		{
			// In the pod bowl use exact collision triangles. Farther out
			// sample one supporting plane per clump, never per blade.
			bool bSampled = false, bValid = false;
			FVector Foot = FVector::ZeroVector, Normal = FVector::UpVector;
			QRDressing::Tufts(LayoutSeed,I,J,X,Y,DX,DY,Lush,M.B,ExtraGrass,
				[&](int Variant,double U,double V,double Height,double Heading)
			{
				const int32 K = GrassB + Variant;
				UStaticMesh* Mesh = ForestMeshes[K];
				if (!Mesh) return;
				if (!bSampled)
				{
					bSampled = true;
					if (R<300.)
					{
						const double ZX = GroundCm(DX+.5,DY)-GroundCm(DX-.5,DY);
						const double ZY = GroundCm(DX,DY+.5)-GroundCm(DX,DY-.5);
						Normal = FVector(-ZX,-ZY,100).GetSafeNormal();
						bValid = Normal.Z>.83;
					}
					else
					{
						FHitResult Floor;
						const FVector Top(X*100,Y*100,15000);
						if (GetWorld()->LineTraceSingleByObjectType(Floor,Top,Top-FVector(0,0,30000),StaticGround,Params)
							&& Floor.ImpactNormal.Z>.83 && Floor.GetComponent()
							&& Floor.GetComponent()->GetCollisionResponseToChannel(ECC_Pawn)==ECR_Block &&
							(IsTerrain(Floor.GetComponent()) || Cast<AStaticMeshActor>(Floor.GetActor())))
						{
							Foot = Floor.ImpactPoint-GetActorLocation();
							Normal = Floor.ImpactNormal;
							bValid = true;
						}
					}
				}
				if (!bValid) return;
				const double Z = R<300. ? GroundCm(DX+U,DY+V) : Foot.Z-100.*(U*Normal.X+V*Normal.Y)/Normal.Z;
				const FVector Root((DX+U)*100.,(DY+V)*100.,Z);
				const FQuat Tilt = FQuat::FindBetweenNormals(FVector::UpVector,Normal);
				const FVector Span = Mesh->GetBoundingBox().GetSize();
				if (Span.Z<=0.) return;
				const double H = FMath::Min(Height, 155.*Span.Z/FMath::Max(1.,Span.GetMax()));
				FTransform T = QRClearing::Fit(Mesh, Root, FRotator(0,Heading,0),H,true,H*.12);
				// Rotate the contact point with the slope, not around a remote mesh pivot.
				T.SetTranslation(Root+Tilt.RotateVector(T.GetTranslation()-Root));
				T.SetRotation(Tilt*T.GetRotation());
				Groups[K].Add(T);
			});
		}
		if (R<27 || (R>34 && R<47) || QRClearing::Open(DX,DY) || QRWildlands::CreekPath(DX,DY)) continue;
		const double Patch = Noise(LayoutSeed ^ 0x8915u,X/18,Y/18);
		const double Roll = Random(LayoutSeed ^ 0x4282u,I,J);
		const double Size = Random(LayoutSeed ^ 0x57d1u,I,J);
		const double Yaw = Random(LayoutSeed ^ 0xabc6u,I,J)*360;
		const double Detail = Random(LayoutSeed ^ 0xd393u,I,J);
		if (Bank<8 || M.G>.52f)
		{
			if (Detail<.57) Add(Reed,X,Y,45+75*Size,Yaw);
			if (Detail>.65) Add(Leaf,X,Y,55+65*Patch,Yaw);
		}
		else if (Lush<.34 || M.B>.4f)
		{
			if (Detail<.21) Add(Gravel,X,Y,50+100*Size,Yaw);
		}
		else if (Detail<.026 && R>47 && Bank>6)
		{
			Add(Log,X,Y,290+235*Size,Yaw);
			const FVector Tip = FRotator(0,Yaw,0).Vector()*(1.2+Size);
			Add(Branches,X+Tip.X,Y+Tip.Y,155+85*Size,Yaw+30);
			// Splayed, partially exposed buttress roots at the broken end.
			for (int Root=-1; Root<=1; ++Root)
			{
				const FVector D = FRotator(0,Yaw+Root*57,0).Vector()*.49;
				Add(Log,X-Tip.X-D.X,Y-Tip.Y-D.Y,112+48*Patch,Yaw+Root*57);
			}
		}
		else if (Detail<.115 && Patch>.43)
		{
			Add(Leaf,X,Y,78+73*Size,Yaw);
		}
		if ((M.G>.25f || (M.R>.55f && Patch>.57)) && Roll>.81)
		{
			Add(Fungi,X,Y,21+25*Size,Yaw);
			Add(Fungi,X+.24,Y-.19,14+16*Patch,Yaw+112);
			if (Detail>.5) Add(Fungi,X-.16,Y-.22,16,Yaw+189);
		}
		if (R<101) continue; // fixed starter grass already covers this ring
		if (Roll < .034)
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

	for (int32 K=0; K<Kinds; ++K)
	{
		if (Groups[K].IsEmpty()) continue;
		auto* H = NewObject<UHierarchicalInstancedStaticMeshComponent>(this);
		H->SetupAttachment(Ground);
		if (K==5 || K==6 || K==Leaf || K==Reed || K==Gravel) H->bDisallowNanite=true;
		H->SetStaticMesh(ForestMeshes[K]);
		H->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		H->SetGenerateOverlapEvents(false);
		H->SetCanEverAffectNavigation(false);
		H->SetCastShadow(!bLow);
		if (K>=GrassB) H->SetCullDistances(3600,6200);
		else H->SetCullDistances(bLow ? 6500 : 28000,bLow ? 9800 : 36000);
		H->RegisterComponent();
		H->AddInstances(Groups[K],false,false,false);
		Live.Add(H);
	}
}

// Local set dressing only. No pickups, extra story POIs, nav obstacles
// or random draws from the simulation. The +X sightline stays open.
void AQRCrashClearing::DressCamp()
{
	using namespace QRClearing;
	auto Place = [this](UStaticMesh* Mesh, double X, double Y, double Length, FRotator Rot, double Lift = 0.)
		-> UStaticMeshComponent*
	{
		if (!Mesh) return nullptr;
		auto* C = NewObject<UStaticMeshComponent>(this);
		C->SetupAttachment(Ground);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetCanEverAffectNavigation(false);
		C->SetGenerateOverlapEvents(false);
		C->SetStaticMesh(Mesh);
		C->SetRelativeTransform(QRClearing::Fit(Mesh,FVector(X*100,Y*100,GroundCm(X,Y)+Lift),Rot,Length,false,0));
		C->RegisterComponent();
		return C;
	};
	// Two bedrolls and the one bag that made it back from the skid.
	Place(Asset<UStaticMesh>(TEXT("/Game/Construction_VOL1/Meshes/SM_Tarp_01.SM_Tarp_01")),
		12,11,382,FRotator(0,12,0),-5);
	Place(Asset<UStaticMesh>(TEXT("/Game/DeepWaterStation/Meshes/SM_BedSheets01.SM_BedSheets01")),
		11.35,10.8,202,FRotator(0,10,0),4);
	Place(Asset<UStaticMesh>(TEXT("/Game/DeepWaterStation/Meshes/SM_BedSheets02.SM_BedSheets02")),
		12.7,11.2,193,FRotator(0,17,0),4);
	Place(Asset<UStaticMesh>(TEXT("/Game/Construction_VOL1/Meshes/SM_Crate_01a.SM_Crate_01a")),
		10.1,12,86,FRotator(0,19,0));
	Place(Asset<UStaticMesh>(TEXT("/Game/Meshes/RigsPacks/SM_PACK_SCRAP_BACKPACK.SM_PACK_SCRAP_BACKPACK")),
		10.45,11.2,67,FRotator(-22,163,9));
	Place(Asset<UStaticMesh>(TEXT("/Game/Meshes/RigsPacks/SM_PACK_FIELD_SATCHEL.SM_PACK_FIELD_SATCHEL")),
		16.3,-3.45,54,FRotator(83,42,16));
	// Background pods: Codex's cryo fan once imported (Impact01).
	UStaticMesh* Cluster = CodexArt(TEXT("POIProps"), TEXT("CryoFan"));
	if (!Cluster) Cluster = Asset<UStaticMesh>(TEXT("/Game/Meshes/POIProps/SM_POI_CryoPodCluster.SM_POI_CryoPodCluster"));
	Place(Cluster,28,-9,355,FRotator(-31,96,61),-85);
	if (auto* Sparks = Asset<UParticleSystem>(TEXT("/Game/Polar/Particles/P_Sparks.P_Sparks")))
		UGameplayStatics::SpawnEmitterAttached(Sparks,Ground,NAME_None,FVector(2250,-796,142),
			FRotator(-20,73,0),FVector(.55),EAttachLocation::KeepRelativeOffset,true);

	// The three vertical fog cards rendered as solid rectangles across
	// the ford. Keep the water sheet and the planted banks unobstructed.
	if (auto* Grass = Asset<UStaticMesh>(TEXT("/Game/ScifiJungle/Models/Nature/Foliage/Jungle/SM_Jungle_PolypeGrass1.SM_Jungle_PolypeGrass1")))
	{
		for (int I=-12; I<=12; ++I)
		{
			const double Y = I*6.;
			double X = QRWildlands::ChannelX(LayoutSeed,Y);
			while (QRWildlands::Bank(LayoutSeed,X,Y)<2.) X-=.5;
			if (!QRWildlands::CreekPath(X,Y))
				Reeds.Add(Place(Grass,X,Y,76+34*Random(LayoutSeed,31,I),FRotator(0,0,0)));
		}
	}

	for (const TCHAR* Path : {
		TEXT("/Game/Free_Sounds_Pack/cue/Ambient_Water_Stream_Calm_3_Cue.Ambient_Water_Stream_Calm_3_Cue"),
		TEXT("/Game/Free_Sounds_Pack/cue/Fire_Burning_Loop_2_Cue.Fire_Burning_Loop_2_Cue"),
		TEXT("/Game/Free_Sounds_Pack/cue/Ambient_Birds_Loop_04_Cue.Ambient_Birds_Loop_04_Cue")})
	{
		auto* Audio = NewObject<UAudioComponent>(this);
		Audio->SetupAttachment(Ground);
		Audio->bAutoActivate = false;
		Audio->bAllowSpatialization = false;
		Audio->SetSound(Asset<USoundBase>(Path));
		Audio->RegisterComponent();
		SoundLayers.Add(Audio);
	}
	DistantCall = Asset<USoundBase>(TEXT("/Game/Free_Sounds_Pack/cue/Creature_1-21_Cue.Creature_1-21_Cue"));
}

void AQRCrashClearing::UpdateAmbience(const APawn* Viewer, float Seconds)
{
	using QRClearing::Fade;
	const FVector World = Viewer->GetActorLocation()*.01;
	const FVector P = World-GetActorLocation()*.01;
	const double Bank = QRWildlands::Bank(LayoutSeed,P.X,P.Y);
	const double Now = GetWorld()->GetTimeSeconds();
	if (auto* Beacon = PodBeacon.Get())
	{
		const double Wave = .5+.5*std::cos(Now*2.65);
		const double FadeOut = 1.-Fade((std::hypot(P.X-15,P.Y+6.6)-32.)/12.);
		if (FadeOut>0 || Beacon->Intensity>0)
			Beacon->SetIntensity(float((85.+850.*Wave*Wave*Wave)*FadeOut));
	}
	if (Bank<58)
	{
		for (int32 I=0; I<Reeds.Num(); ++I)
		{
			if (auto* C = Reeds[I].Get())
			{
				const double Gust = 4*std::sin(1.9*Now+.47*I) + 1.4*std::sin(4.1*Now+.74*I);
				C->SetRelativeRotation(FRotator(Gust,137.5*I,Gust*.37));
			}
		}
	}

	// The character already owns the biome ambience when a profile is active.
	const AQRCharacter* Player = Cast<AQRCharacter>(Viewer);
	const bool bProfile = Player && Player->HasBiomeAmbience();
	const double Radius = std::hypot(P.X,P.Y);
	const double Volume[] = {
		.28*(1-Fade(Bank/35)),
		.22*(1-Fade(std::hypot(P.X-21.4,P.Y+8.9)/30)),
		bProfile ? 0. : .14*Fade(Radius/38)*QRWoodland::Density(GroveDensity(World.X,World.Y),Radius)
	};
	for (int32 I=0; I<SoundLayers.Num(); ++I)
	{
		auto* Audio = SoundLayers[I].Get();
		if (!Audio) continue;
		if (Volume[I]>.002)
		{
			Audio->SetVolumeMultiplier(float(Volume[I]));
			if (!Audio->IsPlaying()) Audio->Play();
		}
		else if (Audio->IsPlaying()) Audio->Stop();
	}

	NextCall -= Seconds;
	if (NextCall>0 || !DistantCall) return;
	NextCall = 23.f + 28.f*float(QRClearing::Random(LayoutSeed,85,++CallIndex));
	AQRWildlifeBase* Caller = nullptr;
	double Distance = 95.;
	for (TActorIterator<AQRWildlifeBase> It(GetWorld()); It; ++It)
	{
		if (It->IsDead() || It->IsDormant() || It->IsA<AQRWildlife_ColonyDog>()) continue;
		const double D = FVector::Dist(It->GetActorLocation()*.01,World);
		if (D>22 && D<Distance)
		{
			Caller = *It;
			Distance = D;
		}
	}
	if (Caller)
		UGameplayStatics::PlaySoundAtLocation(this,DistantCall,Caller->GetActorLocation(),
			float(.19*(1.-Fade(Distance/105))),.89f+.2f*float(QRClearing::Random(LayoutSeed,83,CallIndex)));
}
