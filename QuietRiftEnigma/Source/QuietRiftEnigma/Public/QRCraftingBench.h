#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "QRTypes.h"
#include "QRCraftingBench.generated.h"

class UStaticMeshComponent;
class USphereComponent;
class UQRCraftingComponent;

// One crafting station type (slice 6). Mirrors STATION_PIECES in
// Tools/EditorScripts/qr_seed_data_tables.py, which puts these ids in
// DT_BuildCatalog; this C++ copy lets saves restore benches and lets the
// build gate work before the catalog is reseeded.
struct FQRStationSpec
{
	FName        PieceId;            // build catalog row id
	FName        StationTag;         // "Station.Sawbench"
	FString      DisplayName;
	FString      MeshPath;           // object path of the bench mesh
	FName        RequiredTechNodeId; // research that allows building it
};

/**
 * Crafting workbench — placeable in level, interactable via F. Hosts a
 * UQRCraftingComponent that drives the actual queue, and a static mesh
 * for visuals. The character's interact path on the client opens the
 * crafting widget bound to this bench's component; the server side of
 * Server_Interact has no extra work to do because the widget queues
 * recipes through the component which RPCs internally.
 *
 * One class serves every crafting station (slice 6): StationPieceId picks
 * the station tag, name and mesh from GetStationSpecs(). The crafting
 * component loads DT_Recipes itself and lists only this station's
 * recipes. A level-placed bench with no id is a Camp Workbench.
 */
