#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "QRCarcassSite.generated.h"

class AQRWorldItem;
class AQRCarcassBody;
class UInstancedStaticMeshComponent;
class USphereComponent;
class UStaticMeshComponent;
struct FQRCarcassSaveData;

// Created only on death. The owner is the visible, studyable animal.
// Each site observes the actual loot actors, never the player's inventory.
UCLASS()
class QUIETRIFTENIGMA_API AQRCarcassSite : public AActor
{
	GENERATED_BODY()
public:
	AQRCarcassSite();
	static AQRCarcassSite* Start(AActor* Body,FName Species,AActor* Killer);
	static AQRCarcassSite* ForBody(const AActor* Body);
	static AQRCarcassSite* FindFood(UWorld* World,const FVector& From,bool bPredator);
	// Bodies with something left to cut off. The handful that falls out of a
	// small animal is saved with everything else on the ground.
	static void CaptureAll(UWorld* World,TArray<FQRCarcassSaveData>& Out);
	static int32 RestoreAll(UWorld* World,const TArray<FQRCarcassSaveData>& In);
	void Track(AQRWorldItem* Drop);
	// The meat still on the body counts as food here, spoils by stage and
	// can be eaten by scavengers, like loose portions.
	void Attach(AQRCarcassBody* Body);
	// Worked down to nothing: the remains go soon.
	void Stripped();
	bool Feed();
	bool HasFood() const;
	int32 MeatLeft() const { return Meat; }
	FString Readout() const;
	FString Evidence() const;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
private:
	struct FPortions
	{
		TWeakObjectPtr<AQRWorldItem> Item;
		int32 Initial;
	};
	TArray<FPortions> Portions;
	TWeakObjectPtr<AQRCarcassBody> Cuts;
	FName SpeciesId;
	double BornAt = 0;
	double Lifetime = 400;
	int32 Herd = 0;
	int32 TintStage = 0;
	int32 LastSurvey = -5;
	double NextCall = 0;
	void WeatherBody();
	bool bCalledFlock = false;
	bool bCheckedBeetles = false;
	float NextMeal = 0;
	FTimerHandle PulseTimer, CrawlTimer;
	void Pulse();
	void Crawl();
	void UpdateMeat();
	void Survey();
	void CallFlock();
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Beetles;
	UPROPERTY(Replicated) int32 Age = 0;
	UPROPERTY(Replicated) int32 Meat = 0;
	UPROPERTY(Replicated) int32 Bodies = 1;
	UPROPERTY(Replicated) int32 SameSpecies = 1;
	UPROPERTY(Replicated) int32 HerdLosses = 1;
	UPROPERTY(Replicated) FString Cause;
	UPROPERTY(Replicated) int32 SimilarDeaths = 1;
};

// One targetable glider or floating colony per feeding area. Its remains
// can feed ground animals but never call another flight.
UCLASS()
class QUIETRIFTENIGMA_API AQRScavengerFlight : public AActor
{
	GENERATED_BODY()
public:
	AQRScavengerFlight();
	void Arrive(bool bFlock);
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual float TakeDamage(float DamageAmount,const FDamageEvent& DamageEvent,
		AController* EventInstigator,AActor* DamageCauser) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	FName Species() const;
	FText Label() const;
	bool IsDown() const { return bDown; }
private:
	UPROPERTY() TObjectPtr<USphereComponent> Silhouette;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Visual;
	UPROPERTY(ReplicatedUsing=OnRep_Form) bool bChoir = false;
	UPROPERTY(ReplicatedUsing=OnRep_Form) bool bDown = false;
	UFUNCTION() void OnRep_Form();
	float FlightTime = 0;
	float NextDive = 22;
	float NextSafetyCheck = 0;
	float FlyAway = 0;
	float FallSpeed = 0;
	TWeakObjectPtr<AActor> DownedBy;
};
