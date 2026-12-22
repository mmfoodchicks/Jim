#include "QRCartographyBoard.h"
#include "QRBuildTypes.h"
#include "QRCharacter.h"
#include "QRMapDirector.h"
#include "Components/BoxComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace QRBoardLook
{
	// Fits a mesh into a bar: its longest side along Along, its thinnest one
	// along Face, whichever way it was modelled.
	static UStaticMeshComponent* Bar(AActor* Host, UStaticMesh* Shape, const FVector& Middle,
		const FVector& Along, const FVector& Face, const FVector& LongWideThin)
	{
		if (!Host || !Shape) return nullptr;
		const FBox Box = Shape->GetBoundingBox();
		const FVector Dim = Box.GetSize();
		int32 Long = 0, Thin = 0;
		for (int32 I=1; I<3; ++I)
		{
			if (Dim[I]>Dim[Long]) Long = I;
			if (Dim[I]<=Dim[Thin]) Thin = I;
		}
		if (Thin==Long) Thin = (Long+2)%3;   // a cube: any order will do
		const int32 Wide = 3-Long-Thin;
		FVector Image[3];
		Image[Long] = Along.GetSafeNormal();
		Image[Thin] = Face.GetSafeNormal();
		// The third axis follows from the other two, or the part would be mirrored.
		Image[Wide] = FVector::CrossProduct(Image[(Wide+1)%3],Image[(Wide+2)%3]);
		const FQuat Turn = FMatrix(Image[0],Image[1],Image[2],FVector::ZeroVector).ToQuat();
		FVector Scale;
		Scale[Long] = LongWideThin.X/FMath::Max(1.0,Dim[Long]);
		Scale[Wide] = LongWideThin.Y/FMath::Max(1.0,Dim[Wide]);
		Scale[Thin] = LongWideThin.Z/FMath::Max(1.0,Dim[Thin]);
		UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(Host);
		Part->SetupAttachment(Host->GetRootComponent());
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetCanEverAffectNavigation(false);
		Part->SetMobility(EComponentMobility::Movable);
		Part->SetStaticMesh(Shape);
		Part->SetRelativeTransform(FTransform(Turn,Middle-Turn.RotateVector(Box.GetCenter()*Scale),Scale));
		Part->RegisterComponent();
		return Part;
	}

	static UStaticMesh* Wood(const TCHAR* Name)
	{
		return LoadObject<UStaticMesh>(nullptr,*FString::Printf(TEXT("/Game/WoodenProps/StaticMeshes/SingleParts/%s.%s"),Name,Name));
	}
}

AQRCartographyBoard::AQRCartographyBoard()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	SetReplicatingMovement(false);
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Ground")));

	Frame = CreateDefaultSubobject<UBoxComponent>(TEXT("Frame"));
	Frame->SetupAttachment(GetRootComponent());
	Frame->InitBoxExtent(FVector(10.0,92.0,100.0));
	Frame->SetRelativeLocation(FVector(0.0,0.0,100.0));
	Frame->SetCollisionProfileName(TEXT("BlockAll"));
	Frame->SetCollisionObjectType(ECC_WorldStatic);
	Frame->SetGenerateOverlapEvents(false);
}

const FQRBuildPieceRow& AQRCartographyBoard::Plan()
{
	static const FQRBuildPieceRow Row = []
	{
		FQRBuildPieceRow Out;
		Out.DisplayName = FText::FromString(TEXT("Map Board"));
		Out.Category = EQRBuildCategory::Structural;
		Out.RequiredTechNodeId = TechId();
		Out.Mesh = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Engine/BasicShapes/Cube.Cube")));
		Out.MaterialCost.Add({FName(TEXT("MAT_GLASSBARK_PLANK")),4,false});
		Out.MaterialCost.Add({FName(TEXT("CMP_CLOTH_BOLT")),1,false});
		Out.MaterialCost.Add({FName(TEXT("MAT_BINDING_ROPE")),2,false});
		return Out;
	}();
	return Row;
}

