#pragma once

// Body dimensions are metres. Both CharacterMovement and spawn transforms
// use centimetres and measure from the centre of a vertical capsule.
struct FQRFaunaCapsule
{
	float Radius;
	float HalfHeight;

	static FQRFaunaCapsule FromBody(float LengthM, float HeightM)
	{
		const float Half = HeightM > 0.2f ? HeightM * 50.0f : 10.0f;
		const float R = LengthM > 0.4f ? LengthM * 25.0f : 10.0f;
		return {R < Half - 1.0f ? R : Half - 1.0f, Half};
	}

	// SpawnActor tests the class capsule. BeginPlay then resizes it.
	// Make room for both before asking the engine to place the character.
	void IncludeInitial(float InitialRadius, float InitialHalfHeight)
	{
		if (InitialRadius > Radius) Radius = InitialRadius;
		if (InitialHalfHeight > HalfHeight) HalfHeight = InitialHalfHeight;
	}

	// On a walkable slope, the centre of the bottom hemisphere needs
	// Radius / NormalZ of vertical clearance from the plane below it.
	double LiftCm(double NormalZ) const
	{
		return HalfHeight + Radius * (1.0 / NormalZ - 1.0) + 5.0;
	}

	bool Overlaps(double DistanceSquaredXY) const
	{
		const float Spacing = 2.0f * Radius + 5.0f;
		return DistanceSquaredXY < Spacing * Spacing;
	}
};
