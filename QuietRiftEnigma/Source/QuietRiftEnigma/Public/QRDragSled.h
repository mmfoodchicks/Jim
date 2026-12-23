#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Subsystems/WorldSubsystem.h"
#include "QRInteractable.h"
#include "QRDragSled.generated.h"

class AQRCharacter;
class AQRWorldItem;
class UBoxComponent;
class UQRInventoryComponent;
class UQRItemInstance;
class USceneComponent;
class UStaticMeshComponent;
struct FQRSledSaveData;
namespace QRSled { struct FKind; }

// Where a sled lies while nobody pulls it: the point that drags, and its heading.
USTRUCT()
struct FQRSledRest
{
	GENERATED_BODY()
	UPROPERTY() FVector At = FVector::ZeroVector;
	UPROPERTY() float Yaw = 0.0f;
};

/**
 * A travois or drag sled standing on the ground, with its own load.
 *
 * Dropping or using the item sets one down (UQRSledDrops). F opens it in
 * the depot's panel, F while crouched takes the rope, F again lets go.
 * Whoever holds the rope pulls it along behind them: slower the heavier it
 * is, no sprint, no jump. It has no body for people to bump into, so it can
 * never push or trap the one who pulls it. Empty, it packs up again.
 *
 * The host owns the load, the rope and the resting place. While it is being
 * pulled every machine works out the same path behind the puller's pawn, so
 * no positions are sent except a check once a second.
 *
 * Numbers and the trailing itself: QRSledRules.h. Saved by CaptureAll and
 * RestoreAll (v16).
 */
UCLASS()
class QUIETRIFTENIGMA_API AQRDragSled : public AActor, public IQRInteractable
{
	GENERATED_BODY()

public:
	AQRDragSled();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "QR|Sled")
	TObjectPtr<UQRInventoryComponent> Storage;

	static bool IsSledItem(FName Id);

	// Host. Beside whoever stands nearest to Near, the rope end towards them,
	// where there is room. Null when the id is not a sled's.
	static AQRDragSled* SetDown(UWorld* World, FName Id, const FVector& Near);

	// ── The rope ──
	// What this person is pulling, on every machine.
	static AQRDragSled* DraggedBy(const AActor* Person);
	// Walking pace left for them, given what their own pack leaves (0..1).
	static float PaceFor(const AActor* Person, float PackPace);
	// F with the rope in hand. Prompted: what the prompt on screen is about,
	// null without one. A door or a stone still gets its F; on the sled, or
	// with nothing offered, the rope is let go. False = the key is still free.
	static bool HandleInteractKey(AQRCharacter* Person, const AActor* Prompted);
	void LetGo();
	// Host: an animal in harness or a porter takes the rope instead of a
	// player. False when they cannot.
	bool Hitch(AActor* To);
	bool CanDraw(const AActor* Who) const;
	AActor* GetTeam() const { return Team; }
	bool IsFree() const { return !Puller && !Team; }
	FName GetItemId() const { return ItemId; }
	float CapacityKg() const;
	// Host: out of the world with a porter nobody can see, and back.
	void SetGone(bool bNow);
	void CarryTo(const FVector& At, double YawDeg);
	// Every sled of a world.
	static TArray<AQRDragSled*> All(const UWorld* World);
	// 0..1 of what it can carry.
	float Share() const;

	// ── The panel (UQRSettlementWidget draws these, the colony relay sends the orders) ──
	enum EOrder { LoadAround = 40, Unload, PackUp };   // beside the panel's own Store and Take
	struct FRow
	{
		FString Text;
		int32 Action = 0;                 // 0 = a line to read
		UQRItemInstance* Item = nullptr;
		bool bAccent = false;
	};
	FText Title() const;
	TArray<FRow> Rows(const AQRCharacter* Player) const;
	// Host. Checks reach and stock itself and answers in a sentence.
	FString Order(AQRCharacter* Player, int32 Action, const FGuid& Stack, bool& bDone);

	// ── Save (v16) ──
	static void CaptureAll(UWorld* World, TArray<FQRSledSaveData>& Out);
	static int32 RestoreAll(UWorld* World, const TArray<FQRSledSaveData>& Saved);

	// IQRInteractable
	virtual bool CanInteract_Implementation(AQRCharacter* By) const override;
	virtual FText GetInteractPrompt_Implementation(AQRCharacter* By) const override;
	virtual void Interact_Implementation(AQRCharacter* By) override;

	virtual void Tick(float DeltaTime) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UPROPERTY(ReplicatedUsing = OnRep_ItemId)
	FName ItemId;
	UFUNCTION() void OnRep_ItemId();

	UPROPERTY(ReplicatedUsing = OnRep_Puller)
	TObjectPtr<AQRCharacter> Puller = nullptr;
	UFUNCTION() void OnRep_Puller();

	// An animal in harness or a porter on their round.
	UPROPERTY(ReplicatedUsing = OnRep_Puller)
	TObjectPtr<AActor> Team = nullptr;
	AActor* Tug() const;
	double RopeAdd() const;

	UPROPERTY(ReplicatedUsing = OnRep_Rest)
	FQRSledRest Rest;
	UFUNCTION() void OnRep_Rest();

	UFUNCTION(Server, Reliable) void Server_LetGo();
	UFUNCTION() void ShowLoad();

	// Middle of the body, level, at the height of the runners.
	UPROPERTY(VisibleAnywhere, Category = "QR|Sled")
	TObjectPtr<USceneComponent> Middle;
	// Tilted to the ground: model and load hang on it.
	UPROPERTY(VisibleAnywhere, Category = "QR|Sled")
	TObjectPtr<USceneComponent> Body;
	UPROPERTY(VisibleAnywhere, Category = "QR|Sled")
	TObjectPtr<UStaticMeshComponent> Frame;
	// What the crosshair finds. Nothing walks into it.
	UPROPERTY(VisibleAnywhere, Category = "QR|Sled")
	TObjectPtr<UBoxComponent> Touch;
	UPROPERTY(VisibleAnywhere, Category = "QR|Sled")
	TObjectPtr<UStaticMeshComponent> Rope;
	UPROPERTY(VisibleAnywhere, Category = "QR|Sled")
	TArray<TObjectPtr<UStaticMeshComponent>> Cargo;
	UPROPERTY(VisibleAnywhere, Category = "QR|Sled")
	TArray<TObjectPtr<UStaticMeshComponent>> Wheels;

