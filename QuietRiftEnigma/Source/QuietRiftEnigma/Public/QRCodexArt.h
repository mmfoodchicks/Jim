#pragma once

#include "CoreMinimal.h"

class UStaticMesh;
struct FSoftObjectPath;

/**
 * Codex's source art packs (Art/Forest/Shelf01-04, Art/Crash/...), imported
 * by qr_import_art_packs.py as /Game/Meshes/<Bucket>/SM_QR_<Name>.
 *
 * Console variable qr.CodexArt: 1 (default) prefers them wherever code has
 * a slot for them; 0 keeps the older meshes everywhere, for comparison.
 * Set it before starting a game -- dressing that was already built keeps
 * what it chose. In co-op the host decides the replicated pieces (wreck
 * sets, harvestable bodies); the clearing props, creek banks and hero
 * wreck hulls are chosen per machine, so keep it the same everywhere.
 */
namespace QRCodexArt
{
	QUIETRIFTENIGMA_API bool Enabled();

	// /Game/Meshes/<Bucket>/SM_QR_<Name>, or null when switched off or not
	// imported. Callers keep their older mesh as the fallback.
	// bIgnoreSwitch: building from the host's replicated choice (Ring B,
	// Bore Eight, harvestable bodies) -- a client follows the host, not
	// its own qr.CodexArt, so collision matches on every machine.
	QUIETRIFTENIGMA_API UStaticMesh* Mesh(const TCHAR* Bucket, const TCHAR* Name, bool bIgnoreSwitch = false);

	// True for an SM_QR_* asset (biome palettes mix them with catalog meshes).
	QUIETRIFTENIGMA_API bool IsCodexAsset(const FSoftObjectPath& Path);
}
