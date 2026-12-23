#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Engine/DataTable.h"
#include "QRRecipeDefinition.h"
#include "QRUpkeep.h"
#include "QRCraftingComponent.generated.h"

class UQRInventoryComponent;
class UQRItemDefinition;
class UQRItemInstance;
class AQRStationBase;
class UQRDepotComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnCraftingProgress, FName, RecipeId, float, Progress01);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnCraftingCompleted, FName, RecipeId, const TArray<FName>&, OutputItemIds);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnCraftingFailed, FName, RecipeId, FText, Reason);
// Items with nowhere to go (player away or full, bench storage full).
// The owning bench spawns them on the ground.
DECLARE_MULTICAST_DELEGATE_TwoParams(FQRCraftOverflow, FName /*ItemId*/, int32 /*Quantity*/);
// The same for one particular thing, which keeps its wear, water and rounds.
DECLARE_DELEGATE_OneParam(FQRCraftSpill, const UQRItemInstance* /*Thing*/);
// Colony stockpiles that reach this bench (the owner fills the array,
// nearest first). Counted and drawn on after the pocket and the bench's
// own storage.
DECLARE_DELEGATE_OneParam(FQRCollectStockpiles, TArray<UQRInventoryComponent*>& /*Out*/);
// A command for the owning actor that is not a recipe (the Research
// Bench: start, stop, study). Runs on the server. Returns the line to show
// the player; bOutOk says whether it worked.
DECLARE_DELEGATE_RetVal_FourParams(FText, FQRBenchCommand, FName /*Command*/, FName /*Arg*/,
	UQRInventoryComponent* /*Requester*/, bool& /*bOutOk*/);
// The host's answer to a request, on the machine that asked.
DECLARE_MULTICAST_DELEGATE_ThreeParams(FQRCraftNotice, FName /*RecipeOrCommand*/, const FText& /*Message*/, bool /*bFailed*/);

/**
 * Per-actor crafting runner. Drop on a workbench / forge / kiln (anything
 * derived from AQRStationBase) OR on the player character for hand-craft
 * recipes. The component owns:
 *
 *   - A queue of recipe IDs
 *   - The current task's progress timer
 *   - Validation: station-tag match, tech-node unlock, ref component,
 *     and ingredient availability
 *   - Ingredient consumption and output spawning
 *   - Blocker reporting (via FText) so UI can explain why a recipe stalls
 *
 * Two input source modes:
 *   1. Configured InputInventory (player-craft case)        — pull from
 *      the player's UQRInventoryComponent
 *   2. None set + owner is AQRStationBase (NPC-craft case)  — pull from
 *      depots via station's FindNearbyDepots / PullFromDepots
 *
 * Two output sink modes:
 *   1. Configured OutputInventory                            — push into
 *      a specific inventory (the crafter, the station's output bin, etc.)
 *   2. None set                                              — fire the
 *      OnCompleted delegate with output item IDs and let the listener
 *      decide where to spawn them
 *
 * The component auto-ticks. Owning code can pause it by setting
 * SetComponentTickEnabled(false) (e.g. when the station has no power).
 */
