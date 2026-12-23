#include "QRWashStand.h"
#include "QRBuildTypes.h"
#include "QRCharacter.h"
#include "QRMeshFit.h"
#include "Components/BoxComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"

AQRWashStand::AQRWashStand()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	SetReplicatingMovement(false);
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Ground")));

	const FBox Room = Footprint();
	Frame = CreateDefaultSubobject<UBoxComponent>(TEXT("Frame"));
	Frame->SetupAttachment(GetRootComponent());
	Frame->InitBoxExtent(Room.GetExtent());
	Frame->SetRelativeLocation(Room.GetCenter());
	Frame->SetCollisionProfileName(TEXT("BlockAll"));
	Frame->SetCollisionObjectType(ECC_WorldStatic);
	Frame->SetGenerateOverlapEvents(false);
}

const FQRBuildPieceRow& AQRWashStand::Plan()
{
	static const FQRBuildPieceRow Row = []
	{
		FQRBuildPieceRow Out;
		Out.DisplayName = FText::FromString(TEXT("Wash Stand"));
		Out.Category = EQRBuildCategory::Structural;
		Out.RequiredTechNodeId = TechId();
		Out.Mesh = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Engine/BasicShapes/Cube.Cube")));
		Out.MaterialCost.Add({FName(TEXT("MAT_GLASSBARK_PLANK")),3,false});
		Out.MaterialCost.Add({FName(TEXT("MAT_SCRAP_METAL")),1,false});
		Out.MaterialCost.Add({FName(TEXT("MAT_BINDING_ROPE")),1,false});
		return Out;
	}();
	return Row;
}

FString AQRWashStand::Hint()
{
	return TEXT("A mirror to change how you look");
}

void AQRWashStand::Dress(AActor* Host)
{
	if (!Host || !Host->GetRootComponent()) return;
	const FVector Up = FVector::UpVector, Across = FVector::RightVector, Front = -FVector::ForwardVector;
	UStaticMesh* Post = QRMeshFit::Mesh(TEXT("/Game/WoodenProps/StaticMeshes/SingleParts/SingleLog1"));
	UStaticMesh* Plank = QRMeshFit::Mesh(TEXT("/Game/WoodenProps/StaticMeshes/SingleParts/Plank1"));
	UStaticMesh* Round = QRMeshFit::Mesh(TEXT("/Engine/BasicShapes/Cylinder"));
	UStaticMesh* Flat = QRMeshFit::Cube();
	const auto Bar = [Host](UStaticMesh* Shape, const FVector& Middle, const FVector& Along, const FVector& Face, const FVector& Size)
	{
		return QRMeshFit::Bar(Host, nullptr, Shape, Middle, Along, Face, Size);
	};
	const auto Painted = [&Bar](UStaticMesh* Shape, const FVector& Middle, const FVector& Along, const FVector& Face,
		const FVector& Size, const FLinearColor& Tone)
	{
		if (UStaticMeshComponent* Part = Bar(Shape, Middle, Along, Face, Size)) QRMeshFit::Paint(Part, Tone);
	};
	for (const double Y : { -38.0, 38.0 })
	{
		Bar(Post, FVector(17.0, Y, 92.0), Up, Front, FVector(184.0, 7.0, 7.0));    // up past the mirror
		Bar(Post, FVector(-19.0, Y, 41.0), Up, Front, FVector(82.0, 7.0, 7.0));
	}
	for (const double X : { -14.0, 8.0 }) Bar(Plank, FVector(X, 0.0, 84.0), Across, Up, FVector(86.0, 21.0, 3.0));
	Bar(Plank, FVector(0.0, 0.0, 30.0), Across, Up, FVector(80.0, 24.0, 2.5));     // a shelf for the bucket
	Painted(Round, FVector(-5.0, 0.0, 89.0), Across, Up, FVector(34.0, 34.0, 8.0), FLinearColor(.24f, .26f, .28f));   // the bowl
	Painted(Flat, FVector(13.0, 0.0, 142.0), Up, Front, FVector(58.0, 44.0, 2.0), FLinearColor(.09f, .07f, .05f));
	Painted(Flat, FVector(11.4, 0.0, 142.0), Up, Front, FVector(52.0, 38.0, 1.0), FLinearColor(.50f, .58f, .62f));    // the mirror
}

void AQRWashStand::BeginPlay()
{
	Super::BeginPlay();
	Dress(this);
}

bool AQRWashStand::CanInteract_Implementation(AQRCharacter* By) const
{
	return By != nullptr;
}

FText AQRWashStand::GetInteractPrompt_Implementation(AQRCharacter* By) const
{
	return FText::FromString(TEXT("Look in the mirror   /   Wash Stand"));
}

void AQRWashStand::Interact_Implementation(AQRCharacter* By)
{
	// The screen opens on the machine of whoever pressed F (AQRCharacter::TryInteract).
}
