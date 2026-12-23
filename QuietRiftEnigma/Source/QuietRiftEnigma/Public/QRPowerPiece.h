#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Subsystems/WorldSubsystem.h"
#include "QRInteractable.h"
#include "QRBuildTypes.h"
#include "QRPowerRules.h"
#include "QRUpkeep.h"
#include "QRPowerPiece.generated.h"

class UStaticMeshComponent;
class UPointLightComponent;
class AQRCraftingBench;
class AQRCharacter;
struct FQRItemSaveData;

/**
 * One piece of the colony's electric grid: fuel generator, solar array,
 * wind spire, battery bank, relay, floodlight post or heater module
 * (GDD Buildables 8.3 / 8.4), or the beacon array that calls for help
 * (mission MQ_024). Rules and numbers: QRPowerRules.h. Placed
 * through build mode like any other piece; the host's
 * UQRPowerGridSubsystem decides who is on which grid and what each gets,
 * and the result replicates for prompts, lamps and bench panels.
 *
 * F (IQRInteractable): a generator takes one piece of fuel from the
 * player's pack, or is switched on / off when they carry none; every
 * other piece is switched on / off. Crouched, F opens the overview of its
 * grid (UQRPowerSheetWidget, AQRCharacter::TryInteract).
 */
UCLASS()
class QUIETRIFTENIGMA_API AQRPowerPiece : public AActor, public IQRInteractable
{
	GENERATED_BODY()

public:
	AQRPowerPiece();

	// Catalogue rows for the pieces, used when DT_BuildCatalog has
	// no row of that id (a table row wins). Costs and gates are mirrored
	// by POWER_PIECES in Tools/EditorScripts/qr_seed_data_tables.py.
	static const TMap<FName, FQRBuildPieceRow>& Plans();
	static bool IsPowerPiece(FName Id);
	// One line for the build menu: what it gives and how far it reaches.
	static FString Hint(FName Id);
	// How the stand-in mesh is scaled, for the build ghost.
	static FVector GhostScale(FName Id);

	// Which piece this is. Call before FinishSpawning.
	void Configure(FName InPieceId);

	QRPower::Kind GetKind() const;
	const QRPower::Piece* GetDef() const;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, ReplicatedUsing = OnRep_PieceId, Category = "QR|Power")
	FName PieceId;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, ReplicatedUsing = OnRep_Live, Category = "QR|Power")
	bool bSwitchedOn = true;

	// Making power, lit, warm or on the air right now.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, ReplicatedUsing = OnRep_Live, Category = "QR|Power")
	bool bLive = false;

	// An EMP arrow has put it out for a few seconds (QRFieldEffects.h).
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Replicated, Category = "QR|Power")
	bool bShocked = false;

	// How worn it is. Broken down it neither gives nor takes, and a relay
	// carries no line.
	UPROPERTY(Replicated)
	FQRUpkeep Upkeep;
	bool Works() const { return bSwitchedOn && !Upkeep.bBroken; }

	// A QRPower::State value and supply over load in percent, for its grid.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Replicated, Category = "QR|Power")
	uint8 GridState = 0;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Replicated, Category = "QR|Power")
	uint8 GridPercent = 0;

	// What the whole grid makes and uses now, in tenths of a kW.
	UPROPERTY(Replicated)
	int16 GridSupplyTenths = 0;
	UPROPERTY(Replicated)
	int16 GridLoadTenths = 0;

	// Which line of the overview is its grid (UQRColonyBoardComponent::Grids),
	// from 1 on. 0 = it hangs on none.
	UPROPERTY(Replicated)
	uint8 GridNumber = 0;
	// What this source gives right now, in tenths of a kW.
	UPROPERTY(Replicated)
	uint8 OutputTenths = 0;
	// Solar Array and Wind Spire: what stands over it, 0 open sky, 50 trees,
	// 100 a roof (QRSky::Cover).
	UPROPERTY(Replicated)
	uint8 CoverPercent = 0;
	float SkyShare() const { return QRPower::SkyShare(GetKind(), float(CoverPercent) / 100.0f); }

	// Generator: seconds of fuel (QRFuelRules.h units). Battery: kWh held.
	// Beacon: hours sent, in the battery's field, so it is saved with it.
	// Replicated in steps; the host's exact figures are the *Exact pair.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Replicated, Category = "QR|Power")
	float FuelSeconds = 0.0f;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Replicated, Category = "QR|Power")
	float StoredKWh = 0.0f;

	float GetFuel() const { return HasAuthority() ? FuelExact : FuelSeconds; }
	float GetStored() const { return HasAuthority() ? StoredExact : StoredKWh; }

	// Host: fuel and charge from a save, or from the grid's step.
	void SetFuel(float Seconds);
	void SetStored(float KWh);
	void SetSwitchedOn(bool bOn);
	// Host: the grid's answer for this step.
	void ApplyGrid(QRPower::State Now, float Ratio, float SupplyKW, float LoadKW, bool bNowLive, float GivesKW = 0.0f);
	// Host: looks at the sky over a panel or a spire now and then.
	void LookUp();

	// Host: one piece of the best fuel from this pack. False + why.
	bool AddFuelFrom(class UQRInventoryComponent* Pack, FText& OutMessage);
	// Host: take fuel from depots in reach when the tank is dry.
	bool TryAutoRefuel();
	// Host, just before it is taken down: the fuel that has not caught fire
	// yet is added to OutBack, a battery's charge flows into the other banks
	// of its grid. RemovalWarning says beforehand what will come of it.
	void TakeOut(TMap<FName, int32>& OutBack);
	// Host: what was laid in the firebox, for the save.
	void CaptureLaid(TArray<FQRItemSaveData>& Out) const;
	void RestoreLaid(const TArray<FQRItemSaveData>& Saved);

	// A heater that is on and powered within RadiusCm of At.
	static bool HeaterNear(const UObject* WorldContext, const FVector& At, float RadiusCm = 600.0f);
	// Host: a beacon is calling right now. Raiders hear it as well.
	static bool BeaconOnAir(const UObject* WorldContext);

	// Said with the first press of a removal.
	FString RemovalWarning() const;

	// IQRInteractable
	virtual bool CanInteract_Implementation(AQRCharacter* By) const override;
	virtual FText GetInteractPrompt_Implementation(AQRCharacter* By) const override;
	virtual void Interact_Implementation(AQRCharacter* By) override;

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UFUNCTION() void OnRep_PieceId();
	UFUNCTION() void OnRep_Live();

	UPROPERTY(VisibleAnywhere, Category = "QR|Power")
	TObjectPtr<UStaticMeshComponent> Body;

	UPROPERTY(VisibleAnywhere, Category = "QR|Power")
	TObjectPtr<UPointLightComponent> Lamp;

	// What a stand-in is put together from besides Body. Looks only.
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> Extras;