private:
	static AQRDragSled* Place(UWorld* World, FName Id, const FVector& Drag, double YawDeg);
	void ApplyLook();
	void TakeRope(AQRCharacter* Person);
	bool CanHold(const AQRCharacter* Person) const;
	FVector DragPoint() const;
	void Trail(const AActor* Person, FVector& Drag, double& YawDeg, float DeltaTime);
	FVector PastWalls(const FVector& Drag, FVector Step) const;
	void Lie(const FVector& Drag, double YawDeg, float DeltaTime);
	void DrawRope();
	void FindGround();

	FString Move(UQRInventoryComponent* From, UQRInventoryComponent* To, const FGuid& Stack, bool bToPack, bool& bDone);
	FString LoadLoose(AQRCharacter* Player, bool& bDone);
	FString UnloadNearby(bool& bDone);
	FString PackUpFor(AQRCharacter* Player, bool& bDone);
	class AQRDepotActor* DepotNear() const;

	const QRSled::FKind* Kind = nullptr;
	TArray<FName> ShownLoad;
	// As drawn, eased towards what the ground asks for.
	double Height = 0.0;
	double SlopeDeg = 0.0;
	double BankDeg = 0.0;
	bool bLaid = false;
	bool bSettled = false;
	bool bOnGround = false;
	bool bPulled = false;
	int32 GroundTries = 0;
	// Line given to someone who took the rope from the far side, cm. Only shrinks.
	double Extra = 0.0;
	double NextCheckAt = 0.0;
	FTimerHandle GroundTimer;
};

/**
 * Host: turns a travois or drag sled that lands on the ground as a loose item
 * into the real thing on the next frame. Menu drop, drop key, Set down, a
 * death, a full pack and an older save all end here, so none of them needs to
 * know about sleds.
 */
UCLASS()
class QUIETRIFTENIGMA_API UQRSledDrops : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	void HandleSpawned(AActor* Thing);
	void SetDownFresh();

	TArray<TWeakObjectPtr<AQRWorldItem>> Fresh;
	FDelegateHandle SpawnedHandle;
	FTimerHandle NextFrame;
};
