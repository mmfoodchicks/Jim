#pragma once

#include "CoreMinimal.h"
#include "QRTypes.h"

class UQRItemDefinition;

/**
 * Runtime item catalog (2026-12-11).
 *
 * Every item the game names (recipes, harvest yields, loot, starter kits)
 * is normally a seeded UQRItemDefinition asset. When an id has no asset
 * yet -- the editor seeders weren't re-run after a pull -- the game used
 * to drop the item ("Nothing usable this time", "no item def ... entry
 * skipped"). The catalog closes that gap: UQRItemDefinition::FindById
 * falls back to Synthesize(), which builds a transient definition from
 *
 *   1. the built-in primitive table below (sticks, stones, fiber, cordage,
 *      knapped and hafted tools -- the survival bootstrap must never be
 *      missing), then
 *   2. the item's DT_Items_Master.csv row (name, category, notes), then
 *   3. the id itself ("MAT_FIBER_BUNDLE" -> "Fiber Bundle").
 *
 * A seeded asset always wins; the synthesized one only stands in. Its
 * mesh is the imported SM_<ItemId> static mesh when one exists anywhere
 * under /Game/Meshes. Game thread only.
 *
 * Numbers (2026-12-22): weight, volume, stack, grid size, wear, pack
 * capacity, protection and food value come from
 * Content/QuietRift/Data/DT_ItemStats.csv for seeded and synthesized items
 * alike. A row beats the asset; an empty cell leaves the asset's value. Edit
 * the file and restart: no reimport, no seeder.
 */
struct QRITEMS_API FQRItemSpec
{
	FName   Id;
	FString Name;
	FString Description;
	EQRItemCategory Category = EQRItemCategory::Resource;
	float   MassKg = 0.5f;
	int32   MaxStack = 20;
	float   MaxDurability = 0.0f;     // tools: > 0
	FString ToolTag;                  // "Tool.Knife" etc. (empty = none)
	FString DepotTag;                 // "Depot.Category.Wood" etc.
	bool    bTwoHanded = false;
	int32   GridW = 1;
	int32   GridH = 1;
	int32   LiquidCapacityML = 0;     // canteens
	FString MeshPath;                 // preferred world mesh (else SM_<Id> lookup)
};

class QRITEMS_API FQRItemCatalog
{
public:
	// Built-in spec, else one derived from the master CSV row, else null
	// (an id with no recognised prefix is treated as a typo, not an item).
	static bool GetSpec(FName ItemId, FQRItemSpec& Out);

	// A transient, rooted definition for an id with no seeded asset.
	// Cached: the same object comes back for the same id. Null only for
	// ids GetSpec rejects.
	static UQRItemDefinition* Synthesize(FName ItemId);

	// Writes the item's DT_ItemStats.csv row over Def. No row = no change.
	static void ApplyStats(UQRItemDefinition& Def);

	// The catalog's preferred mesh for an id (a Codex body named other than
	// SM_<ItemId>), or empty. Seeded assets without a WorldMesh fall back
	// to it in hand and on the ground.
	static FString PreferredMeshPath(FName ItemId);

	// "MAT_FIBER_BUNDLE" -> "Fiber Bundle" (prefix dropped, words capped).
	static FString PrettyName(FName ItemId);

	// Display name for any item id: the asset/catalog name when there is
	// one, else PrettyName. UI uses this instead of printing raw ids.
	static FText DisplayNameOf(FName ItemId);

	// Only show values authored in the master table.
	static FString Grade(FName ItemId);

	// Whether Synthesize() made this definition (no seeded asset).
	static bool IsSynthesized(const UQRItemDefinition* Def);
};
