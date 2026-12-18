// Copyright Quiet Rift: Enigma
//
// Wreck and prop collision safety, plus the qr.DiagnoseWrecks console
// command (collision and material report for what is around the player).
//
// Character movement only collides with a mesh's SIMPLE collision (its
// UCX hulls or generated shapes), or with its render triangles when the
// mesh is set to "Use Complex As Simple". A mesh imported without either
// is walk-through even on a BlockAllDynamic component. That happens when
// UE 5.5+'s Interchange FBX importer runs with "auto generate collision"
// off: it then imports no collision at all, UCX hulls included.
// Tools/EditorScripts/qr_check_art_collision.py repairs the assets.
#pragma once

#include "CoreMinimal.h"

class UStaticMesh;
class UStaticMeshComponent;

namespace QRCollisionCheck
{
	// True when character movement collides with this mesh.
	bool BlocksPawns(const UStaticMesh* Mesh);

	// For a registered set-piece component that should block pawns: when
	// its mesh has no pawn collision, logs once per mesh, and a mesh no
	// larger than MaxFallbackCm (after scale) gets a bounds box so a pod or
	// a case cannot be walked through. Larger wrecks get no box (it would
	// seal their doorways); qr_check_art_collision.run() fixes the assets.
	// Returns true when the component blocks pawns afterwards.
	bool GuardPawnCollision(UStaticMeshComponent* C, double MaxFallbackCm = 450.0);
}
