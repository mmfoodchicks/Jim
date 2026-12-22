#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "QREscapeRules.h"
#include "QRInteractable.h"
#include "QREscapeCraft.generated.h"

class UBoxComponent;
class UPointLightComponent;
class UStaticMeshComponent;
struct FQRBuildableSaveData;
struct FQRBuildPieceRow;

/**
 * The escape craft, a build piece of its own kind (MQ_025).
 *
 * Building it puts an empty frame in the yard. The three ship parts are then
 * fitted with F, one after another: the part is taken from the player's pack,
 * a depot in reach, a sled or the ground beside the craft, and the player
 * stays with it while it is bolted in. What is done stays done when the work
 * is broken off. With the first part in, the craft cannot be taken apart any
 * more. Finished, it opens the Escape ending at the council.
 *
 * Host decides everything; guests see the replicated stage. Saved with the
 * other build pieces (UQRBuildModeComponent::CapturePieceState). Rules and
 * numbers: QREscapeRules.h. Its look is a stand-in made of parts from other
 * packs (ART_NEEDED.md).
 */
UCLASS()
class QUIETRIFTENIGMA_API AQREscapeCraft : public AActor, public IQRInteractable
{
	GENERATED_BODY()

public:
	AQREscapeCraft();

	static FName PieceId() { return FName(TEXT("BLD_ESCAPE_CRAFT")); }
	static FName TechId()  { return FName(TEXT("TN_FLIGHT_T3")); }
	// The build catalogue's row while the build table has none of its own.
	// Mirrored by CRAFT_PIECES in Tools/EditorScripts/qr_seed_data_tables.py.
	static const FQRBuildPieceRow& Plan();
	static FString Hint();
	// The empty frame, for the ghost that shows where it will stand.
	static void Dress(AActor* Host);

	// ── For the camps and the story (host) ───────────────────────
	// Is there something in the colony raiders come for (QREscape::DrawsRaids)?
	// Looks at most once every few seconds, so anybody may ask.
	static bool DrawsRaids(const UObject* WorldContext);
	// Somebody alive is near a finished craft.
	static bool Watched(const UObject* WorldContext);

	QREscape::State Stage() const;
	bool IsFinished() const { return QREscape::Finished(Stage()); }
	// Ship parts used up in it, the one being bolted in included.
	int32 PartsIn() const { return QREscape::InFrame(Stage()); }

	// Why it may not be taken apart. Empty: it may, half the material comes back.
	FString RemovalBlocker() const;

	void Capture(FQRBuildableSaveData& Out) const;
	void Restore(const FQRBuildableSaveData& In);

	// IQRInteractable
	virtual bool CanInteract_Implementation(AQRCharacter* By) const override;
	virtual FText GetInteractPrompt_Implementation(AQRCharacter* By) const override;
	virtual void Interact_Implementation(AQRCharacter* By) override;

	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	virtual void BeginPlay() override;

	UFUNCTION() void OnRep_Stage();

	UPROPERTY(VisibleAnywhere, Category = "QR|Escape")
	TObjectPtr<UBoxComponent> Shell;

	// Lit once the craft is finished.
	UPROPERTY(VisibleAnywhere, Category = "QR|Escape")
	TObjectPtr<UPointLightComponent> ReadyLamp;

	// What the look is put together from.
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> Pieces;

private:
	void Show();
	void Tell();      // Job into the replicated fields, and the look
	void StopWork();

	QREscape::State Job;            // host only
	TWeakObjectPtr<AQRCharacter> Worker;
	FVector WorkFrom = FVector::ZeroVector;
	int32 Shown = -1;               // the stage the look was made for
	bool bStanding = false;         // in the world: a guest hears of the stage before that

	UPROPERTY(ReplicatedUsing = OnRep_Stage)
	uint8 FittedBits = 0;
	UPROPERTY(ReplicatedUsing = OnRep_Stage)
	uint8 HangingPart = 0;          // QREscape::State::Now
	UPROPERTY(Replicated)
	uint8 WorkPercent = 0;
	UPROPERTY(Replicated)
	bool bWorking = false;
};
