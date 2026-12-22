#include "QRBuildPieceActor.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Net/UnrealNetwork.h"

AQRBuildPieceActor::AQRBuildPieceActor()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	// It never moves: the spawn transform is all a guest needs.
	SetReplicatingMovement(false);

	MeshComp = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	SetRootComponent(MeshComp);
	MeshComp->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	// WorldStatic: what the snap and overlap queries of build mode look for.
	MeshComp->SetCollisionObjectType(ECC_WorldStatic);
	MeshComp->SetMobility(EComponentMobility::Static);
}

void AQRBuildPieceActor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AQRBuildPieceActor, PieceMesh);
	DOREPLIFETIME(AQRBuildPieceActor, PieceId);
}

void AQRBuildPieceActor::InitPiece(UStaticMesh* InMesh, FName InPieceId)
{
	PieceId = InPieceId;
	PieceMesh = InMesh;
	// Not registered yet (deferred spawn), so a Static component takes it.
	if (MeshComp) MeshComp->SetStaticMesh(InMesh);
}

void AQRBuildPieceActor::OnRep_PieceMesh()
{
	if (!MeshComp || MeshComp->GetStaticMesh() == PieceMesh) return;
	// A registered Static component refuses a new mesh in a live world:
	// make it Movable for the swap, then Static again.
	MeshComp->SetMobility(EComponentMobility::Movable);
	MeshComp->SetStaticMesh(PieceMesh);
	MeshComp->SetMobility(EComponentMobility::Static);
}
