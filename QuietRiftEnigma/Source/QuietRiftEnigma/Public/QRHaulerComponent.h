#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "QRHaulerComponent.generated.h"

class AQRDepotActor;
class AActor;
class UQRItemDefinition;
class UQRItemInstance;


/**
 * Hauler FSM state. Drives the tick-based routing.
 */
UENUM(BlueprintType)
enum class EQRHaulerState : uint8
{
	Idle               UMETA(DisplayName = "Idle"),
	SeekDemand         UMETA(DisplayName = "Seek Demand"),
	MoveToDepot        UMETA(DisplayName = "Move to Depot"),
	PickUp             UMETA(DisplayName = "Pick Up"),
	MoveToStation      UMETA(DisplayName = "Move to Station"),
	Deliver            UMETA(DisplayName = "Deliver"),
};


class AQRNPCColonist;
class UQRInventoryComponent;

// Transient job claims are rebuilt from physical inventories and work sites on load.
UCLASS(ClassGroup=(QuietRift), meta=(BlueprintSpawnableComponent))
class QUIETRIFTENIGMA_API UQRHaulerComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UQRHaulerComponent();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Hauler",
		meta = (ClampMin = "50", ClampMax = "1000"))
	float MoveSpeed = 200.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Hauler",
		meta = (ClampMin = "50", ClampMax = "500"))
	float InteractRange = 150.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Hauler",
		meta = (ClampMin = "1", ClampMax = "100"))
	int32 CarryCapacity = 10;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Hauler",
		meta = (ClampMin = "0.5", ClampMax = "30"))
	float IdleSeconds = 3.0f;

	// Max search radius (cm) when looking for depots / stations.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Hauler",
		meta = (ClampMin = "500", ClampMax = "50000"))
	float SearchRadiusCm = 8000.0f;

	// Seconds of Blocked steps (a wall, a mesh wider than InteractRange)
	// before attempting another route.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Hauler",
		meta = (ClampMin = "1", ClampMax = "30"))
	float BlockedGiveUpSeconds = 4.0f;

	UPROPERTY(BlueprintReadOnly, Category = "QR|Hauler|State")
	EQRHaulerState State = EQRHaulerState::Idle;

	// Orders release job claims. Cargo stays in the pack until a return trip.
	UFUNCTION(BlueprintCallable, Category = "QR|Hauler")
	void AbortRun();
	void DropCargo();
	// A depot or work site is being dismantled: a run that was heading
	// there ends now and the worker plans another. Cargo stays in the pack.
	void ReleaseFrom(const AActor* Station);
	virtual void TickComponent(float DeltaTime,ELevelTick TickType,FActorComponentTickFunction* ThisTickFunction) override;
private:
	enum class EJob : uint8 { Return, Supply, Gather, Build, Repair, Refuel, Mend, Sort, Hang, Service };
	EJob Job=EJob::Return;
	uint8 AssignedRole=0;
	float Elapsed=0.f;
	float Blocked=0.f;
	float RetryAfter=0.f;
	FName Pickup;
	int32 Amount=0;
	int32 YieldIndex=INDEX_NONE;
	TWeakObjectPtr<AQRDepotActor> Depot;
	TWeakObjectPtr<AActor> Site;
	TWeakObjectPtr<AActor> Avoid;
	void Phase(EQRHaulerState Next);
	void Reject(AQRNPCColonist* Person,AActor* Target,FName Why);
	void Plan(AQRNPCColonist* Person,UQRInventoryComponent* Pack);
	// The engineer's round: fires and generators that burn low, machines that
	// are worn or have stopped, and worn tools or weapons in the stores. Takes the job when it beats Best.
	void PlanRound(AQRNPCColonist* Person,const TArray<AQRDepotActor*>& Depots,const TSet<AActor*>& Claimed,
		float& Best,FName& Issue);
	// What lies in the wrong store goes to its own (QRDepotRules.h).
	void PlanSorting(AQRNPCColonist* Person,const TArray<AQRDepotActor*>& Depots);
	// Food that will not last goes on a drying rack, and what is dry comes off.
	bool PlanRack(AQRNPCColonist* Person,const TArray<AQRDepotActor*>& Depots);
	// The depots this worker walks to.
	TArray<AQRDepotActor*> StoresInReach(const AQRNPCColonist* Person,float ReachScale=1.f) const;
	// Sets out for the store the first stack in the pack belongs in.
	bool HeadForStore(AQRNPCColonist* Person,UQRInventoryComponent* Pack,const TArray<AQRDepotActor*>& Depots);
	void Commit(AQRNPCColonist* Person,UQRInventoryComponent* Pack,float Delta);
	bool Unload(AQRNPCColonist* Person,UQRInventoryComponent* Pack);
};
