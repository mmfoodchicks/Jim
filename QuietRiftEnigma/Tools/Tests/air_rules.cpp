// g++ -std=c++17 -Wall -Wextra -Wshadow Tools/Tests/air_rules.cpp -o /tmp/air && /tmp/air
#include <algorithm>
#include "../../Source/QuietRiftEnigma/Public/QRAirRules.h"
#include "../../Source/QuietRiftEnigma/Private/QRHazardRules.h"
#include "../../Source/QuietRiftEnigma/Private/QRWeatherRules.h"
#include "../../Source/QuietRiftEnigma/Public/QREdgeRules.h"
#include <cassert>
#include <cstdio>
#include <cstring>
using namespace QRAir;

namespace
{
	struct Run { double Told = -1., Hurt = -1., Over = -1.; float Health = 100.f; };

	// Someone stands in bad air for a while and then in clean air.
	Run Stand(float Drain, double Bad, double Total)
	{
		Run Out;
		FTold Told;
		float Breath = 100.f;
		for (double Now = 0.; Now < Total; Now += 1.)
		{
			const float Here = Now < Bad ? Drain : 0.f;
			const EWord Word = Next(Told, Breath, Here, Now);
			if (Word == EWord::Short && Out.Told < 0.) Out.Told = Now;
			if (Word == EWord::Back) Out.Over = Now;
			Breath = Here > 0.f ? std::max(0.f, Breath - Here) : std::min(100.f, Breath + 8.f);
			if (Breath < ChokeAt)
			{
				if (Out.Hurt < 0.) Out.Hurt = Now;
				Out.Health -= 2.f;
			}
		}
		return Out;
	}
}

int main()
{
	const float Storm = QRHazard::FoulAir * QRWeather::On(QRWeather::ESky::DustStorm, 1.f, 0.f, 0.f).Air;
	const float Vent = QRHazard::FoulAir * QRWeather::On(QRWeather::ESky::VentEruption, 1.f, 0.f, 1.f).Air;
	const float Rim = .5f * float(QREdge::Air(1.0));   // AQRCharacter::HazardBeltOxygenDrainPerSecond
	const float Room = QRHazard::FoulAir;

	// Told at least ten seconds before it hurts, everywhere; and once it is
	// over that is said, soon, and nothing hurts any more.
	for (const float Drain : {Storm, Vent, Rim, Room})
	{
		const Run Long = Stand(Drain, 400., 500.);
		assert(Long.Told >= 0. && Long.Hurt > 0. && Long.Hurt - Long.Told >= 10.);
		assert(Long.Over > 400. && Long.Over < 410.);
		const float After = Long.Health;
		assert(Stand(Drain, 400., 800.).Health == After);
		// Out of it at the first word: not a scratch.
		assert(Stand(Drain, Long.Told + 5., 500.).Health == 100.f);
	}
	// A short breath of dust says nothing at all.
	const Run Brief = Stand(Storm, 30., 200.);
	assert(Brief.Told < 0. && Brief.Over < 0. && Brief.Hurt < 0.);
	// A roof, or a respirator, and there is nothing to tell.
	assert(QRWeather::On(QRWeather::ESky::DustStorm, 1.f, 1.f, 0.f).Air == 0.f);
	assert(QRHazard::Breath({true, false, false}) == 0.f);

	// Not a stream of words: no more than one line in eight seconds.
	FTold Told;
	int Lines = 0;
	for (int S = 0; S < 80; ++S) Lines += Next(Told, 0.f, 1.f, double(S)) != EWord::Nothing;
	assert(Lines == 10);

	for (const EWord Word : {EWord::Short, EWord::Out, EWord::Back})
		for (const EFrom From : {EFrom::Room, EFrom::Dust, EFrom::Vents, EFrom::Rim})
			assert(std::strlen(Line(Word, From)) > 10);
	assert(!*Line(EWord::Nothing, EFrom::Room));
	std::puts("air_rules ok");
}
