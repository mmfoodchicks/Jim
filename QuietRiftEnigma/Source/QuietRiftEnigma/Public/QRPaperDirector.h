#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Subsystems/WorldSubsystem.h"
#include "QRInteractable.h"
#include "QRPaperDirector.generated.h"

class UPointLightComponent;
class USphereComponent;
class UStaticMeshComponent;

/**
 * A note, a log or an order somebody left behind. F reads it: it goes into
 * the journal, for everybody, and the journal opens on it. What it says is a
 * row of QRPaperRules.h. Laid out by UQRPaperDirector, never saved itself.
 */
UCLASS()
class QUIETRIFTENIGMA_API AQRPaper : public AActor, public IQRInteractable
{
	GENERATED_BODY()

public:
	AQRPaper();

	// Host, before FinishSpawning.
	void Setup(int32 InRow, const FString& InWhere) { RowPlusOne = uint8(InRow + 1); Where = InWhere; }
	int32 GetRow() const { return int32(RowPlusOne) - 1; }

	// IQRInteractable
	virtual bool CanInteract_Implementation(AQRCharacter* By) const override;
	virtual FText GetInteractPrompt_Implementation(AQRCharacter* By) const override;
	virtual void Interact_Implementation(AQRCharacter* By) override;

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	virtual void BeginPlay() override;

private:
	UPROPERTY(VisibleAnywhere, Category = "QR|Paper")
	TObjectPtr<USphereComponent> Reach;       // small things are easy to aim at
	UPROPERTY(VisibleAnywhere, Category = "QR|Paper")
	TObjectPtr<UStaticMeshComponent> Sheet;
	UPROPERTY(VisibleAnywhere, Category = "QR|Paper")
	TObjectPtr<UPointLightComponent> Glint;   // and easy to miss

	UPROPERTY(Replicated)
	uint8 RowPlusOne = 0;
	FString Where;   // host: "at the Tallfall Avionics Mast"
};

/**
 * Lays the papers out in the world and keeps the ones that were read.
 *
 * Each row of QRPaperRules.h belongs to a kind of place: one certain wreck,
 * any wreck, a cave, a post of the capital, a Remnant site. The places are
 * the same after every load, so where a paper lies need not be saved; what
 * was read is an entry of the host's journal, which is. Guests read the list
 * off the colony board and the words out of the table.
 */
UCLASS()
class QUIETRIFTENIGMA_API UQRPaperDirector : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	static const FName Section;   // the journal's category, "Notes"

	static UQRPaperDirector* Get(const UObject* WorldContext);

	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;

	// Host: somebody has read this one.
	void Read(AQRPaper& Paper, AQRCharacter& By, const FString& Where);
	bool WasRead(int32 Row) const;
	// For the cheat: where each paper is, and whether it was read.
	FString Report();
	bool PlaceOf(int32 Row, FVector& Out) const;

private:
	struct FSpot
	{
		FVector Middle = FVector::ZeroVector;
		double FromCm = 0.0, ToCm = 0.0;     // how far from the middle it may lie
		FString Name;
		TWeakObjectPtr<AActor> Host;         // no paper on top of it
		TWeakObjectPtr<AQRPaper> Lying;
		bool bKnown = false;
		int32 Misses = 0;
	};
	TArray<FSpot> Spots;      // one for each row of the table
	FTimerHandle Beat;
	int32 Beats = 0;

	void Look();
	void Survey();
	bool Lay(int32 Row);
	void TellBoard();
};
