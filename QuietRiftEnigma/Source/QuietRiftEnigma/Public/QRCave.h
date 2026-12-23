#pragma once

#include "CoreMinimal.h"
#include "QRCaveEntrance.h"
#include "QRHarvestableBase.h"
#include "QRInteractable.h"
#include "QRMineralNode.h"
#include "QRCave.generated.h"

class AQRCave;
class AQRCharacter;
class AQRWildlifeBase;
class UBoxComponent;
class UParticleSystemComponent;
class UProceduralMeshComponent;
class USkyLightComponent;
class UStaticMeshComponent;
struct FQRCaveSaveData;
namespace QRCave { struct FPlan; struct FPoint; class FSkin; }

/**
 * A place for a timber frame in a cave (QRCaveRules.h). Two sawn-off posts
 * and a fallen beam until somebody puts it up again; it holds the roof of its
 * room, and whoever stands by it when the roof comes down is spared.
 */
UCLASS()
class QUIETRIFTENIGMA_API AQRCaveFrame : public AActor, public IQRInteractable
{
	GENERATED_BODY()

public:
	AQRCaveFrame();

	void Setup(AQRCave* InCave, int32 InIndex, double InHighCm, bool bUp);
	void SetUp(bool bUp);
	bool IsUp() const { return bStands; }

	// "2 logs, 1 Binding Rope", and what of it By has not got.
	static constexpr int32 LogsNeeded = 2;
	static constexpr int32 RopeNeeded = 1;

	virtual bool CanInteract_Implementation(AQRCharacter* By) const override;
	virtual FText GetInteractPrompt_Implementation(AQRCharacter* By) const override;
	virtual void Interact_Implementation(AQRCharacter* By) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	virtual void BeginPlay() override;

private:
	UFUNCTION()
	void Show();

	UPROPERTY()
	TObjectPtr<UBoxComponent> Stubs;             // what one looks at while it is down
	UPROPERTY()
	TArray<TObjectPtr<UBoxComponent>> Posts;     // what one bumps into while it stands
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> Timber;

	UPROPERTY(Replicated)
	TObjectPtr<AQRCave> Cave;
	UPROPERTY(Replicated)
	uint8 Index = 0;
	UPROPERTY(ReplicatedUsing = Show)
	bool bStands = false;
	UPROPERTY(ReplicatedUsing = Show)
	float HighCm = 0.0f;
};

/**
 * A roof that came down, lying in the way out of its room. Dug away like any
 * rock: by hand a little at a time, with a pick much faster.
 */
UCLASS()
class QUIETRIFTENIGMA_API AQRCaveRubble : public AQRHarvestableBase
{
	GENERATED_BODY()

public:
	AQRCaveRubble();

	void Setup(AQRCave* InCave, int32 InRoom, double InHalfCm, double InHighCm);
	int32 GetRoom() const { return Room; }

	static constexpr int32 Charges = 12;

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	virtual void BeginPlay() override;
	virtual FText GetInteractVerb() const override;
	virtual void OnDepleted_Implementation() override;

private:
	UFUNCTION()
	void Heap();

	UPROPERTY()
	TObjectPtr<UBoxComponent> Plug;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> Stones;

	UPROPERTY(Transient)
	TObjectPtr<AQRCave> Cave;
	UPROPERTY(Replicated)
	uint8 Room = 0;
	UPROPERTY(ReplicatedUsing = Heap)
	FVector2f Gap = FVector2f::ZeroVector;       // half as wide as the way, and as high
};

/**
 * A cave one can walk into: hollow rock on levelled ground, built from one
 * number (QRCaveRules.h) by every machine for itself as somebody comes near.
 *
 * Inside it is dark, the last pocket of a deep one has foul air, there is ore
 * the open country has little of, and every blow of a pick loosens the roof
 * of the room it falls in. The roof says so before it comes down. Frames of
 * timber hold it. Something may live at the far end.
 *
 * The actor stands on the ground before the mouth, so that everything that
 * sends people "to the cave" sends them to the door; the rock lies behind it,
 * towards +X. Worlds made before version 5 keep the old marker mouths.
 */
UCLASS()
class QUIETRIFTENIGMA_API AQRCave : public AQRCaveEntrance
{
	GENERATED_BODY()

public:
	AQRCave();

	// The N-th cave of the world. Middle: the levelled ground its rock stands on.
	static AQRCave* Raise(UWorld* World, int32 InIndex, int32 WorldSeed, const FVector& Middle, double YawDeg, FName Biome);

	static void All(const UWorld* World, TArray<AQRCave*>& Out);
	// The cave whose rock stands over or around a point. Null: none.
	static AQRCave* At(const UWorld* World, const FVector& Where);
	// Ground that belongs to a cave: nothing else grows or is put there.
	static bool Covers(const UWorld* World, const FVector& Where);
	// Somebody is about to stand here: what is not built yet is built now.
	static void MakeSure(const UWorld* World, const FVector& Where);

