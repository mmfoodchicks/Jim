#include "QRCrashSiteActor.h"
#include "QRSalvageLayout.h"
#include "Misc/Paths.h"
#include "CollisionQueryParams.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"

namespace QRSalvage
{
	static UStaticMesh* LoadPart(Part Kind)
	{
		// All paths are existing station-kit assets. The imported meshes
		// have different pivots, size units and collision conventions.
		const TCHAR* Path = nullptr;
		switch (Kind)
		{
		case Part::Floor: Path = TEXT("/Game/ModularSciFiStation/Environment/Floor/SM_floor_400x400_01"); break;
		case Part::Wall: Path = TEXT("/Game/ModularSciFiStation/Environment/Walls/A/SM_wall_400_a_02"); break;
		case Part::Rib: Path = TEXT("/Game/ModularSciFiStation/Environment/Scaffold/SM_hydraulic_pillar_400_01"); break;
		case Part::Roof: Path = TEXT("/Game/ModularSciFiStation/Environment/Floor/SM_floor_400x400_02"); break;
		case Part::Terminal: Path = TEXT("/Game/DeepWaterStation/Meshes/SM_Terminal01"); break;
		case Part::Screen: Path = TEXT("/Game/DeepWaterStation/Meshes/SM_ScreensA01"); break;
		case Part::Chair: Path = TEXT("/Game/DeepWaterStation/Meshes/SM_ChairA04"); break;
		case Part::Generator: Path = TEXT("/Game/Polar/Meshes/Props/SM_Generator_Body"); break;
		case Part::Vent: Path = TEXT("/Game/ModularSciFiStation/Environment/Props/Ventilation/SM_vent_02"); break;
		case Part::Truss: Path = TEXT("/Game/ModularSciFiStation/Environment/Scaffold/SM_scaffold_400x400_01"); break;
		case Part::Radar: Path = TEXT("/Game/ModularSciFiStation/Environment/Props/Radar/SM_radar_01"); break;
		case Part::Antenna: Path = TEXT("/Game/ModularSciFiStation/Environment/Props/Radar/SM_antenna_01"); break;
		case Part::Container: Path = TEXT("/Game/DeepWaterStation/Meshes/SM_Container02"); break;
		case Part::Conduit: Path = TEXT("/Game/ModularSciFiStation/Environment/Props/Ceiling/SM_ceiling_pipes_400_01"); break;
		case Part::Cylinder: Path = TEXT("/Game/DeepWaterStation/Meshes/SM_OxygenCylinder01"); break;
		}
		if (!Path) return nullptr;
		const FString Package(Path);
		const FString Full = Package + TEXT(".") + FPaths::GetCleanFilename(Package);
		return LoadObject<UStaticMesh>(nullptr,*Full,nullptr,LOAD_NoWarn | LOAD_Quiet);
	}
}

void AQRCrashSiteActor::TryAddMajorSection()
{
	if (!HasAuthority() || SectionKind || !WreckMesh || !WreckMesh->GetStaticMesh()) return;
	const bool bBridge = ArchetypeId == TEXT("MajorCrash_CommandBridge");
	if (!bBridge && ArchetypeId != TEXT("MajorCrash_EngineeringCore")) return;
	// The fitted terrain leaves a flat pad. An authored hill or missing
	// collision should keep the ordinary wreck rather than float a room.
	const FCollisionQueryParams Query(SCENE_QUERY_STAT(QRWreckPad),false,this);
	const FCollisionObjectQueryParams Ground(ECC_WorldStatic);
	for (double X : {14.,19.,24.,29.,34.})
	for (double Y : {-9.,-5.,0.,5.,9.})
	{
		const FVector At = GetActorTransform().TransformPosition(FVector(X*100,Y*100,0));
		FHitResult Hit;
		if (!GetWorld()->LineTraceSingleByObjectType(Hit,At+FVector(0,0,500),At-FVector(0,0,50),Ground,Query) ||
			FMath::Abs(At.Z-Hit.ImpactPoint.Z)>5 || Hit.ImpactNormal.Z < .99)
		{
			UE_LOG(LogTemp,Warning,TEXT("[QRWreck] %s skipped attached section on uneven ground"),*ArchetypeId.ToString());
			return;
		}
	}
	SectionKind = bBridge ? 1 : 2;
	OnRep_SectionKind();
}

