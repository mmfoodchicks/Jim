#include "QRMinorPOIActor.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Net/UnrealNetwork.h"
#include "Flora/QRFlora_MeltpodRind.h"
#include "Flora/QRFlora_MawcapBloom.h"
#include "Flora/QRFlora_BlackstemReed.h"
#include "QRWaterSource.h"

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
}

bool AQRMinorPOIActor::IsMinorArchetype(FName Archetype)
{
	static const TSet<FName> Minor = {
		FName(TEXT("RazorstoneRidge")), FName(TEXT("ThermalVentField")),
		FName(TEXT("FloodedSinkhole")), FName(TEXT("IceTunnel")),
		FName(TEXT("MeteorImpactField")),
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
}

void AQRMinorPOIActor::ApplyArchetypeVisual()
{
	if (!LandmarkMesh) return;
	if (DisplayName.IsEmpty()) DisplayName = ArchetypeDisplayName(ArchetypeId);

	const FString A = ArchetypeId.ToString();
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

void AQRMinorPOIActor::BeginPlay()
{
	Super::BeginPlay();
	ApplyArchetypeVisual();
}
