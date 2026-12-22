#pragma once

#include "CoreMinimal.h"
#include "QRSaveTypes.h"

class UQRInventoryComponent;
class UQRSurvivalComponent;
class UQRResearchComponent;
class UQRLeaderComponent;
class UQRColonyStateComponent;
class UQRItemDefinition;
class UQRItemInstance;

/**
 * One place that knows how to turn live component state into save structs
 * and back. QuickSave used to hand-copy fields in AQRGameMode, which is how
 * research, armour slots, injuries, and grid positions all silently fell
 * out of the save — each new system needed someone to remember to extend
 * the copy code. Now a system is saved iff it has a Capture/Apply pair
 * here, and the GameMode just calls through.
 *
 * All functions are static and server-side; call only with authority.
 */
struct QRSAVENET_API FQRSaveSnapshot
{
	static void CaptureWorkOrders(const FQRWorkOrders& Orders,FQRGameSaveData& Out);
	static void ApplyWorkOrders(FQRWorkOrders& Orders,const FQRGameSaveData& Data);
	// Leader directive standing (UQRMissionDirector::DirectiveStates).
	static void CaptureDirectives(const TArray<FQRDirectiveSaveData>& States,FQRGameSaveData& Out);
	static void ApplyDirectives(TArray<FQRDirectiveSaveData>& States,const FQRGameSaveData& Data);

	// Farm bed contamination (v16). The game module reads and writes the
	// beds; these keep the saved rows inside their ranges.
	static void CapturePlotHygiene(const TArray<FQRPlotHygieneSaveData>& Beds,FQRGameSaveData& Out);
	static void ApplyPlotHygiene(TArray<FQRPlotHygieneSaveData>& Beds,const FQRGameSaveData& Data);

	// ── Inventory ────────────────────────────────────────────────
	// Captures every grid item with its placement, plus the 7 equip slots
	// (hand / offhand / helm / chest / legs / rig / backpack) tagged with
	// EQRSavedEquipSlot. Legacy HandSlot/bHasHandSlot mirrors are still
	// written so pre-v2 readers keep working.
	static void CaptureInventory(const UQRInventoryComponent* Inv, FQRInventorySaveData& Out);

	// Wipes the live inventory and rebuilds it from Data. Restore order:
	// containers first (so their grids exist), then armour, then hands,
	// then loose items — auto-placed on add, then moved to their saved
	// cells (two passes, so an interim auto-placement squatting on another
	// item's saved cell gets evicted by the second pass).
	static void ApplyInventory(UQRInventoryComponent* Inv, const FQRInventorySaveData& Data);

	// ── Survival vitals + injuries ───────────────────────────────
	static void CaptureSurvival(const UQRSurvivalComponent* Surv, FQRSurvivorSaveData& Out);
	static void ApplySurvival(UQRSurvivalComponent* Surv, const FQRSurvivorSaveData& Data);
	// v16. A colonist's health and wounds; they have no other vitals. An
	// older save leaves them whole.
	static void CaptureWounds(const UQRSurvivalComponent* Surv, FQRNPCSaveData& Out);
	static void ApplyWounds(UQRSurvivalComponent* Surv, const FQRNPCSaveData& Data);

	// ── Research / tech tree / codex ─────────────────────────────
	static void CaptureResearch(const UQRResearchComponent* Research, FQRResearchSaveData& Out);
	static void ApplyResearch(UQRResearchComponent* Research, const FQRResearchSaveData& Data);

	// v11. Preserve the worker's craft independently of job changes and leadership duty.
	static void CaptureCareer(EQRNPCRole Role,const FQRColonistCareer& Career,FQRNPCSaveData& Out);
	static void ApplyCareer(EQRNPCRole& Role,FQRColonistCareer& Career,const FQRNPCSaveData& Data);

	// v14. An NPC's look: outfit family, colour seed and body type. The
	// game module's FQRNPCAppearance is passed in parts (module rule).
	static void CaptureAppearance(FName Preset, int32 Seed, EQRBodyType Body, FQRNPCSaveData& Out);
	// False when the save holds no look (older save): let the NPC pick.
	static bool ApplyAppearance(FName& Preset, int32& Seed, EQRBodyType& Body, const FQRNPCSaveData& Data);
	static void CaptureColony(const UQRColonyStateComponent* State,FQRGameSaveData& Out);
	static void ApplyColony(UQRColonyStateComponent* State,const FQRGameSaveData& Data);

	// ── Leader (save v6: the colony leader on the GameState) ─────
	// Stats, the issue-escalation FSM and its blocker. Directives and
	// conditions are transient (re-raised by the GameMode's blocker feed).
	static void CaptureLeader(const UQRLeaderComponent* Leader, FQRLeaderSaveData& Out);
	static void ApplyLeader(UQRLeaderComponent* Leader, const FQRLeaderSaveData& Data);

	// ── Item definition resolution ───────────────────────────────
	// ItemId -> UQRItemDefinition. Definitions live in nested buckets under
	// /Game/QuietRift/Data/Items/<Bucket>/<Id>, so a root-path LoadObject
	// (the old GameMode approach) missed everything seeded by the arsenal /
	// item scripts. This scans the asset registry once and caches.
	static UQRItemDefinition* ResolveItemDefinition(FName ItemId);

private:
	static FQRItemSaveData CaptureOne(const UQRItemInstance* Inst, EQRSavedEquipSlot EquipSlot);
	// Applies the per-instance fields (durability, spoil, guid, ...) that
	// ForceAddByDefinition's fresh instance doesn't carry.
	static void ApplyInstanceFields(UQRItemInstance* Inst, const FQRItemSaveData& Saved);
};