void AQRCrashSiteActor::OnRep_SectionKind()
{
	using namespace QRSalvage;
	if (!SectionKind || bSectionBuilt || !WreckMesh) return;
	const bool bBridge = SectionKind == 1;
	if (!HasAuthority()) ApplyArchetypeVisual();
	UStaticMesh* Hull = WreckMesh->GetStaticMesh();
	if (!Hull) return;
	UStaticMesh* Floor = LoadPart(Part::Floor);
	UStaticMesh* Wall = LoadPart(Part::Wall);
	if (!Floor || !Wall)
	{
		UE_LOG(LogTemp,Warning,TEXT("[QRWreck] Station kit missing for %s"),*ArchetypeId.ToString());
		return;
	}
	bSectionBuilt = true;
	DisplayName = bBridge ? NSLOCTEXT("QR","BridgeWreck","Command Bridge")
		: NSLOCTEXT("QR","CoreWreck","Engineering Core");
	// Centre the 18 m broken nose horizontally, leaving a clear approach
	// to the new section regardless of the source FBX's pivot.
	const FVector Offset = Hull->GetBounds().Origin * WreckMesh->GetRelativeScale3D();
	WreckMesh->SetRelativeLocation(FVector(-Offset.X,-Offset.Y,0));

	TMap<Part,UStaticMesh*> Cache;
	Cache.Add(Part::Floor,Floor);
	Cache.Add(Part::Wall,Wall);
	Plan(bBridge,[&](const Piece& P)
	{
		if (!Cache.Contains(P.Kind)) Cache.Add(P.Kind,LoadPart(P.Kind));
		UStaticMesh* Mesh = Cache.FindRef(P.Kind);
		if (!Mesh) return;
		const FVector Desired(P.Width*100,P.Depth*100,P.Height*100);
		FVector Center(P.X*100,P.Y*100,P.Z*100+Desired.Z*.5);
		const FBox Bounds = Mesh->GetBoundingBox();
		const FVector Size = Bounds.GetSize();
		if (Size.Z < .01 && P.Kind == Part::Floor) Center.Z = Deck*100;
		if (Size.GetMin() < .01 && P.Kind != Part::Floor && P.Kind != Part::Roof &&
			P.Kind != Part::Wall && P.Kind != Part::Screen) return;
		// Match the long edge of the modular walls to the planned bay.
		double Yaw = P.Yaw;
		if (P.Kind == Part::Wall && Size.Y > Size.X) Yaw += 90;
		const FRotator Rotation(0,Yaw,0);
		const FVector Target = Rotation.UnrotateVector(Desired).GetAbs();
		const FVector Scale(Size.X < .01 ? 1 : Target.X/Size.X,
			Size.Y < .01 ? 1 : Target.Y/Size.Y, Size.Z < .01 ? 1 : Target.Z/Size.Z);
		const FVector Translation = Center - Rotation.RotateVector(Bounds.GetCenter()*Scale);
		UStaticMeshComponent* Visual = NewObject<UStaticMeshComponent>(this);
		Visual->SetupAttachment(GetRootComponent());
		Visual->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Visual->SetCanEverAffectNavigation(false);
		Visual->SetStaticMesh(Mesh);
		Visual->SetRelativeTransform(FTransform(Rotation,Translation,Scale));
		Visual->RegisterComponent();

		// Flat, reliable collision independent of the imported hulls. A
		// shared slab below spans all floor panels without internal seams.
		if (P.Kind == Part::Floor || P.Z > 6.5) return;
		UBoxComponent* Block = NewObject<UBoxComponent>(this);
		Block->SetupAttachment(GetRootComponent());
		Block->SetRelativeLocation(Center);
		Block->InitBoxExtent(Desired*.5);
		Block->SetCollisionProfileName(TEXT("BlockAllDynamic"));
		Block->SetGenerateOverlapEvents(false);
		Block->RegisterComponent();
	});

	UBoxComponent* Slab = NewObject<UBoxComponent>(this);
	Slab->SetupAttachment(GetRootComponent());
	Slab->SetRelativeLocation(FVector(2400,0,Deck*100-10));
	Slab->InitBoxExtent(FVector(1000,600,10));
	Slab->SetCollisionProfileName(TEXT("BlockAllDynamic"));
	Slab->SetGenerateOverlapEvents(false);
	Slab->RegisterComponent();
	if (GetNetMode() != NM_DedicatedServer)
	{
		for (int32 K=0; K<2; ++K)
		{
			UPointLightComponent* Light = NewObject<UPointLightComponent>(this);
			Light->SetupAttachment(GetRootComponent());
			Light->SetRelativeLocation(FVector(BayX[K]*100,BayY[K]*100,310));
			Light->SetLightColor(bBridge ? FLinearColor(.21f,.72f,1.f) : FLinearColor(1.f,.28f,.06f));
			Light->SetIntensity(1850.f);
			Light->SetAttenuationRadius(670.f);
			Light->SetCastShadows(false);
			Light->RegisterComponent();
		}
	}
	UE_LOG(LogTemp,Log,TEXT("[QRWreck] %s section built at %s"),*DisplayName.ToString(),*GetActorLocation().ToString());
}