UCLASS(ClassGroup=(QuietRift), meta=(BlueprintSpawnableComponent))
class QRCRAFTINGRESEARCH_API UQRCraftingComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UQRCraftingComponent();

	// ── Config ───────────────────────────────
	// DataTable (FQRRecipeTableRow rows). Set on the owning Blueprint.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crafting")
	TObjectPtr<UDataTable> RecipeTable;

	// DataTable mapping FName -> UQRItemDefinition* (project convention:
	// row struct has a "Definition" column). Required for output spawning.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crafting")
	TObjectPtr<UDataTable> ItemDefinitionTable;

	// Optional input inventory — if set, ingredients pull from here.
	// If null AND the owner is AQRStationBase, ingredients pull from
	// nearby depots. If null AND no station owner, crafting fails with
	// "no input source."
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Crafting")
	TObjectPtr<UQRInventoryComponent> InputInventory;

	// Optional output inventory — if set, outputs push here on completion.
	// If null, OnCompleted fires with the output IDs and the listener
	// decides where to spawn them (e.g. drop on the ground at OutputDrop).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Crafting")
	TObjectPtr<UQRInventoryComponent> OutputInventory;

	// Which station this component crafts at (Station.Workbench,
	// Station.MachineBench, ...). A recipe with a RequiredStation is only
	// craftable where this matches; the bench widget lists only those
	// recipes. Empty falls back to an AQRStationBase owner's tag.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Crafting")
	FGameplayTag StationTag;

	// Multiplier on recipe craft time. < 1 speeds up (skilled NPC,
	// upgraded station), > 1 slows down (low fatigue, damaged station).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Crafting",
		meta = (ClampMin = "0.1", ClampMax = "10"))
	float CraftSpeedMultiplier = 1.0f;
	// Live department assistance, recalculated by the colony heartbeat.
	float CrewRate=1.f;
	// Fraction of a unit owed by a yield study, per stat. Not saved: at
	// most one unit is lost on a reload.
	TMap<FName, float> StudyCarry;

	// F6-7: the bound player inventory only feeds the bench (and receives
	// its output) while its owner is this close. 0 = no limit.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Crafting", meta = (ClampMin = "0"))
	float MaxBoundInventoryDistanceCm = 600.0f;

	// Near enough to work here. Your own hands always are.
	bool IsWithinReachOf(const AActor& Who) const;

	// S6-8: research points per finished craft, to the recipe's research
	// family (scaled up to 3x for long crafts). 0 = none.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Crafting", meta = (ClampMin = "0"))
	float ResearchPointsPerCraft = 2.0f;

	// ── State ────────────────────────────────
	UPROPERTY(BlueprintReadOnly, Replicated, Category = "Crafting")
	TArray<FName> RecipeQueue;

	UPROPERTY(BlueprintReadOnly, Replicated, Category = "Crafting")
	FName CurrentRecipeId;

	UPROPERTY(BlueprintReadOnly, Replicated, Category = "Crafting")
	float CurrentTaskTimeRemaining = 0.0f;

	UPROPERTY(BlueprintReadOnly, Replicated, Category = "Crafting")
	float CurrentTaskTotalTime = 0.0f;

	UPROPERTY(BlueprintReadOnly, Replicated, Category = "Crafting")
	bool bIsBlocked = false;

	UPROPERTY(BlueprintReadOnly, Replicated, Category = "Crafting")
	FText BlockerReason;

	// ── Fuel (QRFuelRules.h) ─────────────────
	// Cookfire, Anvil Forge, Kiln Furnace and Kiln Oven burn fuel while
	// they work. Out of fuel, a job in flight pauses where it is and the
	// queue waits; nothing is taken twice. The station first helps itself
	// from its own storage and from depots in reach (branches, bark,
	// charcoal, then logs); a player adds from their pack with CmdFuelAdd.

	// Which fire this station has (a QRFuel::Fire value; 0 = none). Set
	// by the owning station on every machine, from its replicated id.
	int32 FireKind = 0;

	// Seconds of work the fire has left. Replicated in steps of a few
	// seconds; the host's exact figure is GetFuelSeconds().
	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_FuelSeconds, Category = "Crafting")
	float FuelSeconds = 0.0f;

	UFUNCTION()
	void OnRep_FuelSeconds();

	// Fuel went up, down a step, or the fire lit or went out. Any machine.
	FSimpleMulticastDelegate OnFuelChanged;

	bool NeedsFuel() const { return FireKind != 0; }

	// ── Electric power (QRPowerRules.h) ──────
	// What this station wants from a grid (a QRPower::Need value; 0 =
	// nothing) and what it draws while working. Set by the owning station
	// on every machine, from its replicated id.
	int32 PowerNeed = 0;
	float PowerLoadKW = 0.0f;

	// What the grid gives it now (a QRPower::State value) and supply over
	// load in percent. Written on the host by the power grid; replicated
	// for the panel.
	UPROPERTY(BlueprintReadOnly, Replicated, Category = "Crafting")
	uint8 PowerState = 0;
	UPROPERTY(BlueprintReadOnly, Replicated, Category = "Crafting")
	uint8 PowerPercent = 0;

	// ── Wear (QRUpkeepRules.h) ───────────────
	// Broken down, the bench keeps its job and its inputs and waits for parts.
	// Aged by the power grid, set right by QRMending. The pace a day and the
	// part are set by the owning station on every machine; 0 = never wears.
	UPROPERTY(Replicated)
	FQRUpkeep Upkeep;
	float WearADay = 0.0f;
	FName SparePart;

	// Host: the grid's answer for this step.
	void SetPower(uint8 NewState, float Ratio);
	// Work speed from power: 1 unpowered-capable, 1.25 boosted, 0 = cannot run.
	float GetPowerRate() const;
	// kW it asks of the grid right now (standby when idle).
	float GetPowerDrawKW() const;
	// kW with nothing in work, whatever is in the queue.
	float GetStandbyKW() const;
	// "Powered", "No power" ... and what to do about it; empty when the
	// station does not use power.
	FText GetPowerLine() const;
	bool IsLit() const { return !NeedsFuel() || GetFuelSeconds() > 0.0f; }
	float GetFuelSeconds() const;
	// Host: burning, or lit now with something out of the stores in reach.
	bool Stoke() { return IsLit() || TryAutoRefuel(); }

	// Host: set what is left (a new fire's first fuel, or a loaded save).
	void SetFuel(float Seconds);

	// Host: burn one unit of ItemId from Pack (None = the best fuel in it).
	bool AddFuelFrom(UQRInventoryComponent* Pack, FName ItemId, FText& OutMessage);

	// ── Stabilizer (QRPowerRules.h) ──────────
	// The Remnant Printer works only with an Inverter Module bolted in. The
	// part is not used up and comes out again whole.

	// Set by the owning station on every machine, from its replicated id.
	bool bNeedsStabilizer = false;

	UPROPERTY(BlueprintReadOnly, Replicated, Category = "Crafting")
	bool bStabilizerFitted = false;

	bool LacksStabilizer() const { return bNeedsStabilizer && !bStabilizerFitted; }
	static FName StabilizerItemId();
	// "Needs a stabilizer ..." or "Stabilizer bolted in"; empty when the
	// station does not use one.
	FText GetStabilizerLine() const;

	// Host: move the part between Pack and the station.
	bool FitStabilizer(UQRInventoryComponent* Pack, FText& OutMessage);
	bool TakeStabilizer(UQRInventoryComponent* Pack, FText& OutMessage);

	// Sent through RequestCommand.
	static FName CmdStabilizerFit()  { return FName(TEXT("StabilizerFit")); }
	static FName CmdStabilizerTake() { return FName(TEXT("StabilizerTake")); }

	// A node that opens this station's recipes as well as each recipe's own
	// one. Only the old Remnant Lathe has it (None elsewhere).
	FName AlsoOpenedByNode;

	// ── Taking things apart (QRDismantle.h) ──
	// RequestQueue takes these jobs too, under FQRApart::RequestFor(thing).
	// The thing goes from the pack onto the bench when it is queued and stays
	// there until its parts are handed out: nobody can sell it meanwhile, and
	// the queue never waits for a player who walked off. Cancelled, it goes
	// back as it was. It needs no research and teaches nothing.

	// Host: the things lying here, in the order of their jobs.
	UPROPERTY()
	TArray<TObjectPtr<UQRItemInstance>> BenchThings;

	// Host, after a load: a job whose thing is missing is dropped, a thing
	// whose job is missing goes to the ground, so nothing is doubled or lost.
	void RestoreBenchThings(const TArray<TObjectPtr<UQRItemInstance>>& Saved);
	// Host: everything lying here goes to the ground (the bench is removed).
	void SpillBenchThings();
	// Host, before a load: no task, no queue, nothing on the bench, and nothing
	// given back. For a bench whose things the save holds somewhere else.
	void ForgetWork();

	// The fuel the Add Fuel button would take from Pack (None = nothing burns).
	FName BestFuelIn(const UQRInventoryComponent* Pack) const;

	// Sent through RequestCommand; Arg = the item to burn, or None.
	static FName CmdFuelAdd() { return FName(TEXT("FuelAdd")); }

	// ── Events ───────────────────────────────
	UPROPERTY(BlueprintAssignable, Category = "Crafting|Events")
	FOnCraftingProgress OnProgress;

	UPROPERTY(BlueprintAssignable, Category = "Crafting|Events")
	FOnCraftingCompleted OnCompleted;

	UPROPERTY(BlueprintAssignable, Category = "Crafting|Events")
	FOnCraftingFailed OnFailed;

	// Outputs and refunds that fit nowhere (F6-5). Not a UPROPERTY.
	FQRCraftOverflow OnOverflow;
	FQRCraftSpill OnSpill;

	// See the delegate declarations above. Bound by the owning actor.
	FQRCollectStockpiles CollectStockpiles;
	FQRBenchCommand OnBenchCommand;
	FQRCraftNotice OnNotice;

	// Longest queue a station accepts.
	static constexpr int32 MaxQueued = 20;

	// ── Requests (any machine) ───────────────
	// What the UI calls. On the host these act at once. On a co-op guest
	// they travel through Relay -- the guest's OWN crafting component (the
	// hand-crafting runner on their pawn), the only one they may call the
	// server on -- and the host checks reach and research again. Each
	// queued recipe remembers who asked: it is paid from, and delivered
	// to, that player's pack, whoever else opens the bench meanwhile.
	void RequestQueue(FName RecipeId, UQRCraftingComponent* Relay);
	void RequestCancel(bool bWholeQueue, UQRCraftingComponent* Relay);
	void RequestCommand(FName Command, FName Arg, UQRCraftingComponent* Relay);

	// The inventory requests through this component act for.
	UQRInventoryComponent* RequesterInventory() const;

	// Goods leave and enter the asker's pack here, so each request carries a
	// number from that pack (UQRInventoryComponent::Ask).
	UFUNCTION(Server, Reliable)
	void Server_Queue(int32 Number, UQRCraftingComponent* Target, FName RecipeId);

	UFUNCTION(Server, Reliable)
	void Server_Cancel(int32 Number, UQRCraftingComponent* Target, bool bWholeQueue);

	UFUNCTION(Server, Reliable)
	void Server_Command(int32 Number, UQRCraftingComponent* Target, FName Command, FName Arg);

	// The next number out of this relay's pack, 0 = hold the press back.
	int32 AskFor(const UObject* Subject) const;
	bool MayDo(int32 Number) const;

	UFUNCTION(Client, Reliable)
	void Client_Notice(UQRCraftingComponent* Target, FName RecipeOrCommand, const FText& Message, bool bFailed);

	// Queue for a named player's pack (null = whoever is bound).
	bool QueueRecipeFor(FName RecipeId, UQRInventoryComponent* Requester, FText& OutReason);

	// ── API ──────────────────────────────────

	// Append a recipe to the queue. Returns false if RecipeId not found in
	// RecipeTable. Does NOT validate ingredients here — that happens when
	// the recipe reaches the front of the queue (so a player can queue 5
	// crafts while still gathering inputs).
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Crafting")
	bool QueueRecipe(FName RecipeId);

	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Crafting")
	void CancelCurrentTask();

	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Crafting")
	void ClearQueue();

	// Pure check: would this recipe craft right now? Fills OutReason on
	// failure with a player-readable explanation ("Missing 3x Bracket Set",
	// "Tech Node TECH_OPTICS_T1 not unlocked", "Wrong station tag", etc.).
	UFUNCTION(BlueprintPure, Category = "Crafting")
	bool CanCraft(FName RecipeId, FText& OutReason) const;

	UFUNCTION(BlueprintPure, Category = "Crafting")
	bool IsCrafting() const { return !CurrentRecipeId.IsNone(); }

	// StationTag, or the AQRStationBase owner's tag when unset.
	UFUNCTION(BlueprintPure, Category = "Crafting")
	FGameplayTag GetEffectiveStationTag() const;

	// True if the recipe belongs at this station (no station required, or
	// the required one matches). Used by CanCraft, QueueRecipe and the
	// bench widget's list filter.
	UFUNCTION(BlueprintPure, Category = "Crafting")
	bool IsRecipeForThisStation(FName RecipeId) const;

	// Station + research gate only (no ingredient check). False with a
	// reason when the recipe can never run here right now.
	UFUNCTION(BlueprintPure, Category = "Crafting")
	bool IsRecipeAvailable(FName RecipeId, FText& OutReason) const;

	// "Station.MachineBench" -> "Machine Bench".
	static FString StationDisplayName(const FGameplayTag& Tag);

	// Every recipe id this component knows: DT_Recipes rows plus the
	// built-in primitive hand recipes (stick + stone + fiber tier), which
	// exist even when DT_Recipes was never imported. Not filtered by
	// station or research -- pair with IsRecipeForThisStation /
	// IsRecipeAvailable.
	UFUNCTION(BlueprintPure, Category = "Crafting")
	TArray<FName> GetAllRecipeIds() const;

	// Recipe row by id (table first, then the built-ins). nullptr if unknown.
	const FQRRecipeTableRow* GetRecipe(FName RecipeId) const { return FindRecipeRow(RecipeId); }

	// The built-in primitive hand recipes (RC_HAND_*), keyed by id. Built
	// on first use (gameplay tags must be registered). A DT_Recipes row
	// with the same id overrides the built-in.
	static const TMap<FName, FQRRecipeTableRow>& GetBuiltinRecipes();

	// How many of an item this bench can draw on right now (player pocket
	// + bench storage + station depots) -- the widget's have/need column.
	// Counts what stands in for it as well (QRStandInRules.h).
	UFUNCTION(BlueprintPure, Category = "Crafting")
	int32 GetAvailableCount(FName ItemId) const { return CountAvailable(ItemId); }

	// The same count for one player's pack instead of the bound one.
	int32 GetAvailableCountFor(FName ItemId, UQRInventoryComponent* Requester) const;

	// "Raw Hide or any common hide", "Glass Shard or Glasshorn": the name of a
	// thing a recipe asks for, with what is taken in its place.
	static FText WantedName(FName ItemId);

	// Take a list of items from the bench's pool (player pocket in reach,
	// bench storage, stockpiles) all-or-nothing; reusable entries are
	// only checked. Used by the Research Bench to pay a project's supply.
	// Requester names whose pack pays (null = whoever is bound).
	bool TryConsumeItems(const TArray<FQRRecipeIngredient>& Items, FText& OutReason,
		UQRInventoryComponent* Requester = nullptr);

	// 0..1 progress for UI bars. Returns 0 when nothing is crafting.
	UFUNCTION(BlueprintPure, Category = "Crafting")
	float GetCurrentProgress01() const;

	virtual void TickComponent(float DeltaTime, ELevelTick TickType,
	                            FActorComponentTickFunction* ThisTickFunction) override;

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	virtual void BeginPlay() override;

