// From QuietRiftEnigma: c++ -std=c++17 Tools/Tests/fauna_placement.cpp -o /tmp/qr_fauna && /tmp/qr_fauna
#include "../../Source/QuietRiftEnigma/Private/QRFaunaPlacement.h"
#include <cassert>
#include <cmath>

int main()
{
	// Ridgeback Grazer in the PIE warning. Its adult capsule is wider but
	// shorter than the initial ACharacter capsule.
	auto Grazer = FQRFaunaCapsule::FromBody(2.2f, 1.5f);
	assert(Grazer.HalfHeight == 75.0f && Grazer.Radius == 55.0f);
	Grazer.IncludeInitial(42.0f, 96.0f);
	assert(Grazer.LiftCm(1.0) == 101.0);
	assert(Grazer.Overlaps(114.0 * 114.0));
	assert(!Grazer.Overlaps(115.0 * 115.0));
	const auto Tiny = FQRFaunaCapsule::FromBody(0.1f, 0.1f);
	assert(Tiny.Radius <= Tiny.HalfHeight && Tiny.HalfHeight == 10.0f);
	auto Giant = FQRFaunaCapsule::FromBody(10.0f, 5.5f);
	Giant.IncludeInitial(42.0f, 96.0f);
	assert(Giant.LiftCm(1.0) == 280.0);
	assert(Giant.Overlaps(400.0 * 400.0));

	// Check both capsule sizes against the tangent plane up to the
	// wildlife movement limit of 50 degrees.
	for (int Angle = 0; Angle <= 50; ++Angle)
	{
		const double NormalZ = std::cos(Angle * 3.141592653589793 / 180.0);
		const double Z = Grazer.LiftCm(NormalZ);
		assert((Z - 96.0 + 42.0) * NormalZ > 42.0);
		assert((Z - 75.0 + 55.0) * NormalZ > 55.0);
		assert((Giant.LiftCm(NormalZ) - 275.0 + 250.0) * NormalZ > 250.0);
	}
}
