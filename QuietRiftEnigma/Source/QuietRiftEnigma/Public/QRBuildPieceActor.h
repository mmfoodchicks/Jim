#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "QRBuildPieceActor.generated.h"

class UStaticMesh;
class UStaticMeshComponent;

/**
 * A placed build piece that is only a mesh: catalog rows with no actor
 * class of their own (plain walls, floors, props). These used to be bare
 * AActors made on the host, which do not replicate, so a co-op guest could
 * neither see them nor collide with them.
 *
 * The host sets the mesh before the actor finishes spawning; guests get it
 * by replication. The build system still finds the piece through its
 * UQRBuildPieceTag, so saves and restores are unchanged: a save made
 * before this class existed loads into it.
 */
UCLASS(NotBlueprintable)
class QUIETRIFTENIGMA_API AQRBuildPieceActor : public AActor
{
	GENERATED_BODY()

public:
	AQRBuildPieceActor();

	UPROPERTY(VisibleAnywhere, Category = "QR|Build")
	TObjectPtr<UStaticMeshComponent> MeshComp;

	// The piece's mesh. Replicates as an asset reference.
	UPROPERTY(ReplicatedUsing = OnRep_PieceMesh)
	TObjectPtr<UStaticMesh> PieceMesh;

	// The catalog row, for prompts on a guest.
	UPROPERTY(Replicated)
	FName PieceId;

	// Host, before FinishSpawning.
	void InitPiece(UStaticMesh* InMesh, FName InPieceId);

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	UFUNCTION()
	void OnRep_PieceMesh();
};
