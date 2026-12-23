#pragma once

#include "QRFootRules.h"
#include <algorithm>
#include <cmath>

// How far off a person can be heard, cm. One rule for the animals' ears, the
// raiders' and the meter on the player's HUD.
//
// Master GDD v1.5, Detection and Noise:
//   DetectScore = BaseNoise * StanceMult * SurfaceMult * EncumbranceMult * WeatherMult
// It gives the shape and no values: every number here is ours. The plain case
// (dirt, light pack, calm air) is what the animals heard before this rule:
// 1.6 m standing still, 2 m crawling, 4 m crouched, 10 m walking, 24 m running.
//
// No engine types: Tools/Tests/noise_rules.cpp runs this file as it is.
namespace QRNoiseRules
{
	// ── BaseNoise ────────────────────────────────────────────────
	constexpr float StillCm=160.f, WalkCm=1000.f, RunCm=2400.f;
	enum class EPace : unsigned char { Still, Walk, Run };
	// A loaded runner is slower than a rested walker with empty pockets, and
	// louder: sprinting counts as running at any speed.
	constexpr EPace PaceOf(float CmPerSecond, bool bSprinting)
	{
		return CmPerSecond<15.f ? EPace::Still : bSprinting || CmPerSecond>=450.f ? EPace::Run : EPace::Walk;
	}
	constexpr float Base(EPace Pace) { return Pace==EPace::Still ? StillCm : Pace==EPace::Walk ? WalkCm : RunCm; }

	// ── StanceMult ───────────────────────────────────────────────
	enum class EStance : unsigned char { Standing, Crouched, Prone, Riding, Count };
	constexpr float Stance(EStance S) { return S==EStance::Prone ? .2f : S==EStance::Crouched ? .4f : S==EStance::Riding ? 1.3f : 1.f; }
	// How much of the usual distance eyes pick them out from.
	constexpr float Shows(EStance S) { return S==EStance::Prone ? .3f : S==EStance::Crouched ? .5f : 1.f; }
	// Flat on the ground, against somebody who crouches: for the animals' own
	// rules, which know only the crouch (QRWildlifeEcology.h).
	constexpr float FlatterThanCrouched=.6f;

	// ── SurfaceMult ──────────────────────────────────────────────
	constexpr float Surface(QRFootRules::ESurface On)
	{
		using E=QRFootRules::ESurface;
		switch (On)
		{
		case E::Sand:
		case E::Snow:     return .8f;    // swallows a step
		case E::Leaves:
		case E::Wood:     return 1.1f;
		case E::Slush:    return 1.15f;
		case E::Gravel:   return 1.2f;
		case E::Glass:
		case E::Metal:    return 1.35f;  // the wreck's decks ring
		default:          return 1.f;    // dirt, concrete, unknown
		}
	}

	// ── EncumbranceMult ──────────────────────────────────────────
	// Share of what they can carry. Quiet up to half a pack, then it creaks.
	constexpr float Load(float Ratio) { return 1.f+.3f*std::clamp((Ratio-.5f)/.5f,0.f,1.f); }
	// A travois or sled scrapes along behind whoever pulls it. Share = how full
	// it is, below 0 = none.
	constexpr float Sled(float Share) { return Share<0.f ? 1.f : 1.3f+.4f*std::min(Share,1.f); }

	// ── WeatherMult ──────────────────────────────────────────────
	// Same order as EQRWeatherEvent. Wind, rain and rumble cover steps; the
	// quiet kinds of weather change nothing.
	enum class EWeather : unsigned char { None, DustStorm, AcidRain, VentEruption, HeatWave, IceFog, MagneticStorm };
	constexpr float Weather(EWeather Now, float Intensity)
	{
		const float Cover = Now==EWeather::DustStorm ? .5f : Now==EWeather::AcidRain ? .4f : Now==EWeather::VentEruption ? .3f : 0.f;
		return 1.f-Cover*std::clamp(Intensity,0.f,1.f);
	}

	// ── DetectScore ──────────────────────────────────────────────
	// Ground = Surface * Load * Sled * Weather: what does not change from one
	// moment to the next. Right beside it an animal notices anybody.
	constexpr float HeardAt(EPace Pace, EStance How, float Ground)
	{
		return Pace==EPace::Still ? StillCm : std::max(StillCm,Base(Pace)*Stance(How)*Ground);
	}

	// ── Raiders ──────────────────────────────────────────────────
	// They look as well as listen. Walking upright they pick somebody out at
	// their usual range; a crouch halves it, lying flat hides even more; running is heard beyond it, up to
	// the distance at which they would lose the trail again (half as far again).
	// Sight: how far eyes reach in this weather, 0..1. Ears do not mind.
	constexpr float Noticed(float LookCm, float HeardCm, EStance How, float Sight=1.f)
	{
		return std::max(LookCm*Sight*Shows(How),std::min(HeardCm,LookCm*1.5f));
	}

	// ── The meter ────────────────────────────────────────────────
	// 0 standing still, about a quarter crouched, half walking, three quarters
	// running, full for a shot. The ear works in ratios, so the bar does too.
	constexpr float FullCm=6000.f;
	inline float Level(float Cm)
	{
		return std::clamp(std::log(std::max(Cm,StillCm)/StillCm)/std::log(FullCm/StillCm),0.f,1.f);
	}
	// A shot or a blow stays on the meter for a moment. Display only: the
	// animals hear it once, when it happens.
	constexpr float BlowSeconds=1.5f;
	constexpr float AfterBlow(float BlowCm, float Seconds)
	{
		const float Left=1.f-std::clamp(Seconds/BlowSeconds,0.f,1.f);
		return BlowCm*Left*Left;
	}
}
