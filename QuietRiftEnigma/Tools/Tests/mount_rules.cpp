#include "../../Source/QuietRiftEnigma/Public/Wildlife/QRMountRules.h"
#include <cassert>
#include <cmath>
#include <cstdio>

int main()
{
	using namespace QRMountRules;

	// Feeding: the first feed counts, then one per MinCareHours.
	assert(CareCounts(0, false));
	assert(!CareCounts(1, true));
	assert(CareCounts(MinCareHours, true));

	// Approach: a wild mount lets only a crouched person with fodder near.
	assert(!Tolerates(false, 0, false, true, 100, false, false));
	assert(!Tolerates(false, 0, true, false, 100, false, false));
	assert(Tolerates(false, 0, true, true, 100, false, false));
	assert(Tolerates(false, 1, false, false, 300, false, false));
	assert(!Tolerates(false, 1, true, true, 600, false, false));
	assert(Tolerates(true, 5, false, false, 600, false, false));
	assert(!Tolerates(true, 5, true, true, 0, true, false));
	assert(!Tolerates(true, 5, true, true, 0, false, true));

	// Load: free up to capacity, 1.9 at double and beyond.
	assert(Encumbrance(100, 120) == 1.0);
	assert(std::fabs(Encumbrance(180, 120) - 1.45) < 1e-9);
	assert(std::fabs(Encumbrance(500, 120) - 1.9) < 1e-9);
	assert(Encumbrance(10, 0) == 1.9);
	assert(Speed(EPace::Stand, 400, 880, 1) == 0);
	assert(Speed(EPace::Run, 400, 880, 1) == 880);
	assert(Speed(EPace::Run, 400, 880, 1.9) < 880 * .7 && Speed(EPace::Run, 400, 880, 1.9) > 400);

	// Stamina: a run empties it, the mount is winded until a quarter is back.
	FStamina S;
	double T = 0;
	while (Pace(true, true, S.bWinded) == EPace::Run && T < 600)
	{
		S = StepStamina(S, EPace::Run, .1, 100, 4, 6, 1);
		T += .1;
	}
	assert(S.bWinded && S.Value == 0 && T > 20 && T < 30);
	assert(Pace(true, true, S.bWinded) == EPace::Walk);
	S = StepStamina(S, EPace::Walk, 5, 100, 4, 6, 1);
	assert(S.bWinded && S.Value == 15);
	S = StepStamina(S, EPace::Stand, 2, 100, 4, 6, 1);
	assert(!S.bWinded && S.Value == 27);
	assert(Pace(true, true, S.bWinded) == EPace::Run);
	assert(Pace(false, true, false) == EPace::Stand);
	// A loaded mount tires sooner, and stamina never leaves 0..Max.
	FStamina Heavy = StepStamina({}, EPace::Run, 1, 100, 4, 6, 1.9);
	assert(Heavy.Value < StepStamina({}, EPace::Run, 1, 100, 4, 6, 1).Value);
	assert(StepStamina({}, EPace::Stand, 99, 100, 4, 6, 1).Value == 100);

	// Stress: closer and louder is worse; a hit always registers.
	assert(NoiseStress(0, 2400, true) == 30);
	assert(NoiseStress(2400, 2400, true) == 0);
	assert(NoiseStress(600, 2400, true) > NoiseStress(600, 2400, false));
	assert(NoiseStress(100, 0, true) == 0);
	assert(DamageStress(0, 200) == 0);
	assert(DamageStress(10, 200) == 18);
	assert(DamageStress(500, 200) == 60);

	// Panic starts at the threshold and holds until calm.
	assert(!Panicking(false, 84, 85));
	assert(Panicking(false, 85, 85));
	assert(Panicking(true, 60, 85));
	assert(!Panicking(true, 44, 85));
	// Three close shots do not panic a rested mount. Six do.
	double Stress = 0;
	for (int I = 0; I < 3; ++I) Stress += NoiseStress(200, 2400, true);
	assert(!Panicking(false, Stress, 85));
	for (int I = 0; I < 3; ++I) Stress += NoiseStress(200, 2400, true);
	assert(Panicking(false, Stress, 85));

	// Steering: stick axes turn with the view and never exceed length 1.
	FVec2 V = Steer(1, 0, 1, 0);
	assert(V.X == 1 && V.Y == 0);
	V = Steer(1, 0, 0, 1);
	assert(std::fabs(V.X) < 1e-9 && V.Y == 1);
	V = Steer(0, 1, 1, 0);
	assert(V.X == 0 && V.Y == 1);
	V = Steer(1, 1, 1, 0);
	assert(std::fabs(V.X * V.X + V.Y * V.Y - 1) < 1e-9);
	V = Steer(.05, 0, 1, 0);
	assert(V.X == 0 && V.Y == 0);

	assert(DismountAngles[0] == 90 && DismountAngles[DismountAngleCount - 1] == 0);
	std::puts("Mount feeding, approach, load, stamina, stress, panic and steering checks passed.");
}
