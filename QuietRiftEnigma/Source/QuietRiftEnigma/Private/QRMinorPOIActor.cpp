#include "QRMinorPOIActor.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Net/UnrealNetwork.h"
#include "Flora/QRFlora_MeltpodRind.h"
#include "Flora/QRFlora_MawcapBloom.h"
#include "Flora/QRFlora_BlackstemReed.h"
#include "Flora/QRFlora_FarPlants.h"
#include "QRWaterSource.h"
#include "QRWreckAssembly.h"
#include "QRWreckHatch.h"
#include "QRWreckRooms.h"
#include "QRWorldGenTypes.h"
#include "CollisionQueryParams.h"
#include "Misc/Paths.h"
#include "Engine/World.h"
#include "TimerManager.h"

AQRMinorPOIActor::AQRMinorPOIActor()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;

	LandmarkMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("LandmarkMesh"));
	SetRootComponent(LandmarkMesh);
	LandmarkMesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	LandmarkMesh->SetCollisionProfileName(TEXT("BlockAll"));
}

void AQRMinorPOIActor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AQRMinorPOIActor, ArchetypeId);
	DOREPLIFETIME(AQRMinorPOIActor, AssemblySet);
}

bool AQRMinorPOIActor::IsBoreEightHost(const TArray<FQRPOIPlacement>& Plan, const FQRPOIPlacement& P)
{
	if (P.ArchetypeId != TEXT("RazorstoneRidge")) return false;
	const FQRPOIPlacement* First = Plan.FindByPredicate(
		[](const FQRPOIPlacement& Q) { return Q.ArchetypeId == TEXT("RazorstoneRidge"); });
	return First && First->WorldLocation.Equals(P.WorldLocation, 1.0);
}

float AQRMinorPOIActor::PlacementYaw(int32 WorldSeed, const FVector& WorldLocation)
{
	// FMath::FRandRange broke the deterministic-world contract (every
	// run/resume re-rotated each POI), so the yaw comes from the seed.
	FRandomStream YawRng(WorldSeed ^ static_cast<int32>(GetTypeHash(WorldLocation.ToString())));
	return YawRng.FRandRange(0.0f, 360.0f);
}

float AQRMinorPOIActor::AngleClearOfBoreEight(float Angle, float HostYawDeg)
{
	// Ridge-frame angle in (-PI, PI]; negative = the bay's -Y side.
	const float Local = FMath::UnwindRadians(Angle - FMath::DegreesToRadians(HostYawDeg));
	return Local < 0.0f ? Angle - 2.0f * Local : Angle;
}

bool AQRMinorPOIActor::IsMinorArchetype(FName Archetype)
{
	static const TSet<FName> Minor = {
		FName(TEXT("RazorstoneRidge")), FName(TEXT("ThermalVentField")),
		FName(TEXT("FloodedSinkhole")), FName(TEXT("IceTunnel")),
		FName(TEXT("MeteorImpactField")), FName(TEXT("AbandonedCamp")),
	};
	return Minor.Contains(Archetype);
}

FText AQRMinorPOIActor::ArchetypeDisplayName(FName Archetype)
{
	const FString A = Archetype.ToString();
	if (A == TEXT("RazorstoneRidge"))   return NSLOCTEXT("QR", "POIRazorRidge", "Razorstone Ridge");
	if (A == TEXT("ThermalVentField"))  return NSLOCTEXT("QR", "POIVentField", "Thermal Vent Field");
	if (A == TEXT("FloodedSinkhole"))   return NSLOCTEXT("QR", "POISinkhole", "Flooded Sinkhole");
	if (A == TEXT("IceTunnel"))         return NSLOCTEXT("QR", "POIIceTunnel", "Ice Tunnel");
	if (A == TEXT("MeteorImpactField")) return NSLOCTEXT("QR", "POIImpact", "Meteor Impact Field");
	if (A == TEXT("AbandonedCamp"))     return NSLOCTEXT("QR", "POIOldCamp", "Abandoned Camp");
	return FText::FromName(Archetype);
}

