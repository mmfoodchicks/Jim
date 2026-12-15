#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "QRBuildTypes.h"
#include "QRFramePiece.generated.h"

class UQRBuildPieceTag;
class UStaticMesh;
class UStaticMeshComponent;
class UBoxComponent;

// The save transform stays fixed even when the door leaf swings.
UCLASS()
class QUIETRIFTENIGMA_API AQRFramePiece : public AActor
{
	GENERATED_BODY()
public:
	AQRFramePiece();
	static const TMap<FName,FQRBuildPieceRow>& Plans();
	static UStaticMesh* MeshFor(FName Id, const FQRBuildPieceRow* Row);
	static FString Hint(FName Id);
	static int32 BuildOrder(FName Id);
	static AQRFramePiece* Place(UWorld* World, UStaticMesh* Mesh, FName Id,
		const FTransform& Pose, FGuid Guid, bool bOpen=false);
	static void Preview(AActor* Ghost, UStaticMesh* Mesh, FName Id);
	static bool Solve(UWorld* World, FName Id, const FVector& Eye, const FHitResult& Hit,
		FVector& Point, FRotator& Rotation, FText& Reason);
	bool IsDoor() const;
	bool IsOpen() const { return bDoorOpen; }
	bool ProvidesCover() const;
	bool ToggleDoor();
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

private:
	UPROPERTY() TObjectPtr<UQRBuildPieceTag> Tag;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Surface;
	UPROPERTY() TObjectPtr<USceneComponent> Hinge;
	UPROPERTY() TArray<TObjectPtr<UBoxComponent>> Blocks;
	UPROPERTY(ReplicatedUsing=Refresh) FName FrameId;
	UPROPERTY(ReplicatedUsing=Refresh) TObjectPtr<UStaticMesh> SurfaceMesh;
	UPROPERTY(ReplicatedUsing=Refresh) bool bDoorOpen=false;
	UFUNCTION() void Refresh();
};
