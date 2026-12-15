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
	static FName OfficeId() { return TEXT("BLD_LEADER_OFFICE"); }
	static FName SchoolId() { return TEXT("BLD_FIELD_SCHOOL"); }
	static FName BunkId() { return TEXT("BLD_CREW_BUNK"); }
	static FName LampId() { return TEXT("BLD_CABIN_LAMP"); }
	FName PlanId() const { return FrameId; }
	FGuid Guid() const;
	bool IsTerminal() const { return FrameId==OfficeId() || FrameId==SchoolId() || FrameId==BunkId(); }
	bool LampOff() const { return bLampOff; }
	void SetLampOff(bool bOff);
	void Assemble();
	virtual void Tick(float DeltaSeconds) override;
	FString RemovalBlocker() const;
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
	UPROPERTY(ReplicatedUsing=Refresh) bool bLampOff=false;
	UPROPERTY() TObjectPtr<class UPointLightComponent> Light;
	float AssemblyAge=0.f;
	FVector FinishAt=FVector::ZeroVector;
	UPROPERTY(ReplicatedUsing=Refresh) FName FrameId;
	UPROPERTY(ReplicatedUsing=Refresh) TObjectPtr<UStaticMesh> SurfaceMesh;
	UPROPERTY(ReplicatedUsing=Refresh) bool bDoorOpen=false;
	UFUNCTION() void Refresh();
};
