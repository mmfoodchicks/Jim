#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "QRInteractable.h"
#include "QRCartographyBoard.generated.h"

class UBoxComponent;
struct FQRBuildPieceRow;

/**
 * The cartography board: a pinned sheet everybody in camp adds to.
 *
 * F joins the player's own sheet with it, both ways, and opens the map in
 * board view (scouts, report cards, marks). Scouts only go out while a
 * board stands, and what they saw goes on it by hand, card by card.
 *
 * It keeps nothing itself: the sheet lives in UQRMapDirector, so a second
 * board shows the same map and taking one down loses nothing.
 *
 * Its look is a stand-in made of parts from the wooden props pack
 * (ART_NEEDED.md).
 */
UCLASS()
class QUIETRIFTENIGMA_API AQRCartographyBoard : public AActor, public IQRInteractable
{
	GENERATED_BODY()

public:
	AQRCartographyBoard();

	static FName PieceId() { return FName(TEXT("PLACE_CARTOGRAPHY_BOARD")); }
	static FName TechId()  { return FName(TEXT("TN_CARTOGRAPHY_T1")); }
	// The build catalogue's row while the build table has none of its own.
	// Mirrored by BOARD_PIECES in Tools/EditorScripts/qr_seed_data_tables.py.
	static const FQRBuildPieceRow& Plan();
	static FString Hint();
	// Puts the board's parts on an actor: the board itself, or the ghost
	// that shows where it will stand.
	static void Dress(AActor* Host);

	// IQRInteractable
	virtual bool CanInteract_Implementation(AQRCharacter* By) const override;
	virtual FText GetInteractPrompt_Implementation(AQRCharacter* By) const override;
	virtual void Interact_Implementation(AQRCharacter* By) override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UPROPERTY(VisibleAnywhere, Category = "QR|Map")
	TObjectPtr<UBoxComponent> Frame;
};