void AQRMinorPOIActor::GetClusterSpec(FName Archetype, TArray<FQRMinorPOIClusterEntry>& Out)
{
	auto Node = [&Out](EQRNodeKind K, int32 N)
	{
		for (int32 i = 0; i < N; ++i) { FQRMinorPOIClusterEntry E; E.Kind = K; Out.Add(E); }
	};
	auto Plant = [&Out](UClass* C, int32 N)
	{
		for (int32 i = 0; i < N; ++i) { FQRMinorPOIClusterEntry E; E.FloraClass = C; Out.Add(E); }
	};
	const FString A = Archetype.ToString();
	if (A == TEXT("RazorstoneRidge"))
	{
		Node(EQRNodeKind::Razorstone, 5);
	}
	else if (A == TEXT("ThermalVentField"))
	{
		Node(EQRNodeKind::Fluxstone, 2);
		Node(EQRNodeKind::TarSeep, 2);
		Plant(AQRFlora_MeltpodRind::StaticClass(), 2);
	}
	else if (A == TEXT("FloodedSinkhole"))
	{
		Node(EQRNodeKind::Stone, 1);
		Plant(AQRFlora_MawcapBloom::StaticClass(), 2);
		Plant(AQRFlora_BlackstemReed::StaticClass(), 2);
		// Last, so the saved slots of the entries above don't shift.
		Plant(AQRWaterSource::StaticClass(), 1);   // the flooded floor (W1)
	}
	else if (A == TEXT("IceTunnel"))
	{
		Node(EQRNodeKind::Frostspark, 3);
		Node(EQRNodeKind::BrineCrust, 2);
		Plant(AQRWaterSource::StaticClass(), 1);   // meltwater (W1), last as above
	}
	else if (A == TEXT("MeteorImpactField"))
	{
		Node(EQRNodeKind::Scrap, 3);
		Node(EQRNodeKind::Vitrified, 2);
	}
	else if (A == TEXT("AbandonedCamp"))
	{
		Node(EQRNodeKind::Scrap, 2);
		Plant(AQRFlora_ThreadmoldSheet::StaticClass(), 3);
	}
}

void AQRMinorPOIActor::ApplyArchetypeVisual()
{
	if (!LandmarkMesh) return;
	if (DisplayName.IsEmpty()) DisplayName = ArchetypeDisplayName(ArchetypeId);

	const FString A = ArchetypeId.ToString();
	if (A == TEXT("AbandonedCamp"))
	{
		BuildOldCamp();
		return;
	}
	const TCHAR* MeshName =
		A == TEXT("RazorstoneRidge")  ? TEXT("SM_POI_RazorstoneRidge") :
		A == TEXT("ThermalVentField") ? TEXT("SM_POI_ThermalVentField") :
		(A == TEXT("FloodedSinkhole") || A == TEXT("IceTunnel")) ? TEXT("SM_POI_FloodedSinkhole_IceTunnel") :
		TEXT("SM_POI_MeteorImpactField");
	const FString Path = FString::Printf(TEXT("/Game/Meshes/POIProps/%s.%s"), MeshName, MeshName);
	if (UStaticMesh* M = LoadObject<UStaticMesh>(nullptr, *Path))
	{
		LandmarkMesh->SetStaticMesh(M);
		// The generated FBX imports at inconsistent scales (see
		// AQRCrashSiteActor::ApplyArchetypeVisual); normalise.
		const float MaxExtent = M->GetBounds().BoxExtent.GetMax();
		if (MaxExtent > 1.0f)
		{
			LandmarkMesh->SetRelativeScale3D(FVector(TargetHalfExtentCm / MaxExtent));
		}
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("[QRMinorPOI] %s: mesh '%s' did not load"), *GetName(), *Path);
	}
}

namespace QROldCamp
{
	// Where a piece stands, from the middle of the first floor, cm and degrees,
	// and how long its longest side is.
	struct FPart { const TCHAR* Mesh; FVector At; FRotator Turn; double LongCm; };
	static const FPart Parts[] = {
		{TEXT("walls_structures/SM_BLD_FLOOR_WOOD"),  FVector(0, 0, -6),       FRotator(0, 0, 0),     400},
		{TEXT("walls_structures/SM_BLD_FLOOR_WOOD"),  FVector(400, 0, -14),    FRotator(-2, 0, 1),    400},
		{TEXT("walls_structures/SM_BLD_WALL_WOOD"),   FVector(-200, 0, -4),    FRotator(2, 0, 0),     400},
		{TEXT("walls_structures/SM_BLD_WALL_WOOD"),   FVector(0, -200, -4),    FRotator(0, 90, 0),    400},
		{TEXT("walls_structures/SM_BLD_WALL_WINDOW"), FVector(400, -200, -12), FRotator(-4, 90, 0),   400},
		{TEXT("walls_structures/SM_BLD_WALL_HALF"),   FVector(604, 10, -20),   FRotator(13, 3, 0),    400},
		{TEXT("walls_structures/SM_BLD_PILLAR"),      FVector(204, 196, -8),   FRotator(4, 0, 3),     300},
		{TEXT("walls_structures/SM_BLD_ROOF_FLAT"),   FVector(470, 60, 30),    FRotator(9, 14, 27),   400},
		{TEXT("walls_structures/SM_BLD_DOOR_WOOD"),   FVector(150, 330, 4),    FRotator(88, 35, 0),   210},
		{TEXT("poi_props/POI_FoodCrate"),             FVector(-120, 120, 6),   FRotator(0, 24, 0),    90},
	};
}