	FName SiteId() const { return FName(*FString::Printf(TEXT("Cave_%02d"), int32(Index))); }
	int32 GetIndex() const { return Index; }
	int32 RoomCount() const;

	// Which room a point lies in. -1: outside.
	int32 RoomOf(const FVector& Where) const;
	// 0 under the sky, 1 where no daylight comes.
	double DarkAt(const FVector& Where) const;

	struct FOre { FVector Where; double Yaw = 0.0; EQRNodeKind Kind = EQRNodeKind::Stone; int32 Nth = 0; bool bLichen = false; };
	void ListOre(TArray<FOre>& Out) const;
	void ListGrowth(TArray<FOre>& Out) const;   // mold, and lichen in cold country
	// This node stands in here: its blows loosen the roof.
	void Mind(AQRHarvestableBase* Node);

	// How far a room is from coming down (0..100), its frames that stand, and all
	// there is room for.
	double StrainOf(int32 Room) const;   // what it is by now, also while nobody is near
	int32 FramesUp(int32 Room) const;
	int32 FramesWanted(int32 Room) const;
	bool IsBlocked(int32 Room) const { return (Blocked >> Room & 1) != 0; }

	// Authority. From the frames and the rubble.
	void FramePutUp(int32 Frame, AQRCharacter* By);
	void DugOut(int32 Room);
	// Brings a room down at once (also for the cheat).
	void BringDown(int32 Room);

	void Capture(FQRCaveSaveData& Out) const;
	void Restore(const FQRCaveSaveData& In);

	virtual void Tick(float DeltaTime) override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	virtual void BeginPlay() override;

private:
	// The rock itself.
	bool MakePlan();
	void BuildSkin(double Seconds);              // 0: all of it now
	void DressSkin();
	QRCave::FPoint ToRock(const FVector& Where) const;
	FVector ToWorld(const QRCave::FPoint& P) const;
	double NearestPlayerCm() const;
	void ShowDark(float DeltaTime);

	// The host's side, a few times a second while somebody is near.
	void Live(float DeltaTime);
	void Furnish();
	void PutRubble(int32 Room, int32 ChargesLeft);
	void LeaveCache();
	void MindLurker();
	void ComeDown(int32 Room);
	UFUNCTION()
	void OnDug(AQRHarvestableBase* Node, TArray<FQRHarvestYield> Yields);

	// 1 it creaks, 2 stones come loose, 3 it is coming down, 4 it is down.
	UFUNCTION(NetMulticast, Reliable)
	void Multicast_Roof(uint8 Room, uint8 What);
	bool ShutsIn(int32 Where, int32 Fallen) const;
	void DropStones(int32 Room, int32 Count, double Seconds);
	void MoveStones(float DeltaTime);

	UPROPERTY(VisibleAnywhere, Category = "QR|Cave")
	TObjectPtr<UProceduralMeshComponent> Rock;

	UPROPERTY(ReplicatedUsing = OnRep_Shape)
	int32 Seed = 0;
	UPROPERTY(ReplicatedUsing = OnRep_Shape)
	uint8 Index = 0;
	UPROPERTY(Replicated)
	FName Biome;
	UFUNCTION()
	void OnRep_Shape() { MakePlan(); }

	TSharedPtr<QRCave::FPlan> Plan;
	TSharedPtr<QRCave::FSkin> Skin;
	bool bBuilt = false;
	FVector Shift = FVector::ZeroVector;         // of the rock's middle from the actor

	// Kept by the host and saved.
	TArray<double> Strain;                       // by room
	uint8 Blocked = 0;                           // one bit per room
	uint8 Standing = 0;                          // one bit per frame
	TArray<uint8> LeftToDig;                     // by room, the rubble's charges
	double QuietUntil = 0.0;                     // game hours: nothing lives here till then
	double LastHours = -1.0;

	int32 FallRoom = -1;
	double FallAt = 0.0;
	float Beat = 0.0f, LookBeat = 0.0f;
	double NearCm = 1.0e12;                      // the closest player to the middle of the rock
	bool bFurnished = false;
	UPROPERTY(Transient)
	TArray<TObjectPtr<AQRCaveFrame>> Frames;
	UPROPERTY(Transient)
	TArray<TObjectPtr<AQRCaveRubble>> Rubble;    // by room, null where none lies
	UPROPERTY(Transient)
	TObjectPtr<AQRWildlifeBase> Lurker;

	// On every machine, for the eye only.
	struct FStone { double Wait = 0.0, From = 0.0, To = 0.0, Fall = 0.0, Lies = 0.0; };
	TArray<FStone> Fall;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> FallShapes;
	TWeakObjectPtr<USkyLightComponent> Sky;
	double Dim = 0.0;
};