private:
	// Look up a recipe row. Returns nullptr if missing.
	const FQRRecipeTableRow* FindRecipeRow(FName RecipeId) const;

	// The OWNER actor's own inventory (e.g. the bench's Storage component,
	// where haulers deliver) — distinct from the bound InputInventory
	// (the interacting player's pocket).
	UQRInventoryComponent* GetOwnerInventory() const;

	// InputInventory / OutputInventory while their owner is within
	// MaxBoundInventoryDistanceCm of the bench, else nullptr.
	UQRInventoryComponent* GetReachableInput() const;
	UQRInventoryComponent* GetReachableOutput() const;

	// Who asked for each queued recipe, in step with RecipeQueue (server
	// only; a restored save has none and falls back to the bound pack),
	// and who asked for the one in flight.
	TArray<TWeakObjectPtr<UQRInventoryComponent>> QueueRequesters;
	TWeakObjectPtr<UQRInventoryComponent> TaskRequester;
	bool bTaskHasRequester = false;

	// What the task in hand was paid with; cancelling gives this back. Empty
	// after a load of an older save: then the recipe's own list goes back.
	TArray<TPair<FName, int32>> TaskPaid;

	// While set, the "pocket" is this pack and not the bound one. Set
	// around start, completion and cancel of a task that has a requester.
	mutable bool bPocketScoped = false;
	mutable TWeakObjectPtr<UQRInventoryComponent> ScopedPocket;
	struct FPocketScope;

	// Server: may the player behind Relay use Target from where they stand?
	bool RelayReaches(const UQRCraftingComponent* Target) const;
	void GatherStockpiles(TArray<UQRInventoryComponent*>& Out) const;

	// Fuel: the host's exact figure, whether the queue is waiting on it,
	// and the station's own draw from storage and depots.
	float FuelExact = 0.0f;
	bool bFuelBlocked = false;
	bool bPowerBlocked = false;
	bool bStabilizerBlocked = false;
	bool TryAutoRefuel();
	void PublishFuel(bool bForce);
	// Host: fuel and stabilizer commands here, everything else to OnBenchCommand.
	FText RunCommand(FName Command, FName Arg, UQRInventoryComponent* Requester, bool& bOutOk);

	// Taking apart: Request's thing from Pack onto the bench; the first thing
	// of a kind off it again; and back to Pack, or to the ground.
	bool LayOnBench(FName Request, UQRInventoryComponent* Pack, FText& OutReason);
	UQRItemInstance* LiftFromBench(FName ItemId);
	void GiveBack(UQRItemInstance* Thing, UQRInventoryComponent* Pack);
	void StartApart(FName Job, bool bAsked, UQRInventoryComponent* Asker);
	void CompleteApart();
	// The head of the queue becomes the task in hand; and no task at all.
	void BeginTask(FName Id, float Seconds, bool bAsked, UQRInventoryComponent* Asker);
	void ResetTask();

	// OnOutputOverflow for what fits in no pack: how those rounds are loaded is
	// in GetOutputLoad() meanwhile.
	void EmitOverflow(FName ItemId, int32 Quantity);
	FName OutputLoad;
	// OutPaid: what was really taken, stand-ins by their own names.
	bool ConsumeList(const TArray<FQRRecipeIngredient>& Ingredients, FText& OutReason,
		TArray<TPair<FName, int32>>* OutPaid = nullptr);
	void AwardCraftResearch(const FQRRecipeTableRow& Recipe);

	// Look up a UQRItemDefinition by id. Returns nullptr if missing.
	UQRItemDefinition* FindItemDefinition(FName ItemId) const;

	// Try to start the next queued recipe. On success sets CurrentRecipeId
	// + CurrentTaskTimeRemaining and consumes ingredients. On failure
	// fires OnFailed and pops the recipe from the queue.
	void StartNextRecipe();

	// Spawn outputs for the current recipe. Yield chances are rolled per output.
	void CompleteCurrentRecipe();

	// Try to consume the recipe's non-reusable ingredients from the
	// input source. Returns false if any can't be fully consumed (will
	// roll back partial consumption).
	bool ConsumeIngredients(const FQRRecipeTableRow& Recipe, FText& OutReason);

	// Walk the input source(s) and check every ingredient is available
	// in the required quantity. Reusable ingredients only need to exist,
	// not be consumed.
	bool HasAllIngredients(const FQRRecipeTableRow& Recipe, FText& OutReason) const;

	// How many of an item are available across the configured input source,
	// with and without what stands in for it.
	int32 CountAvailable(FName ItemId) const;
	int32 CountPlain(FName ItemId) const;

	// Take N of exactly this item from the input source. Returns the actual
	// count taken.
	int32 ConsumeFromInputs(FName ItemId, int32 Quantity);

	// Put N of an item back into the input source — rollback path when a
	// later ingredient fails to consume. Best-effort: logs anything that
	// couldn't be returned (e.g. unresolvable definition).
	void DepositToInputs(FName ItemId, int32 Quantity, float Spoil=0.f);

	// First missing ingredient for a recipe (NAME_None when craftable).
	// Public-facing via GetCurrentDemandItem below for hauler logic.
	FName FindFirstMissingIngredient(const FQRRecipeTableRow& Recipe, int32& OutMissingQty) const;