FString AQRCartographyBoard::Hint()
{
	return TEXT("Everybody's map in one place   /   Scouts go out and report here");
}

void AQRCartographyBoard::Dress(AActor* Host)
{
	using namespace QRBoardLook;
	if (!Host || !Host->GetRootComponent()) return;
	const FVector Up = FVector::UpVector, Across = FVector::RightVector, Front = -FVector::ForwardVector;
	UStaticMesh* Post = Wood(TEXT("SingleLog1"));
	UStaticMesh* PlankA = Wood(TEXT("Plank1"));
	UStaticMesh* PlankB = Wood(TEXT("Plank2"));
	UStaticMesh* Flat = LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube"));
	for (const double Y : {-82.0,82.0}) Bar(Host,Post,FVector(4.0,Y,90.0),Up,Front,FVector(220.0,9.0,9.0));
	for (int32 I=0; I<5; ++I)
		Bar(Host,I%2 ? PlankA : PlankB,FVector(-3.0,I%2 ? 1.5 : -1.5,84.0+22.0*I),Across,Front,FVector(178.0,21.5,3.0));
	Bar(Host,PlankA,FVector(-10.0,0.0,70.0),Across,Up,FVector(150.0,16.0,2.5));   // a ledge for pencils

	UMaterialInterface* Plain = LoadObject<UMaterialInterface>(nullptr,TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	const auto Paper = [&](double Y, double Z, double W, double H, double Lean, const FLinearColor& Tone)
	{
		const FVector Side = Across*FMath::Cos(FMath::DegreesToRadians(Lean))+Up*FMath::Sin(FMath::DegreesToRadians(Lean));
		UStaticMeshComponent* Sheet = Bar(Host,Flat,FVector(-5.0,Y,Z),Side,Front,FVector(W,H,0.4));
		if (!Sheet || !Plain) return;
		if (UMaterialInstanceDynamic* Dye = UMaterialInstanceDynamic::Create(Plain,Host))
		{
			Dye->SetVectorParameterValue(TEXT("Color"),Tone);
			Sheet->SetMaterial(0,Dye);
		}
	};
	const FLinearColor Old(0.52f,0.44f,0.31f), Fresh(0.60f,0.54f,0.42f);
	Paper(-18.0,130.0,112.0,84.0,0.6,Old);
	Paper(62.0,156.0,24.0,17.0,-3.0,Fresh);
	Paper(60.0,131.0,26.0,18.0,2.2,Fresh);
	Paper(63.0,105.0,23.0,17.0,-1.4,Fresh);
}

void AQRCartographyBoard::BeginPlay()
{
	Super::BeginPlay();
	Dress(this);
	if (!HasAuthority()) return;
	if (UQRMapDirector* Keeper = UQRMapDirector::Get(this)) Keeper->AddBoard(this);
}

void AQRCartographyBoard::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (HasAuthority())
		if (UQRMapDirector* Keeper = UQRMapDirector::Get(this)) Keeper->RemoveBoard(this);
	Super::EndPlay(EndPlayReason);
}

bool AQRCartographyBoard::CanInteract_Implementation(AQRCharacter* By) const
{
	return By!=nullptr;
}

FText AQRCartographyBoard::GetInteractPrompt_Implementation(AQRCharacter* By) const
{
	return FText::FromString(TEXT("Map Board   /   F: copy both ways, read the reports"));
}

void AQRCartographyBoard::Interact_Implementation(AQRCharacter* By)
{
	if (!HasAuthority() || !By) return;
	if (FVector::DistSquared(By->GetActorLocation(),GetActorLocation())>FMath::Square(450.0)) return;
	UQRMapDirector* Keeper = UQRMapDirector::Get(this);
	if (!Keeper || !Keeper->UseBoard(By,this)) By->NotifyHUD(FText::FromString(TEXT("There is no ground here to map.")));
}
