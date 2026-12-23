#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "QRInteractable.h"
#include "QRWashStand.generated.h"

class UBoxComponent;
struct FQRBuildPieceRow;

/**
 * A wash stand with a mirror: F opens the character creator again, to change
 * how you look (UQRCreatorWidget::OpenInWorld, on the player's own machine; the
 * server hears the answer). It holds nothing and uses nothing up.
 *
 * No design document has one: a place to change the look later was wanted, and a
 * mirror in camp says what it is for. Its look is a stand-in made of parts from
 * the wooden props pack (ART_NEEDED.md).
 */
UCLASS()
class QUIETRIFTENIGMA_API AQRWashStand : public AActor, public IQRInteractable
{
	GENERATED_BODY()

public:
	AQRWashStand();

	static FName PieceId() { return FName(TEXT("BLD_WASH_STAND")); }
	static FName TechId()  { return FName(TEXT("TN_BASIC_TOOLING")); }
	// The build catalogue's row while the build table has none of its own.
	// Mirrored by WASH_PIECES in Tools/EditorScripts/qr_seed_data_tables.py.
	static const FQRBuildPieceRow& Plan();
	static FString Hint();
	// Its room on the ground, front side -X.
	static FBox Footprint() { return FBox(FVector(-26.0, -44.0, 0.0), FVector(24.0, 44.0, 186.0)); }
	// Puts the parts on an actor: the stand itself, or the ghost.
	static void Dress(AActor* Host);

	// IQRInteractable
	virtual bool CanInteract_Implementation(AQRCharacter* By) const override;
	virtual FText GetInteractPrompt_Implementation(AQRCharacter* By) const override;
	virtual void Interact_Implementation(AQRCharacter* By) override;

protected:
	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere, Category = "QR|Camp")
	TObjectPtr<UBoxComponent> Frame;
};