public:
	// How spoiled the food in the pot already was: the roast comes out no
	// fresher. Saved with the bench.
	float RoastSpoil=0.f;

	// What the task in hand was paid with, stand-ins included (a tusk for a
	// medium bone), for the save.
	void CapturePaid(TMap<FName, int32>& Out) const;
	void RestorePaid(const TMap<FName, int32>& In);

	// What this station's queue is actually stalled on right now — the
	// first missing ingredient of the head recipe. NAME_None when nothing
	// is queued or the head is craftable. Drives scarcity-aware hauling
	// instead of the old hardcoded RAW_METAL_SCRAP guess.
	UFUNCTION(BlueprintPure, Category = "Crafting")
	FName GetCurrentDemandItem(int32& OutMissingQty) const;

	// While an output is handed over: how its cartridges are loaded.
	FName GetOutputLoad() const { return OutputLoad; }
	// A new piece of what is being made here: a gun is empty, rounds know how
	// they were loaded, a dish remembers its raw foods.
	UQRItemInstance* NewOutput(UObject* Holder, const UQRItemDefinition* Def, int32 Quantity) const;
	// Whether there is any of that to say about Def (OnOverflow only names the item).
	bool OutputIsSpecial(const UQRItemDefinition* Def) const;
	// How the rounds of a recipe are loaded: LOAD_ROUGH, LOAD_MATCH or none.
	static FName LoadOfRecipe(FName RecipeId);

private:

	// Helpers for delivering an output (one item id + quantity). Load: how
	// cartridges are loaded (QRCartridgeRules.h), nothing for all else.
	void DeliverOutput(FName ItemId, int32 Quantity, TArray<FName>& OutDelivered, FName Load = NAME_None);

	void SetBlocker(const FText& Reason);
	void ClearBlocker();
};
