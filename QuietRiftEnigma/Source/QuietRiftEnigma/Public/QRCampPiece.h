#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "QRInteractable.h"
#include "QRBuildTypes.h"
#include "QRCampPiece.generated.h"

class AQRCharacter;
class AQRNPCColonist;
class UQRItemInstance;
struct FQRCampPieceSaveData;

// What the crew itself needs in a camp, besides walls, benches and stores.
enum class EQRCampThing : uint8 { None, Cask, Catcher, Latrine, Sickbed, Table, Memorial };

/**
 * Water cask, rain catcher, latrine, sickbed, mess table and memorial. Placed
 * through build mode. UQRCampLife knows them all and lets the hours pass for
 * them; this class is the thing itself: what is in it and what F does.
 *
 * Cask and catcher: F fills the canteen in the hand, or drinks; crouch and F
 * pours the canteen in. A pouch of filter pellets in the hand cleans raw
 * water. Memorial: F holds a service for the dead. The others just stand
 * there and count. Looks are stand-ins (ART_NEEDED.md).
 */
UCLASS()
class QUIETRIFTENIGMA_API AQRCampPiece : public AActor, public IQRInteractable
{
	GENERATED_BODY()

public:
	AQRCampPiece();

	// Rows used when DT_BuildCatalog has none of that id. Costs and gates are
	// mirrored by CAMP_PIECES in qr_seed_data_tables.py.
	static const TMap<FName, FQRBuildPieceRow>& Plans();
	static EQRCampThing KindOf(FName Id);
	static bool IsCampThing(FName Id) { return KindOf(Id) != EQRCampThing::None; }
	static FString Hint(FName Id);
	static void Preview(AActor& Ghost, FName Id);
	// Its room, front side -X.
	static FBox Footprint(FName Id);

	// Call before FinishSpawning.
	void Configure(FName InPieceId) { PieceId = InPieceId; }
	EQRCampThing GetKind() const { return KindOf(PieceId); }
	FText PrettyName() const;
	// Where somebody stands to use it.
	FVector StandAt(const FVector& From) const;

	// ── Water (host) ──
	bool HoldsWater() const { return Capacity() > 0.0; }
	double Capacity() const;
	double GetClean() const { return Clean; }
	double GetRaw() const { return Raw; }
	double GetRoom() const { return FMath::Max(0.0, Capacity() - Clean - Raw); }
	// What went in, or came out.
	double Pour(double Litres, bool bBoiled);
	double Draw(double Litres, bool bBoiled);
	// Raw to clean, on the fire or with pellets.
	double MakeSafe(double Litres);

	// ── Sickbed (host): who lies in it ──
	TWeakObjectPtr<AQRNPCColonist> Patient;
	// Where the patient lies.
	FVector LieAt() const;

	// What the prompt says beside the name, written on the host.
	void SetSign(const FString& Words) { if (Sign != Words) Sign = Words; }

	FString RemovalWarning() const;
	void Capture(FQRCampPieceSaveData& Out) const;
	void Restore(const FQRCampPieceSaveData& In);

	virtual bool CanInteract_Implementation(AQRCharacter* By) const override;
	virtual FText GetInteractPrompt_Implementation(AQRCharacter* By) const override;
	virtual void Interact_Implementation(AQRCharacter* By) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UPROPERTY(ReplicatedUsing = OnRep_PieceId, BlueprintReadOnly, Category = "QR|Camp")
	FName PieceId;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	UFUNCTION() void OnRep_PieceId();

private:
	void ApplyLook();
	void NoteWater();
	void UseWater(AQRCharacter& By);

	double Clean = 0.0;
	double Raw = 0.0;
	// Whole litres, for the prompt on every machine.
	UPROPERTY(Replicated) uint8 CleanShown = 0;
	UPROPERTY(Replicated) uint8 RawShown = 0;
	UPROPERTY(Replicated) FString Sign;
	bool bLooked = false;
};
