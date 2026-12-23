// g++ -std=c++20 -Wall -Wextra -Werror -I../../Source/QuietRiftEnigma/Private land_rules.cpp -o /tmp/land_rules && /tmp/land_rules
#include "QRLandRules.h"
#include <cassert>
#include <cstdio>

int main()
{
	using namespace QRLand;
	// The share asked for, every vent inside its own square, the same every time.
	int Found = 0, All = 0;
	for (int X = -60; X < 60; ++X) for (int Y = -60; Y < 60; ++Y)
	{
		FVent A, B;
		++All;
		if (!InCell(X, Y, .4, A)) continue;
		++Found;
		assert(InCell(X, Y, .4, B) && A.X == B.X && A.Period == B.Period && A.Shift == B.Shift);
		assert(A.X > X * CellM && A.X < (X + 1) * CellM && A.Y > Y * CellM && A.Y < (Y + 1) * CellM);
		assert(A.Period >= 13. && A.Period <= 27. && A.Shift >= 0. && A.Shift <= A.Period);
		assert(InCell(X, Y, .9, B));   // more of them, never others
	}
	assert(std::fabs(double(Found) / All - .4) < .03);

	// Round a field they stand clear of the landmark and of each other's steam.
	for (int F = 0; F < 200; ++F)
	{
		FVent V[FieldVents];
		for (int I = 0; I < FieldVents; ++I)
		{
			V[I] = InField(F * 731., -F * 377., I);
			const double Out = std::hypot(V[I].X - F * 731., V[I].Y + F * 377.);
			assert(Out > FieldInM - .01 && Out < FieldOutM + .01);
		}
	}

	// Every round: quiet, a hiss long enough to walk clear, then the blast.
	FVent V;
	for (int I = 0; !InCell(I, 5, .5, V); ++I) {}
	EPhase Last = PhaseAt(V, 0.);
	double HissAt = -1., Quiet = 0., Hot = 0.;
	int Bursts = 0;
	for (double T = 0.; T < 600.; T += .05)
	{
		const EPhase Now = PhaseAt(V, T);
		if (Now == EPhase::Hiss && Last == EPhase::Quiet) HissAt = T;
		if (Now == EPhase::Burst && Last != EPhase::Burst)
		{
			assert(Last == EPhase::Hiss);
			if (HissAt >= 0.) { assert(T - HissAt > HissS - .1); ++Bursts; }
		}
		if (Now == EPhase::Quiet && Last != EPhase::Quiet) assert(Last == EPhase::Burst);
		(Now == EPhase::Burst ? Hot : Quiet) += .05;
		Last = Now;
	}
	assert(Bursts >= 21 && Bursts <= 47 && Quiet > Hot * 4.);
	assert(HissS * 3. > ReachM);                          // out of it at a walk before it blows
	assert(HarmPerSecond * BurstS > 30. && HarmPerSecond * BurstS < 60.);   // it hurts, it does not kill
	assert(HarmAt(1.) > 0. && HarmAt(ReachM) == 0.);
	assert(PhaseAt(V, -1.) <= EPhase::Burst);

	assert(Fade(0., IceM) == 1. && Fade(IceM, IceM) == 0. && Fade(IceM + 5., IceM) == 0.);
	assert(Fade(IceM * .8, IceM) > 0. && Fade(IceM * .8, IceM) < 1.);
	assert(IceCountryCold < IceCold * .5);

	// The map is wrong by a walk, not by a country, and wanders without jumping.
	double E0, N0, Far = 0.;
	Drift(0., E0, N0);
	for (double T = .1; T < 3600.; T += .1)
	{
		double E, N;
		Drift(T, E, N);
		assert(std::hypot(E - E0, N - N0) < 4.);
		Far = std::max(Far, std::hypot(E, N));
		E0 = E; N0 = N;
	}
	assert(Far > 100. && Far < DriftM * 1.5);
	int Lit = 0;
	for (int I = 0; I < 10000; ++I) Lit += DotLit(EPull::Some, I * .013);
	assert(Lit > 5500 && Lit < 8000);
	assert(DotLit(EPull::None, 3.) && !DotLit(EPull::Full, 3.));
	std::puts("land_rules: ok");
}
