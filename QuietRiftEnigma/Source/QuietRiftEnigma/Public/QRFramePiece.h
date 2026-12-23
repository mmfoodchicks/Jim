#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Engine/TimerHandle.h"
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
	static FName ProperBedId() { return TEXT("BLD_PROPER_BED"); }
	static bool IsBed(FName Id) { return Id==BunkId() || Id==ProperBedId(); }
	static FName LampId() { return TEXT("BLD_CABIN_LAMP"); }
	static FName GateId() { return TEXT("BLD_GATE_TIMBER"); }
	static FName StairsId() { return TEXT("BLD_STAIRS"); }
	static FName LadderId() { return TEXT("BLD_LADDER"); }
	FName PlanId() const { return FrameId; }
	FGuid Guid() const;
	bool IsTerminal() const { return FrameId==OfficeId() || FrameId==SchoolId() || IsBed(FrameId); }
	bool LampOff() const { return bLampOff; }
	void SetLampOff(bool bOff);
	void Assemble();
	static bool CrewBuildable(FName Id);
	bool Unfinished() const { return WallProgress<1.f; }
	bool NeedsRepair() const { return !Unfinished() && Condition<=.75f; }
	float Completion() const { return WallProgress; }
	float Integrity() const { return Condition; }
	float WeatherHours() const { return ExposureHours; }
	FName RepairPart() const;
	void RestoreWall(float Progress,float Health,float Age);
	void WeatherWall(float Hours);
	void BuildWall(float Delta,float Speed);
	bool RepairWall(class UQRInventoryComponent* From);
	// Walls, windows, half walls, doors and gates give way when raiders hammer
	// at them long enough. Broken = a stump to step over (a door or gate hangs
	// open) until somebody mends it: the same repair as a worn wall, twice.
	bool Breakable() const;
	bool Broken() const { return !Unfinished() && Breakable() && Condition<=.001f; }
	// One swing by a raider, in the Field Manual's hit points. True when it broke.
	bool TakeBlow(float Damage);
	// Somebody could walk through here: broken, or left open.
	bool LetsThrough() const;
	// What it still takes to get through, in hit points. 0 = nothing.
	float HpLeft() const;
	// A wall with a hole for a door in it (the door is a piece of its own).
	bool IsDoorway() const;
	bool IsGate() const;
	// Something to stand on: a foundation, an upper floor, the landing of the stairs.
	bool IsFloor() const;
	bool IsLadder() const { return FrameId==LadderId(); }
	// The far end of a ladder, for a player who stands at the other one. False with
	// a reason when there is nothing to stand on or no room.
	bool LadderEnd(const APawn& Who, FVector& OutAt, FText& OutReason) const;
	bool LeadsUp(const APawn& Who) const;
	// The piece in this slot that a better one, or a window for a wall, may take the
	// place of. Everything that stands on it or hangs in it stays.
	static AQRFramePiece* Replaced(const UWorld* World, FName Id, const FVector& At);
	// What repairs are short of, in the words of UQRDepartment.
	FName RepairIssue() const;
	// For whoever looks for a way (QRWayfinder.cpp): the walls on the ground near
	// a place, and the doors and gates that are shut but open for them. For
	// anybody else (bOpensForThem false) those are walls too.
	struct FGroundPlan
	{
		TArray<FVector> Walls;                    // pairs of ends
		TArray<FVector> Doorways;                 // pairs: the middle, and which way it leads through
		TArray<const AQRFramePiece*> Shut;
		const AQRFramePiece* Nearest = nullptr;   // all of a house stands on one lattice
	};
	static FGroundPlan GroundPlan(const UWorld* World, const FVector& At, double WithinCm, bool bOpensForThem);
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

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	// Doors and gates open for the colony's own people and close behind them.
	// One a player opened stays open, until raiders are near.
	void MindTheDoor();
	bool Swing(bool bOpen);
	float HpWhole() const;
	FTimerHandle DoorTimer;
	bool bOpenedForSomebody=false;
	int32 QuietLooks=0;
	UPROPERTY() TObjectPtr<UQRBuildPieceTag> Tag;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Surface;
	UPROPERTY() TObjectPtr<USceneComponent> Hinge;
	UPROPERTY() TArray<TObjectPtr<UBoxComponent>> Blocks;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Landing;   // of the stairs
	UPROPERTY(ReplicatedUsing=Refresh) bool bLampOff=false;
	UPROPERTY() TObjectPtr<class UPointLightComponent> Light;
	float AssemblyAge=0.f;
	UPROPERTY(ReplicatedUsing=Refresh) float WallProgress=1.f;
	UPROPERTY(ReplicatedUsing=Refresh) float Condition=1.f;
	float ExposureHours=0.f;
	FVector FinishAt=FVector::ZeroVector;
	UPROPERTY(ReplicatedUsing=Refresh) FName FrameId;
	UPROPERTY(ReplicatedUsing=Refresh) TObjectPtr<UStaticMesh> SurfaceMesh;
	UPROPERTY(ReplicatedUsing=Refresh) bool bDoorOpen=false;
	UFUNCTION() void Refresh();
};
