#pragma once

#include "CoreMinimal.h"

class AActor;
class USceneComponent;
class UStaticMesh;
class UStaticMeshComponent;
class UMaterialInterface;
class UParticleSystemComponent;

// Things put together at runtime from meshes of other packs: whatever size,
// axis and pivot a mesh was made with, it ends up as the box asked for.
namespace QRMeshFit
{
	// Fits a mesh into a box: its longest side runs along Along, its thinnest
	// along Face. Middle and both directions are in Parent's space (null = the
	// actor's root). No collision, no shadow of its own on the nav mesh.
	UStaticMeshComponent* Bar(AActor* Host, USceneComponent* Parent, UStaticMesh* Shape, const FVector& Middle,
		const FVector& Along, const FVector& Face, const FVector& LongWideThin);

	// Loads /Game/Pack/SM_Name from its package path; quiet when it is missing.
	UStaticMesh* Mesh(const TCHAR* PackagePath);
	UStaticMesh* Cube();

	// One flat colour (the engine's plain lit material).
	void Paint(UStaticMeshComponent* Part, const FLinearColor& Tone);

	// One of the Polar pack's emitters (mist, steam, sparks) fixed to On; runs
	// until somebody switches it off. Null while the pack is missing.
	UParticleSystemComponent* Emit(USceneComponent* On, const TCHAR* Name, const FVector& Where, const FRotator& Facing, double Size);
}
