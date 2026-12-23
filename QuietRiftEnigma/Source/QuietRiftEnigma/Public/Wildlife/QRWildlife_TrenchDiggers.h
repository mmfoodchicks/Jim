#pragma once
#include "QRWildlifeBase.h"
#include "QRWildlife_TrenchDiggers.generated.h"

class AQRFramePiece;
class UParticleSystemComponent;

// PRD_TRENCH_DIGGERS — Siege-capable digger; rotating mineral tooth collars threaten base walls
// Held up by one of our walls on the way to a store or to somebody, it goes
// through it (QRPressure::DigSeconds). Not in the light of a lamp, and not
// while it is being hurt.
// Biomes: BasaltShelf, CraterFloors | Role: Coordinated Breach
// Elite: PRD_TRENCH_DIGGERS_SAPPER (QRWildlife_Elites.h)
UCLASS(BlueprintType, Blueprintable)
class QUIETRIFTENIGMA_API AQRWildlife_TrenchDiggers : public AQRWildlifeBase
{
	GENERATED_BODY()
public:
	AQRWildlife_TrenchDiggers();

	// Wall/building damage per dig cycle
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "TrenchDigger")
	float WallDamagePerCycle = 45.0f;

	// Time per dig cycle in seconds
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "TrenchDigger")
	float DigCycleSeconds = 3.0f;

	// At a wall, collars turning.
	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_Tunneling, Category = "TrenchDigger")
	bool bIsTunneling = false;

	UFUNCTION(BlueprintCallable, Category = "TrenchDigger")
	void StartDigging(AActor* TargetStructure);

	UFUNCTION(BlueprintCallable, Category = "TrenchDigger")
	void SurfaceErupt();

	// Server: there is a wall of ours between it and that, and it sets about
	// it. False = none, enough others are at it, or it has just given one up.
	bool DigTowards(AActor& Goal);

	virtual bool SpeciesThink(class AQRWildlifeAIController& Brain, float Now) override;
	virtual void OnDied_Implementation(AActor* Killer) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

private:
	UFUNCTION() void OnRep_Tunneling();
	// The first of our walls on the way there, and where on it.
	AQRFramePiece* WallTowards(const FVector& Goal, FVector& OutAt) const;
	int32 OthersAt(const AQRFramePiece& Piece) const;

	TWeakObjectPtr<AQRFramePiece> Barrier;
	TWeakObjectPtr<AActor> Beyond;     // what it wants on the other side
	FVector BarrierAt = FVector::ZeroVector;
	FVector HeldAt = FVector::ZeroVector;
	float HeldSince = 0.0f;
	float DigUntil = 0.0f;
	float NextBlow = 0.0f;
	float LeavesItUntil = 0.0f;
	UPROPERTY(Transient) TObjectPtr<UParticleSystemComponent> Dust;
};
