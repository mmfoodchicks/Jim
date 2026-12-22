#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "QRInteractable.h"
#include "QRBuildTypes.h"
#include "Wildlife/QRPenRules.h"
#include "QRPenPiece.generated.h"

class AQRCharacter;
class UBoxComponent;
class UQRInventoryComponent;
class UStaticMeshComponent;
struct FQRPenSaveData;

/**
 * What animals are kept in and with: corral, stable, quarantine pen, chute
 * gate, feed trough, waterer and sanitation pit (husbandry addendum of the
 * encyclopedia). Placed through build mode. This class is the thing itself:
 * its gate, its store, its dirt. UQRPenDirector knows them all, finds out who
 * stands in which pen and lets the hours pass for them.
 *
 * Pens: F by the gate opens, shuts or mends it, crouch and F mucks out.
 * Trough: F puts fodder in from the hand or the depots in reach, crouch and F
 * takes it out. Waterer: F pours in what the vessel in the hand holds; it
 * fills by itself near a pool, slowly under open sky. The chute (animals come
 * in calmer) and the pit (half the dirt, less smell for hunters) just stand
 * there. Numbers: Wildlife/QRPenRules.h.
 */
UCLASS()
class QUIETRIFTENIGMA_API AQRPenPiece : public AActor, public IQRInteractable
{
	GENERATED_BODY()

public:
	AQRPenPiece();

	// Catalogue rows, used when DT_BuildCatalog has no row of that id. Costs
	// and gates are mirrored by PEN_PIECES in qr_seed_data_tables.py.
	static const TMap<FName, FQRBuildPieceRow>& Plans();
	static QRPen::EPiece KindOf(FName Id);
	static bool IsPenPiece(FName Id) { return KindOf(Id) != QRPen::EPiece::None; }
	static FString Hint(FName Id);
	// What it is put together from, without collision: the build ghost.
	static void Preview(AActor& Ghost, FName Id);
	static FBox Footprint(FName Id);
	// A trough that will stand well inside a new pen is not in its way.
	static bool FitsInside(FName NewPen, const FTransform& At, const AActor& Other);

	// Which piece this is. Call before FinishSpawning.
	void Configure(FName InPieceId);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, ReplicatedUsing = OnRep_PieceId, Category = "QR|Pen")
	FName PieceId;

	// The trough's fodder.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "QR|Pen")
	TObjectPtr<UQRInventoryComponent> Stock;

	QRPen::EPiece GetKind() const { return KindOf(PieceId); }
	bool IsPen() const { return QRPen::IsPen(GetKind()); }
	FText PrettyName() const;
	// "the corral".
	FString Called() const;

	// ── Where ────────────────────────────────────────────
	bool Contains(const FVector& At, double Margin = 0.0) const;
	// From its edge, 0 inside.
	double AwayFrom(const FVector& At) const;
	FVector MiddleAt() const;
	// Outside, in front of the gate.
	FVector GateAt() const;
	// Where somebody stands to work at it.
	FVector WorkAt(const FVector& From) const;

	// ── The gate ─────────────────────────────────────────
	bool IsShut() const { return !bOpen && !bBroken; }
	bool IsBroken() const { return bBroken; }
	// False when somebody stands in the gateway, or there is no gate left.
	bool SetGate(bool bNowOpen);
	void BreakGate();
	// Two planks, from this pack or the depots in reach.
	bool Mend(UQRInventoryComponent* Pack);

	// ── The pen's own state (host, UQRPenDirector) ───────
	double Filth = 0.0;        // 0 clean .. 1 foul
	double Sickening = 0.0;    // 1: one of them falls sick
	double Courting[QRPen::BeastCount] = {};
	bool Muck();               // one go with the fork; false when there is nothing to do
	void Show(int32 InHeads, int32 InPlaces, QRPen::EWorry Worst);
	int32 GetHeads() const { return Heads; }

	// ── Trough and waterer (host) ────────────────────────
	double MealsLeft() const;
	// How many of these meals there were, and how good.
	double Eat(double Meals, double& OutQuality);
	// Fodder from the depots in reach. People's food only when allowed.
	bool TopUp(bool bPeoplesFoodToo);
	double GetLitres() const { return Litres; }
	void Pour(double More);
	double Drink(double Want);

	// What was in it onto the ground (the piece is taken down).
	void Spill();
	FString RemovalWarning() const;
	void Capture(FQRPenSaveData& Out) const;
	void Restore(const FQRPenSaveData& In);

	virtual bool CanInteract_Implementation(AQRCharacter* By) const override;
	virtual FText GetInteractPrompt_Implementation(AQRCharacter* By) const override;
	virtual void Interact_Implementation(AQRCharacter* By) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	static constexpr int32 MendPlanks = 2;
	static constexpr double DepotCm = 4000.0;   // it is filled from depots this near

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UFUNCTION() void OnRep_PieceId();
	UFUNCTION() void OnRep_Gate();
	UFUNCTION() void OnRep_Fill();

	UPROPERTY(VisibleAnywhere, Category = "QR|Pen")
	TObjectPtr<USceneComponent> Anchor;

	UPROPERTY(VisibleAnywhere, Category = "QR|Pen")
	TObjectPtr<USceneComponent> Hinge;

	UPROPERTY(Transient)
	TObjectPtr<UBoxComponent> GateSolid;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> Filling;

private:
	void ApplyLook();
	void RefreshGate();
	bool NearGate(const AActor& Who) const;
	FString StateLine() const;
	void NoteFill();

	UPROPERTY(ReplicatedUsing = OnRep_Gate) bool bOpen = false;
	UPROPERTY(ReplicatedUsing = OnRep_Gate) bool bBroken = false;
	UPROPERTY(ReplicatedUsing = OnRep_Fill) uint8 Fill = 0;        // per cent
	// For the prompt on every machine.
	UPROPERTY(Replicated) uint8 Heads = 0;
	UPROPERTY(Replicated) uint8 PlacesTaken = 0;
	UPROPERTY(Replicated) uint8 Dirt = 0;                          // per cent
	UPROPERTY(Replicated) uint8 Worry = 0;

	double Litres = 0.0;
	double Eaten = 0.0;        // of the fodder unit they are at, in meals
	double MuckedAt = -10.0;
	FVector GateGround = FVector::ZeroVector;   // local
	bool bLooked = false;
};
