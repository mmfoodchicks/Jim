#pragma once

// The surface start's rules (PROLOGUE_DESIGN.md 8): when the player wakes at
// the crash cradle, what the wake does second by second, where they may stand
// and when the game's title shows. No engine types: Tools/Tests/surface_wake.cpp
// runs this file as it is.
namespace QRSurfaceWake
{
	// ── When ─────────────────────────────────────────────────────
	// Only a new survival world asked for with Start=CrashPod. A loaded save
	// puts the player where they saved; creative keeps its own start.
	constexpr bool ShouldWake(bool bCrashPodOption, bool bCreative, bool bResumedSave)
	{
		return bCrashPodOption && !bCreative && !bResumedSave;
	}

	// The ship's codex entries follow the player down only when the ship was played.
	constexpr bool CarriesShipCodex(bool bShipPlayedOption, bool bResumedSave)
	{
		return bShipPlayedOption && !bResumedSave;
	}

	// ── The wake, in seconds since the loading screen lifted ─────
	constexpr float FadeInAt = 1.5f;        // black until here
	constexpr float FadeInSeconds = 4.0f;
	constexpr float GaspAt = 3.0f;          // the look unlocks
	constexpr float GroundLineAt = 4.0f;    // "Ground contact."
	constexpr float AliveLineAt = 5.5f;     // "Occupant: alive."
	constexpr float BeaconLineAt = 7.5f;    // "Beacon active."
	constexpr float FreeAt = 8.0f;          // every control back
	constexpr float RingFadeSeconds = 2.0f;
	constexpr float HintSeconds = 6.0f;     // move and look keys, for a player who skipped the ship

	// A loading screen that never lifts must not hold the wake, and so the controls, for ever.
	constexpr float RevealWaitLimit = 150.0f;

	constexpr bool Crossed(float Before, float After, float At) { return Before < At && After >= At; }
	constexpr bool MoveLocked(float T) { return T < FreeAt; }
	constexpr bool LookLocked(float T) { return T < GaspAt; }

	// Head back on the cradle's rest, eyes on the sky.
	constexpr float WakePitchDegrees = 48.0f;

	// ── Where to stand ───────────────────────────────────────────
	// Offsets from the cradle's origin in its own frame, centimetres, best first.
	// The torpor kit lies at (54, 94) and the lid at (-60, -260), so the first
	// choice is the open side between cradle and lid.
	constexpr int StandSpotCount = 5;
	constexpr double StandSpotX(int Index)
	{
		return Index == 0 ? -40.0 : (Index == 1 ? -60.0 : (Index == 2 ? -210.0 : (Index == 3 ? 210.0 : 0.0)));
	}
	constexpr double StandSpotY(int Index)
	{
		return Index == 0 ? -130.0 : (Index == 1 ? 150.0 : (Index == 2 ? 0.0 : (Index == 3 ? 0.0 : -190.0)));
	}
	// Flat enough to stand on: 20 degrees, the same limit the normal start uses.
	constexpr double MinGroundNormalZ = 0.94;

	// ── Title ────────────────────────────────────────────────────
	// Once per profile, in daylight, a few seconds after the player has the
	// controls. A wake before dawn waits for the sun.
	constexpr float TitleAfterFreeSeconds = 6.0f;
	constexpr float TitleSeconds = 7.2f;    // 1.6 s in, 4 s held, 1.6 s out
	constexpr bool Daylight(float Hour) { return Hour >= 6.0f && Hour < 18.0f; }
	constexpr bool TitleDue(bool bShownBefore, float SecondsFree, float Hour)
	{
		return !bShownBefore && SecondsFree >= TitleAfterFreeSeconds && Daylight(Hour);
	}
}