private:
	void ApplyLook();
	FName BestFuelIn(const class UQRInventoryComponent* Pack) const;
	// Room in the other banks of its grid, in kWh.
	float RoomNextDoor(TArray<AQRPowerPiece*>* OutBanks = nullptr) const;
	TMap<FName, int32> Unburnt() const;

	float FuelExact = 0.0f;
	float StoredExact = 0.0f;
	// Pieces laid in the firebox since it was last empty.
	TMap<FName, int32> Laid;
	double NextLook = 0.0;
	bool   bLooked = false;
};

// What one step of the grid has to know about the world.
struct FQRPowerAir
{
	float Sun = 1.0f;           // share of a panel's and of a spire's rating
	float Wind = 1.0f;
	float Strain = 1.0f;        // a magnetic storm: more to carry
	float Hours = 0.0f;         // game hours in this step
	float Seconds = 0.0f;       // the same in real seconds: fuel is counted in them
	bool  bSlept = false;       // nobody is awake: the benches stand idle
	bool  bHarsh = false;       // dust or acid is in the air
};

/**
 * The host's power grid. Pieces and benches register themselves; every
 * two seconds the subsystem links what is in reach (only when something
 * was added, removed or switched), solves each grid with QRPower::Solve
 * and hands the answer to the pieces and to the benches' crafting
 * components. No actor search, nothing per frame.
 */
UCLASS()
class QUIETRIFTENIGMA_API UQRPowerGridSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	static UQRPowerGridSubsystem* Get(const UObject* WorldContext);

	void RegisterPiece(AQRPowerPiece* Piece);
	void UnregisterPiece(AQRPowerPiece* Piece);
	void RegisterBench(AQRCraftingBench* Bench);
	void UnregisterBench(AQRCraftingBench* Bench);

	// Something was placed, removed or moved: link again at the next step.
	void MarkDirty() { bDirty = true; }

	// Host: run a step now (also what the timer calls).
	void Step();

	// Host: hours the clock is about to jump over (sleep), before anything else
	// ages. The grid goes through them in steps with the sun, wind and weather
	// of each, and takes the food stores along: fuel burns, banks drain, a lamp
	// or heater goes out when the power does, the beacon's hours count.
	void PassHours(double FromHour, float Hours);

	// Host: an EMP arrow has just come down (UQRFieldEffects::AddSurge was
	// called). How many pieces and benches went dark.
	int32 Shock();

	const TArray<TWeakObjectPtr<AQRPowerPiece>>& GetPieces() const { return Pieces; }

	// For a consumer that is no bench and no power piece (cold store, sentry
	// turret): the nearest piece that carries the line within a plug's reach,
	// or null, and whether that gives enough for lights and the like.
	AQRPowerPiece* PlugFor(const FVector& At) const;
	static bool Feeds(const AQRPowerPiece* Plug);

	// Seconds between steps.
	static constexpr float StepSeconds = 2.0f;

	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	void Relink();
	void Run(const FQRPowerAir& Air);
	// Everything on a grid gets a little older; what stops goes into Stopped.
	void Wear(const FQRPowerAir& Air);
	void TellStopped(bool bAsleep);
	TArray<TWeakObjectPtr<AActor>> Stopped;
	// The overview on the colony board (QRPowerNote.h).
	void Publish() const;

	// The last step, one per grid.
	TArray<QRPower::View> Views;

	TArray<TWeakObjectPtr<AQRPowerPiece>> Pieces;
	TArray<TWeakObjectPtr<AQRCraftingBench>> Benches;
	TArray<int32> PieceGrid;
	TArray<int32> BenchGrid;
	int32 GridCount = 0;
	// Benches that want power and stand in the dark spot of an EMP arrow.
	TSet<TWeakObjectPtr<AQRCraftingBench>> DarkBenches;
	int32 WentDark = 0;
	bool bDirty = true;
	double LastStep = -1.0;
	FTimerHandle StepTimer;
};
