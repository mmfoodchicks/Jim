#pragma once
#include "QRHarvestableBase.h"
#include "QRFlora_MawcapBloom.generated.h"

class AQRCharacter;
class UParticleSystemComponent;

// PLT_MAWCAP_BLOOM: a thick stalk with a mouth. Cut it, or tread close to it
// standing up, and it coughs a cloud of spores that hangs for a while
// (contamination: a respirator helps, a suit as well, leaving is free).
// Biomes: WetBasins, ShadowFens.
UCLASS(BlueprintType, Blueprintable)
class QUIETRIFTENIGMA_API AQRFlora_MawcapBloom : public AQRHarvestableBase
{
	GENERATED_BODY()
public:
	AQRFlora_MawcapBloom();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "MawcapBloom")
	float SporeBurstRadius = 350.0f;

	// Contamination in the cloud; 1 = a locked wreck room.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "MawcapBloom", meta = (ClampMin = "0", ClampMax = "1"))
	float SporeStrength = 0.6f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "MawcapBloom")
	float SporeCloudDuration = 12.0f;

	// Boots this close set it off, unless you go past crouched.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "MawcapBloom")
	float TreadRadiusCm = 160.0f;

	// False: crouching past it does not help.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "MawcapBloom")
	bool bCrouchHelps = true;

	// Told to whoever set it off.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "MawcapBloom")
	FText TreadLine;

	// Server: cough now, whatever set it off.
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "MawcapBloom")
	void TriggerSporeBurst();

	virtual void OnHarvest_Implementation(AActor* Harvester) override;
	virtual void Tick(float DeltaTime) override;

protected:
	// Server, twice a second, for each player near enough to matter.
	virtual void Near(AQRCharacter& Person, double GapCm, double Now);
	// Every machine with a screen, for the nearest camera.
	virtual void Show(double GapCm) {}

	UFUNCTION(NetMulticast, Unreliable)
	void Multicast_Cough();

	bool bCloudHangs = false;

private:
	double CloudUntil = 0.0;
	double NextCoughAt = 0.0;
};

// PLT_MAWCAP_BLOOM_PRIME: deep in the map, never without its fog. Beds near
// one suffer from it as well (AQRFarmPlotActor::RecomputeSporeLoad).
UCLASS(BlueprintType, Blueprintable)
class QUIETRIFTENIGMA_API AQRFlora_MawcapBloomPrime : public AQRFlora_MawcapBloom
{
	GENERATED_BODY()
public:
	AQRFlora_MawcapBloomPrime();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "MawcapBloom")
	float FogRadius = 650.0f;

	virtual void BeginPlay() override;

protected:
	virtual void Near(AQRCharacter& Person, double GapCm, double Now) override;
	virtual void Show(double GapCm) override;

private:
	UPROPERTY(Transient)
	TObjectPtr<UParticleSystemComponent> Fog;
	double NextWordAt = 0.0;
};