void AQRMinorPOIActor::BuildOldCamp()
{
	TArray<UStaticMeshComponent*> Built;
	GetComponents(Built);
	if (Built.Num() > 1) return;
	for (const QROldCamp::FPart& Part : QROldCamp::Parts)
	{
		const FString Name = FPaths::GetBaseFilename(Part.Mesh);
		UStaticMesh* Shape = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Meshes/%s.%s"), Part.Mesh, *Name));
		if (!Shape) continue;
		// By its bounds: the generated meshes come in at different scales and
		// with their origin at a corner or in the middle.
		const FBox Box = Shape->GetBoundingBox();
		const double Long = Box.GetExtent().GetMax() * 2.0;
		if (Long < 1.0) continue;
		const double Fit = Part.LongCm / Long;
		const FVector Foot(Box.GetCenter().X, Box.GetCenter().Y, Box.Min.Z);
		UStaticMeshComponent* Piece = NewObject<UStaticMeshComponent>(this);
		Piece->SetupAttachment(GetRootComponent());
		Piece->SetStaticMesh(Shape);
		Piece->SetCollisionProfileName(TEXT("BlockAll"));
		Piece->SetRelativeTransform(FTransform(Part.Turn, Part.At - Part.Turn.RotateVector(Foot * Fit), FVector(Fit)));
		Piece->RegisterComponent();
	}
	if (!HasAuthority()) return;
	QRWreckRooms::FSite Place;
	Place.Host = this;
	Place.Id = TEXT("AbandonedCamp");
	const FString Key = FString::Printf(TEXT("OLDCAMP_%d_%d"), FMath::RoundToInt(GetActorLocation().X), FMath::RoundToInt(GetActorLocation().Y));
	Place.Guid = FGuid(GetTypeHash(Key), GetTypeHash(Key + TEXT("::QR")), 0x434D5031u, static_cast<uint32>(Key.Len()));
	Place.Middle = GetActorLocation();
	Place.RadiusCm = 700.0;
	// Against the inside of the long wall.
	Place.Known.Add(FTransform(FRotator(0.0, 90.0, 0.0), FVector(-40.0, -168.0, 2.0)) * FTransform(GetActorRotation(), GetActorLocation()));
	QRWreckRooms::Furnish(Place, Rooms);
}

void AQRMinorPOIActor::BeginPlay()
{
	Super::BeginPlay();
	ApplyArchetypeVisual();
	if (HasAuthority() && bBoreEightHost) TryPlaceBoreEight();
	// Clients: a set that replicated before BeginPlay waited for the
	// landmark's scale (OnRep_AssemblySet undoes it).
	else if (AssemblySet) OnRep_AssemblySet();
}

namespace
{
	// Bore Eight sits beside the ridge, its +Y wall 2 m past the 7 m
	// landmark and the torn -Y wall facing out; the whole bay stays on
	// the 48 m pad. Origin = floor height under the centre crossing.
	FVector BoreEightRoot(const FBox& Box, float LandmarkHalfCm)
	{
		const double CentreY = -(LandmarkHalfCm + 200.0 + Box.GetExtent().Y);
		return FVector(-Box.GetCenter().X, CentreY - Box.GetCenter().Y, 2.0);
	}
}

