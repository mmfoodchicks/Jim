#include "QRFieldShelter.h"
#include "Components/BoxComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"

AQRFieldShelter::AQRFieldShelter()
{
	bReplicates=true;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Ground")));
	auto* Bed=CreateDefaultSubobject<UBoxComponent>(TEXT("RestArea"));
	Bed->SetupAttachment(GetRootComponent());
	Bed->InitBoxExtent(FVector(113,86,57));
	Bed->SetRelativeLocation(FVector(0,0,57));
	Bed->SetCanEverAffectNavigation(false);
	Bed->SetGenerateOverlapEvents(false);
	Bed->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Bed->SetCollisionResponseToAllChannels(ECR_Ignore);
	Bed->SetCollisionResponseToChannel(ECC_Visibility,ECR_Block);
}

void AQRFieldShelter::BeginPlay()
{
	Super::BeginPlay();
	const bool bBedroll=IsA<AQRBedroll>();
	if (bBedroll)
	{
		if (auto* Bed=FindComponentByClass<UBoxComponent>())
		{
			Bed->SetBoxExtent(FVector(100,44,9));
			Bed->SetRelativeLocation(FVector(0,0,9));
		}
	}
	Dress(this,bBedroll);
}

bool AQRFieldShelter::Covers(const FVector& Viewer) const
{
	const FVector P=GetActorTransform().InverseTransformPosition(Viewer);
	return FMath::Abs(P.X)<=142 && FMath::Abs(P.Y)<=105 && P.Z>=-20 && P.Z<=204;
}

void AQRFieldShelter::Dress(AActor* Host, bool bBedroll)
{
	if (!Host || !Host->GetRootComponent()) return;
	auto* Panel=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube"));
	auto* Cloth=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Polar/Materials/Cloth/M_Cloth_Brown_Inst.M_Cloth_Brown_Inst"));
	auto* Timber=LoadObject<UStaticMesh>(nullptr,TEXT("/Game/WoodenProps/StaticMeshes/SingleParts/SingleLog1.SingleLog1"));
	auto* Bedding=LoadObject<UStaticMesh>(nullptr,TEXT("/Game/DeepWaterStation/Meshes/SM_BedSheets01.SM_BedSheets01"));
	auto Add=[&](UStaticMesh* Mesh,FVector Center,FQuat Orient,FVector Size,UMaterialInterface* Material)
	{
		if (!Mesh) return;
		const FVector Bounds=Mesh->GetBoundingBox().GetSize();
		const FVector Scale=Size/FVector(FMath::Max(1.,Bounds.X),FMath::Max(1.,Bounds.Y),FMath::Max(1.,Bounds.Z));
		auto* Part=NewObject<UStaticMeshComponent>(Host);
		Part->SetupAttachment(Host->GetRootComponent());
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetCanEverAffectNavigation(false);
		Part->SetMobility(EComponentMobility::Movable);
		Part->SetStaticMesh(Mesh);
		if (Material) Part->SetMaterial(0,Material);
		const FVector Offset=Orient.RotateVector(Mesh->GetBoundingBox().GetCenter()*Scale);
		Part->SetRelativeTransform(FTransform(Orient,Center-Offset,Scale));
		Part->RegisterComponent();
	};
	Add(Bedding ? Bedding : Panel,FVector(0,0,6),FQuat::Identity,FVector(205,92,12),Bedding ? nullptr : Cloth);
	if (bBedroll)
	{
		Add(Panel,FVector(-78,0,15),FQuat::Identity,FVector(40,76,9),Cloth);
		return;
	}
	auto Pole=[&](FVector A,FVector B)
	{
		if (!Timber) return;
		const FVector Dim=Timber->GetBoundingBox().GetSize();
		const int32 Axis=Dim.X>=Dim.Y && Dim.X>=Dim.Z ? 0 : Dim.Y>=Dim.Z ? 1 : 2;
		FVector LongAxis=FVector::ZeroVector, Size(7.);
		LongAxis[Axis]=1.;
		Size[Axis]=(B-A).Size();
		Add(Timber,(A+B)*.5,FQuat::FindBetweenNormals(LongAxis,(B-A).GetSafeNormal()),Size,nullptr);
	};
	for (double Side : {-1.,1.})
	{
		const FVector Edge(0,Side*99,6), Ridge(0,0,145);
		const FVector Span=Ridge-Edge;
		Add(Panel,(Edge+Ridge)*.5,FRotationMatrix::MakeFromXY(FVector::ForwardVector,Span).ToQuat(),
			FVector(244,Span.Size(),2.2),Cloth);
		for (double X : {-108.,108.})
			Pole(FVector(X,Side*101,-10),FVector(X,-Side*5,155));
	}
	Pole(FVector(-134,0,145),FVector(134,0,145));

}
