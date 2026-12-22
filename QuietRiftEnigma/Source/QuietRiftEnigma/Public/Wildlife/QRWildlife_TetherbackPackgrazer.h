#pragma once
#include "QRWildlifeBase.h"
#include "QRWildlife_TetherbackPackgrazer.generated.h"

class AQRCharacter;
class AQRDepotActor;
class UQRInventoryComponent;
class UQRMountHusbandryComponent;
namespace QRFaunaTraits { enum class EPackAct; }

// ANI_TETHERBACK_PACKGRAZER: long calm grazer with anchor ridges on its back.
// Biomes: BasaltShelf, CraterFloors. One to three.
// Habit: the pack animal. Tamed like a mount but never ridden: F takes its
// lead and it follows, crouch and F loads it. It carries 180 kg (bible) and
// unloads into a depot it stands beside.
UCLASS(BlueprintType, Blueprintable)
class QUIETRIFTENIGMA_API AQRWildlife_TetherbackPackgrazer : public AQRWildlifeBase
{
	GENERATED_BODY()
public:
	AQRWildlife_TetherbackPackgrazer();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "TetherbackPackgrazer")
	TObjectPtr<UQRMountHusbandryComponent> Husbandry;

	// What it carries. Saved with the mount record.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "TetherbackPackgrazer")
	TObjectPtr<UQRInventoryComponent> Packs;

	// Who holds its lead. Not saved: after a load it waits where it stood.
	UPROPERTY(BlueprintReadOnly, Replicated, Category = "TetherbackPackgrazer")
	TObjectPtr<AQRCharacter> Leader = nullptr;

	virtual void PostInitializeComponents() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual bool SpeciesThink(AQRWildlifeAIController& Brain, float Now) override;
	virtual void OnThreatDetected_Implementation(AActor* Threat) override;
	virtual void OnDied_Implementation(AActor* Killer) override;
	virtual FText GetInteractPrompt_Implementation(AQRCharacter* By) const override;
	virtual void Interact_Implementation(AQRCharacter* By) override;

private:
	float CargoKg() const;
	FString Called() const;
	// What crouch and F would do now. Reads replicated state only, so a
	// guest's prompt is right.
	QRFaunaTraits::EPackAct NextAct(const AQRCharacter& By, AQRDepotActor*& Depot) const;
	void WorkPack(AQRCharacter& By);
	void SpillCargo();
};