void AQRMinorPOIActor::TryPlaceBoreEight()
{
	using namespace QRWreckAssembly;
	const FBox Box = IsAvailable(ESet::BoreEight) ? LocalBounds(ESet::BoreEight) : FBox(ForceInit);
	if (!Box.IsValid)
	{
		UE_LOG(LogTemp, Log, TEXT("[QRWreck] Bore Eight not imported (qr_import_art_packs.run()) or qr.CodexArt is 0"));
		return;
	}
	const FVector Root = BoreEightRoot(Box, TargetHalfExtentCm);
	// Unscaled: the landmark root carries its fit scale.
	const FTransform Site(GetActorRotation(), GetActorLocation());
	const FCollisionQueryParams Query(SCENE_QUERY_STAT(QRBorePad), false, this);
	const FCollisionObjectQueryParams Ground(ECC_WorldStatic);
	for (double FX : {0., 1.})
	for (double FY : {0., 1.})
	{
		const FVector Corner(FMath::Lerp(Box.Min.X, Box.Max.X, FX), FMath::Lerp(Box.Min.Y, Box.Max.Y, FY), 0.0);
		const FVector At = Site.TransformPosition(Corner + FVector(Root.X, Root.Y, 0.0));
		FHitResult Hit;
		if (!GetWorld()->LineTraceSingleByObjectType(Hit, At + FVector(0, 0, 600), At - FVector(0, 0, 600), Ground, Query) ||
			FMath::Abs(At.Z - Hit.ImpactPoint.Z) > 40 || Hit.ImpactNormal.Z < .97)
		{
			UE_LOG(LogTemp, Warning, TEXT("[QRWreck] Bore Eight skipped on uneven ground beside %s at %s"),
				*GetName(), *GetActorLocation().ToString());
			return;
		}
	}
	AssemblySet = static_cast<uint8>(ESet::BoreEight);
	OnRep_AssemblySet();
	if (bAssemblyBuilt) FurnishBore();
}

void AQRMinorPOIActor::FurnishBore()
{
	const FBox Box = QRWreckAssembly::LocalBounds(QRWreckAssembly::ESet::BoreEight);
	if (!HasAuthority() || !Box.IsValid) return;
	const FTransform Bay(GetActorRotation(), GetActorLocation());   // unscaled, as above
	const FString Key = FString::Printf(TEXT("BOREEIGHT_%d_%d"),
		FMath::RoundToInt(GetActorLocation().X), FMath::RoundToInt(GetActorLocation().Y));
	QRWreckRooms::FSite Place;
	Place.Host = this;
	Place.Id = TEXT("BoreEight");
	Place.Guid = FGuid(GetTypeHash(Key), GetTypeHash(Key + TEXT("::QR")), 0x424F5245u, static_cast<uint32>(Key.Len()));
	Place.Middle = Bay.TransformPosition(BoreEightRoot(Box, TargetHalfExtentCm));
	Place.RadiusCm = Box.GetExtent().Size2D() + Box.GetCenter().Size2D();
	Place.bFromInside = true;
	if (QRWreckRooms::Furnish(Place, Rooms, RoomTries >= 7)) return;
	if (++RoomTries < 8) GetWorldTimerManager().SetTimer(RoomTimer, this, &AQRMinorPOIActor::FurnishBore, 5.0f, false);
	else UE_LOG(LogTemp, Warning, TEXT("[QRWreck] Bore Eight: %d locked room(s) stand, there is no place for the rest"), Rooms.Num());
}

void AQRMinorPOIActor::OnRep_AssemblySet()
{
	using namespace QRWreckAssembly;
	if (bAssemblyBuilt || AssemblySet != static_cast<uint8>(ESet::BoreEight) ||
		!(HasActorBegunPlay() || IsActorBeginningPlay())) return;
	const FBox Box = LocalBounds(ESet::BoreEight);
	if (!Box.IsValid) return;
	// The landmark is the root and is scaled to TargetHalfExtentCm; undo
	// that so the bay goes in at scale 1, as authored.
	const FVector RootScale = GetRootComponent()->GetRelativeScale3D();
	const FVector Inv(1.0 / FMath::Max(0.001, RootScale.X), 1.0 / FMath::Max(0.001, RootScale.Y),
		1.0 / FMath::Max(0.001, RootScale.Z));
	const FVector Root = BoreEightRoot(Box, TargetHalfExtentCm) * Inv;
	TArray<UStaticMeshComponent*> Parts = Build(this, GetRootComponent(), ESet::BoreEight, FTransform(Root));
	for (UStaticMeshComponent* C : Parts) C->SetRelativeScale3D(Inv);
	if (Parts.IsEmpty()) return;
	bAssemblyBuilt = true;
	DisplayName = NSLOCTEXT("QR", "POIBoreEight", "Bore Eight Engineering Bay");
	UE_LOG(LogTemp, Log, TEXT("[QRWreck] Bore Eight: %d pieces (%.0f x %.0f m) beside %s at %s"),
		Parts.Num(), Box.GetSize().X * .01, Box.GetSize().Y * .01, *GetName(), *GetActorLocation().ToString());
}
