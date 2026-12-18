// Copyright Quiet Rift: Enigma
//
// Which way a skeletal mesh faces, read from its own reference pose, plus
// the qr.DebugLocomotion overlay. Used by wildlife (and so the colony dog),
// villagers and raiders: every body that turns its actor toward travel and
// plays single-node clips.
#pragma once

#include "CoreMinimal.h"

class AActor;
class USkeletalMesh;
class USkeletalMeshComponent;

namespace QRMeshFacing
{
	// The mesh-relative yaw (degrees) that turns this mesh's authored
	// forward onto the actor's +X. Read once per mesh from the reference
	// pose: toes ahead of the feet, or else the head ahead of the pelvis.
	// Returns false when the skeleton gives no clear answer; the caller
	// keeps its own default. Logs [QRFacing] the first time per mesh.
	bool ForwardYaw(const USkeletalMesh* Mesh, float& OutYaw);

	// Applies ForwardYaw to the component's relative yaw, or Fallback when
	// the skeleton gives no answer. Returns the yaw it set.
	float Apply(USkeletalMeshComponent* Mesh, float Fallback);

	// qr.DebugLocomotion 1: velocity (green), actor forward (blue), mesh
	// forward (yellow) and the clip with its rate over the body.
	bool DebugEnabled();
	void DrawDebug(const AActor* Actor, const USkeletalMeshComponent* Mesh,
		const FString& Clip, float Rate, const FString& State);
}
