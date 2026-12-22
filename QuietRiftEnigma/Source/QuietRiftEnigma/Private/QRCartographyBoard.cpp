#include "QRCartographyBoard.h"
#include "QRBuildTypes.h"
#include "QRCharacter.h"
#include "QRMapDirector.h"
#include "QRMeshFit.h"
#include "Components/BoxComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"

namespace QRBoardLook
{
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
	UStaticMesh* Flat = QRMeshFit::Cube();
	const auto Bar = [Host](UStaticMesh* Shape, const FVector& Middle, const FVector& Along, const FVector& Face, const FVector& Size)
	{
		return QRMeshFit::Bar(Host,nullptr,Shape,Middle,Along,Face,Size);
	};
	for (const double Y : {-82.0,82.0}) Bar(Post,FVector(4.0,Y,90.0),Up,Front,FVector(220.0,9.0,9.0));
	for (int32 I=0; I<5; ++I)
		Bar(I%2 ? PlankA : PlankB,FVector(-3.0,I%2 ? 1.5 : -1.5,84.0+22.0*I),Across,Front,FVector(178.0,21.5,3.0));
	Bar(PlankA,FVector(-10.0,0.0,70.0),Across,Up,FVector(150.0,16.0,2.5));   // a ledge for pencils

	const auto Paper = [&](double Y, double Z, double W, double H, double Lean, const FLinearColor& Tone)
	{
		const FVector Side = Across*FMath::Cos(FMath::DegreesToRadians(Lean))+Up*FMath::Sin(FMath::DegreesToRadians(Lean));
		QRMeshFit::Paint(Bar(Flat,FVector(-5.0,Y,Z),Side,Front,FVector(W,H,0.4)),Tone);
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
	return FText::FromString(TEXT("Copy both ways, read the reports   /   Map Board"));
}

void AQRCartographyBoard::Interact_Implementation(AQRCharacter* By)
{
	if (!HasAuthority() || !By) return;
	if (FVector::DistSquared(By->GetActorLocation(),GetActorLocation())>FMath::Square(450.0)) return;
	UQRMapDirector* Keeper = UQRMapDirector::Get(this);
	if (!Keeper || !Keeper->UseBoard(By,this)) By->NotifyHUD(FText::FromString(TEXT("There is no ground here to map.")));
}
