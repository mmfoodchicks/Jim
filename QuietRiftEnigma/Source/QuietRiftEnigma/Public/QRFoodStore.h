#pragma once

#include "CoreMinimal.h"
#include "QRBuildTypes.h"
#include "QRDepotActor.h"
#include "QRFoodStoreRules.h"
#include "QRInteractable.h"
#include "QRFoodStore.generated.h"

class AQRPowerPiece;
class UBoxComponent;
class UQRItemInstance;
class UStaticMeshComponent;

/**
 * The stores that keep food from going off: a drying rack, a sealed crate and
 * a cold store. One class for the three, told apart by the build piece id; the
 * numbers are in QRFoodStoreRules.h.
 *
 * Each is a small depot for food only. Crate and cold store are filled by the
 * porters and serve the cookfire like any pantry. The rack is filled and
 * emptied by hand: what hangs there is work, not stock, and no porter or cook
 * touches it. Everything is decided on the server; a guest gets the finished
 * line for the prompt.
 *
 * Their looks are stand-ins from other packs (ART_NEEDED.md).
 */
UCLASS()
class QUIETRIFTENIGMA_API AQRFoodStore : public AQRDepotActor, public IQRInteractable
{
	GENERATED_BODY()

public:
	AQRFoodStore();

	// The build catalogue's rows while the build table has none of its own.
	// Mirrored by FOOD_PIECES in Tools/EditorScripts/qr_seed_data_tables.py.
	static const TMap<FName, FQRBuildPieceRow>& Plans();
	static bool IsFoodPiece(FName Id);
	static FString Hint(FName Id);
	// The room a piece takes up, for the placement check.
	static FBox Footprint(FName Id);
	// Puts the parts on an actor: the store itself, or the ghost that shows
	// where it will stand.
	static void Dress(AActor* Host, FName Id);

	// Server, before it begins play: which of the three it is.
	void Configure(FName InPieceId);
	QRStore::EKind GetStoreKind() const { return Def ? Def->Kind : QRStore::EKind::None; }

	// Seed put by. It is not in the list of stores, so nobody of the crew eats,
	// cooks, sorts or steals it: only players open it.
	bool IsVault() const { return GetStoreKind() == QRStore::EKind::Vault; }
	// Adds what a vault holds of each crop. Nothing for any other store.
	void CountSeed(TMap<FName, int32>& Crops) const;

	// Raw food on a rack that is still drying. Nobody serves or cooks it.
	bool IsHanging(const UQRItemInstance* Item) const;
	// Host. So many pieces of this stack somebody of the camp would hang on this
	// rack now, OtherFood being what else there is to eat (QRStore::HangsUp).
	int32 WouldHang(const UQRItemInstance* Item, float StoreSpoil, int32 OtherFood, int32 Heads) const;
	// "Boar Meat 4: dry in about 9 h."
	FText GetStateLine() const { return FText::FromString(State); }
	// Why something does not belong in here.
	FString TakesWhat() const;

	// Cold store: the power piece it is plugged into, and what it asks for.
	AQRPowerPiece* GetPlug() const;
	float GetLoadKW() const;
	bool HasPower() const;

	// Host: hours that are slept through, a piece at a time, the middle of it
	// at GameHour (UQRPowerGridSubsystem::PassHours). The cold, the drying and
	// how fast the food in here ages follow the power, fire and weather of each.
	void PassHours(double GameHour, float Hours, EQRWeatherEvent Event, float Strength);

	void CaptureState(TMap<FName, float>& OutDrying, float& OutCold) const;
	void RestoreState(const TMap<FName, float>& InDrying, float InCold);

	// IQRInteractable. F opens the depot panel (AQRCharacter::TryInteract).
	virtual bool CanInteract_Implementation(AQRCharacter* By) const override;
	virtual FText GetInteractPrompt_Implementation(AQRCharacter* By) const override;
	virtual void Interact_Implementation(AQRCharacter* By) override {}

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	UPROPERTY(VisibleAnywhere, Category = "QR|Food")
	TObjectPtr<UBoxComponent> Body;

	UPROPERTY(ReplicatedUsing = OnRep_PieceId)
	FName PieceId;
	UPROPERTY(Replicated)
	FString State;
	// How many strips hang on the rack, for everybody to see.
	UPROPERTY(ReplicatedUsing = OnRep_Strips)
	uint8 Strips = 0;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> StripParts;

	const QRStore::FStore* Def = nullptr;
	bool bShaped = false;

	// Everything of one food hangs as one batch. Count -1: just loaded.
	struct FBatch
	{
		float Hours = 0.0f;
		int32 Count = 0;
	};
	TMap<FName, FBatch> Batches;
	float  Cold = 0.0f;           // hours it stays cold without power
	bool   bPowered = false;
	double LastHours = -1.0;      // game hours at the last step
	// What the hours slept through added up to; the next step takes it over.
	float  SleptDry = 0.0f;       // hours of drying
	float  SleptHours = 0.0f;
	float  SleptAge = 0.0f;       // the same hours, as food ages in here
	FTimerHandle StepTimer;

	UFUNCTION() void OnRep_PieceId();
	UFUNCTION() void OnRep_Strips();

	void ReadPlan();              // capacity, name, what goes in
	void Shape();                 // body and looks
	void Step();
	// What the weather does to a rack here.
	struct FAir
	{
		float Wet = 0.0f;
		float Heat = 0.0f;
	};
	FAir AirNow(uint8 Sky, float Strength) const;
	FString StepRack(double From, double Now);
	FString StepCold(float Passed);
	FString StepVault();
	bool FireNear() const;
	int32 Finish(FName Food, const QRStore::FDrying& Drying, int32 Count);
};
