#pragma once

#include "CoreMinimal.h"

class UMaterialInstanceDynamic;
class UProceduralMeshComponent;
class USceneComponent;
class AActor;
class UTexture2D;

// Plain shapes for the prologue's cradles, its wrecked ship and its sky, put
// together in memory: many boxes become one mesh with one material, so a whole
// ring costs one draw. Stand-ins until the real models exist (ART_NEEDED.md).
namespace QRSceneShapes
{
	// White in sunlight out there, in cd/m2. Every lamp, star and sky of the
	// prologue's outside is a share of this, so one exposure fits them all.
	constexpr float WhiteNits = 80.f;
	constexpr float SunLux = 300.f;        // makes a white sheet facing the sun about that bright
	// The exposure (EV100) that shows WhiteNits * Share as white.
	inline float ExposureFor(float Share) { return FMath::Log2(FMath::Max(0.001f, WhiteNits * Share) / 1.2f); }

	struct FShape
	{
		TArray<FVector> Points, Normals;
		TArray<FVector2D> UV;
		TArray<int32> Corners;

		// Facing Out, whichever way round the corners are given.
		void Quad(const FVector& A, const FVector& B, const FVector& C, const FVector& D, const FVector& Out);
		void Box(const FVector& Middle, const FVector& Size, const FQuat& Turn = FQuat::Identity);
		// From A to B, square, Wide across.
		void Beam(const FVector& A, const FVector& B, double Wide);
		// A pipe or a cone along the line from A to B, open at both ends.
		void Pipe(const FVector& A, const FVector& B, double RadiusA, double RadiusB, int32 Sides, bool bSeenFromInside = false);
		// A ball, its picture wrapped round it (U = longitude, V = 0 at the top). bSeenFromInside: a sky.
		void Ball(const FVector& Middle, double Radius, int32 Rings, int32 Sides, bool bSeenFromInside = false);
		bool IsEmpty() const { return Corners.Num() == 0; }
	};

	// One component for one thing: Host's root when On is null. No collision, no shadow unless asked.
	UProceduralMeshComponent* Component(AActor* Host, USceneComponent* On, bool bShadow = false);
	// Adds the shape as the component's next piece with this material. Null materials leave the engine's grey.
	int32 Add(UProceduralMeshComponent* To, const FShape& What, UMaterialInstanceDynamic* Dye);

	// A surface that takes light.
	UMaterialInstanceDynamic* Paint(UObject* Outer, const FLinearColor& Tone);
	// A surface that gives its own light: Tone in cd/m2, times the picture when there is one.
	// bSeeThrough lets the picture's alpha (and Tone's) through. Null when the engine material is missing.
	UMaterialInstanceDynamic* Glow(UObject* Outer, const FLinearColor& Tone, UTexture2D* Picture = nullptr, bool bSeeThrough = false);
	void SetGlow(UMaterialInstanceDynamic* Of, const FLinearColor& Tone);

	// A picture worked out in memory. Into is used again when it has the same size.
	UTexture2D* Picture(UTexture2D* Into, int32 W, int32 H, const TArray<FLinearColor>& Pixels, bool bRepeat = true);
}