UCLASS(BlueprintType, Blueprintable)
class QUIETRIFTENIGMA_API AQRCraftingBench : public AActor
{
	GENERATED_BODY()

public:
	AQRCraftingBench();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "QR|Bench")
	TObjectPtr<USphereComponent> InteractSphere;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "QR|Bench")
	TObjectPtr<UStaticMeshComponent> MeshComp;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "QR|Bench")
	TObjectPtr<UQRCraftingComponent> Crafting;

	// Bench-local storage: haulers deliver ingredients here and the
	// crafting component counts/consumes from it alongside the player's
	// pocket. Without it the bench had no inventory at all and hauler
	// deliveries had nowhere to land.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Crafting Bench")
	TObjectPtr<class UQRInventoryComponent> Storage;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Bench")
	FText DisplayName;

	// Which station this bench is (a catalog piece id, e.g.
	// BLD_STATION_SAWBENCH). Stamped by the build system before
	// FinishSpawning; replicated so clients configure the same mesh/tag.
	// Empty on a level-placed bench = Camp Workbench.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, ReplicatedUsing = OnRep_StationPieceId, Category = "QR|Bench")
	FName StationPieceId;

	// Set station tag, display name and (if none is authored) mesh.
	void ConfigureStation(FName PieceId);

	static const TArray<FQRStationSpec>& GetStationSpecs();
	static const FQRStationSpec* FindStationSpec(FName PieceId);

	static FName CampWorkbenchPieceId() { return FName(TEXT("BLD_STATION_CAMP_WORKBENCH")); }
	static FName ResearchBenchPieceId() { return FName(TEXT("BLD_STATION_RESEARCH_BENCH")); }
	// Only in saves from before the Remnant Printer; not offered for building.
	static FName RemnantLathePieceId() { return FName(TEXT("BLD_STATION_REMNANT_LATHE")); }

	// ── Research Bench (S6-8) ────────────────
	// A bench built as BLD_STATION_RESEARCH_BENCH opens the research
	// widget instead of the crafting one and works one project at a time.
	EQRNPCRole CrewRole() const;
	bool IsResearchBench() const { return StationPieceId == ResearchBenchPieceId(); }

	// W5: a station with a fire in it (Cookfire, kilns, forge) that is
	// burning -- F there while holding unsafe water boils it instead of
	// opening the menu, and standing by it keeps you warm. False once the
	// fuel is gone (QRFuelRules.h).
	bool HasOpenFire() const;

	// This station burns fuel (lit or not).
	bool HasFirebox() const;

	// Host: fuel from a save. Stops BeginPlay laying a new fire's first sticks.
	void RestoreFuel(float Seconds);

	// Host: what is in the bench and not in Storage -- the bolted-in
	// stabilizer and the things lying there to be taken apart. Saved with the
	// piece (v16), and dropped at the bench when the piece goes away.
	void CaptureWork(struct FQRBuildableSaveData& Out) const;
	void RestoreWork(const struct FQRBuildableSaveData& Saved);
	void SpillWork();

	// A bench the level was built with is no placed piece, so the save does not
	// hold it. What lies on it to be taken apart is saved as lying on the
	// ground in front of it, and a load clears such a bench first.
	static void CaptureLevelBenches(UWorld* W, TArray<struct FQRWorldItemSaveData>& Out);
	static void ClearLevelBenches(UWorld* W);

	// The node this bench is researching (None = idle). Saved with the
	// piece; a paid project that was stopped shows Resume in the widget.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Replicated, Category = "QR|Research")
	FName ResearchProjectId;

	// Research points the bench puts into its project per second.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QR|Research", meta = (ClampMin = "0"))
	float ResearchPointsPerSecond = 1.0f;

	// Points a second the researcher at this bench adds on top. Set about
	// once a second by AQRNPCColonist::AdvanceTeams; 0 with nobody there.
	float LabRate = 0.0f;

	// Start (or resume) a project. An unpaid supply cost is taken from the
	// bench pool (player in reach + bench storage) first. False + reason
	// when the node can't take effort or the supply is short.
	UFUNCTION(BlueprintCallable, Category = "QR|Research")
	bool StartResearchProject(FName NodeId, FText& OutReason);

	UFUNCTION(BlueprintCallable, Category = "QR|Research")
	void StopResearchProject();

	// Teach the colony every reference part a locked node still needs
	// that the bench pool holds. Parts are kept (they're also reusable
	// recipe tools). Returns how many were learned.
	UFUNCTION(BlueprintCallable, Category = "QR|Research")
	int32 StudyReferenceParts();

	// The same two for a named player's pack (a co-op guest's request);
	// null = whoever the bench is bound to.
	bool StartProjectFor(FName NodeId, class UQRInventoryComponent* Requester, FText& OutReason);
	int32 StudyPartsFor(class UQRInventoryComponent* Requester);

	// A colony study (micro-research, QRMicroResearchRules.h): pays for the
	// next level from the bench pool if it is not paid yet, then works it
	// as this bench's project. Reached through CmdResearchStart with an
	// MR_ id, so a guest's request takes the same road as a project.
	bool StartStudyFor(FName StudyId, class UQRInventoryComponent* Requester, FText& OutReason);

	// Research Bench commands sent through UQRCraftingComponent::RequestCommand.
	static FName CmdResearchStart() { return FName(TEXT("ResearchStart")); }
	static FName CmdResearchStop()  { return FName(TEXT("ResearchStop")); }
	static FName CmdResearchStudy() { return FName(TEXT("ResearchStudy")); }
	static FName CmdResearchOthers() { return FName(TEXT("ResearchOthers")); }   // three other studies

	class UQRResearchComponent* GetResearch() const;

	virtual void Tick(float DeltaSeconds) override;

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	virtual void BeginPlay() override;

	UFUNCTION()
	void OnRep_StationPieceId();

	// F6-5: crafted items / refunds with nowhere to go drop at the bench.
	void HandleCraftOverflow(FName ItemId, int32 Quantity);
	// The same for one thing that keeps its wear, water and rounds.
	void HandleSpill(const class UQRItemInstance* Thing);

	// Server: a research command from any player at the bench.
	FText HandleBenchCommand(FName Command, FName Arg, class UQRInventoryComponent* Requester, bool& bOutOk);

	// Colony depots whose pull radius covers this bench.
	void CollectDepotStorage(TArray<class UQRInventoryComponent*>& Out) const;

	// The cookfire's glow and flames follow the fuel on every machine.
	void RefreshFire();
	UPROPERTY() TObjectPtr<class UPointLightComponent> FireGlow;
	UPROPERTY() TObjectPtr<class UNiagaraComponent> FireFlames;
	bool bFuelRestored = false;
};
