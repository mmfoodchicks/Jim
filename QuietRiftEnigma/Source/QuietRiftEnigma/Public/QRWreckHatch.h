#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "QRInteractable.h"
#include "QRWreckHatch.generated.h"

class UBoxComponent;
class UParticleSystemComponent;
class UPointLightComponent;
class USceneComponent;
namespace QRWreck { struct FRoom; struct FStep; }

/**
 * A locked room of a wreck (QRWreckRules.h): a door in the hull that has to be
 * pried, cut, powered or climbed to, and is cleared out once.
 *
 * F starts the work, F again stops it. It goes on by itself from one lock to
 * the next while the player stays close, unhurt and has the tool; a stop
 * keeps the progress of the lock in hand. Where bad air, contamination, cold
 * or radiation waits behind the door the work pauses once it is open, because
 * what follows costs something: the danger hangs in front of the opening
 * until the room has been cleared out.
 *
 * What was done is kept in UQRLootedRegistry under ids made from the wreck and
 * the room, so saves hold it without a field of their own.
 *
 * The actor stands on the ground in front of the wall, +X points outwards.
 */
UCLASS()
class QUIETRIFTENIGMA_API AQRWreckHatch : public AActor, public IQRInteractable
{
	GENERATED_BODY()

public:
	AQRWreckHatch();

	// Server, before FinishSpawning: an index into QRWreck::Rooms, and whose.
	void Setup(int32 InRoom, const FGuid& SiteId);

	// Takes the state from the registry: after a load the list comes later
	// than the wreck.
	void ReadRecord();

	int32 GetRoom() const { return int32(RoomPlusOne) - 1; }
	bool IsCleared() const;

	// The body, cm. A room that is climbed to hangs this much higher.
	static constexpr double HalfWide = 52.0;
	static constexpr double HalfDeep = 22.0;
	static constexpr double High = 205.0;
	static constexpr double RaisedCm = 230.0;

	// IQRInteractable
	virtual bool CanInteract_Implementation(AQRCharacter* By) const override;
	virtual FText GetInteractPrompt_Implementation(AQRCharacter* By) const override;
	virtual void Interact_Implementation(AQRCharacter* By) override;

	virtual void Tick(float DeltaTime) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere, Category = "QR|Wreck")
	TObjectPtr<UBoxComponent> Body;

private:
	const QRWreck::FRoom* Room() const;
	const QRWreck::FStep& Step() const;    // the one in hand
	double BaseCm() const;                 // bottom of the body above the ground
	FVector Opening() const;
	bool IsDangerous() const;              // open, not cleared out yet, and it matters
	FString DangerWords() const;
	FString Missing(const AQRCharacter* By) const;   // "a cutting torch", or nothing
	FGuid StepId(int32 Index) const;

	// Server
	void Begin(AQRCharacter* By);
	void Stop();
	void Work(float DeltaTime);
	void Finish();
	void SpillLoot();
	void SpreadDanger();

	// Every machine
	void BuildLook();
	void ShowState();
	void PlayWork(float DeltaTime);

	UFUNCTION()
	void OnRep_Room();
	UFUNCTION()
	void OnRep_State();

	UPROPERTY(ReplicatedUsing = OnRep_Room)
	uint8 RoomPlusOne = 0;
	UPROPERTY(ReplicatedUsing = OnRep_State)
	uint8 StepsDone = 0;
	UPROPERTY(Replicated)
	uint8 Percent = 0;
	UPROPERTY(ReplicatedUsing = OnRep_State)
	TObjectPtr<AQRCharacter> Worker;
	// Still hanging in front of a room that has been cleared out.
	UPROPERTY(ReplicatedUsing = OnRep_State)
	bool bLingers = false;

	FGuid Site;
	float Done = 0.0f;             // seconds into the step in hand
	FVector StoodAt = FVector::ZeroVector;
	float HealthThen = 0.0f;
	double LingersUntil = 0.0;
	float DangerBeat = 0.0f, NoiseBeat = 0.0f, SoundBeat = 0.0f;
	float SwungDeg = 0.0f;
	bool bLookBuilt = false;

	UPROPERTY(Transient)
	TObjectPtr<USceneComponent> Hinge;
	UPROPERTY(Transient)
	TObjectPtr<UPointLightComponent> Lamp;
	UPROPERTY(Transient)
	TObjectPtr<UParticleSystemComponent> Mist;
	UPROPERTY(Transient)
	TObjectPtr<UParticleSystemComponent> Sparks;
};
