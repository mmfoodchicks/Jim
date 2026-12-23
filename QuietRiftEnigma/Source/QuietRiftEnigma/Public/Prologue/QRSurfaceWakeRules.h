#pragma once

// The surface start's rules (PROLOGUE_DESIGN.md 8): when the player wakes in
// the crash cradle, what the wake does second by second, how the lid leaves,
// what is still to do outside, where they may stand, when the game's title
// shows and when the flares go up. No engine types: Tools/Tests/surface_wake.cpp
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

	// A save made before the wake's jobs were done finds them again, minus the lid:
	// the pod is an open wreck by then.
	constexpr bool ShouldResume(bool bCreative, bool bResumedSave, bool bWakeMissionDone)
	{
		return bResumedSave && !bCreative && !bWakeMissionDone;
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
	constexpr float LidLineAt = 7.5f;       // "Lid actuators failed. Use manual release."
	constexpr float HandleAt = 8.0f;        // the release glows and answers
	constexpr float RingFadeSeconds = 2.0f;
	constexpr float HintSeconds = 6.0f;     // move and look keys, for a player who skipped the ship

	// A loading screen that never lifts must not hold the wake, and so the controls, for ever.
	constexpr float RevealWaitLimit = 150.0f;

	constexpr bool Crossed(float Before, float After, float At) { return Before < At && After >= At; }
	constexpr bool CanPull(float T) { return T >= HandleAt; }
	constexpr bool LookLocked(float T) { return T < GaspAt; }

	// Head back on the cradle's rest, eyes on the sky.
	constexpr float WakePitchDegrees = 62.0f;
	// A head on a rest under a lid turns this far and no further.
	constexpr float HeadYawDegrees = 82.0f;
	constexpr float HeadPitchLow = -12.0f, HeadPitchHigh = 86.0f;
	// Once the lid is gone the player can lift their head over the rim.
	constexpr float OpenPitchLow = -35.0f;

	// ── The lid ──────────────────────────────────────────────────
	constexpr float PullSeconds = 0.35f;    // the handle comes down, then the charges fire
	constexpr float LidFlightSeconds = 1.5f;
	constexpr float LidArcCm = 330.0f;      // over the straight line from the pod to where it lies
	constexpr float LidTurns = 1.0f;        // whole turns on the way, so it lands as it lies
	constexpr float ClimbPromptAfter = 1.0f;   // a breath of open sky first
	constexpr float ClimbSeconds = 1.1f;

	constexpr float Clamp01(float V) { return V < 0.f ? 0.f : (V > 1.f ? 1.f : V); }
	// Fast off the frame, slower as it falls: how far along the line it is.
	constexpr float LidAlong(float T)
	{
		const float U = Clamp01(T / LidFlightSeconds);
		return U * (1.35f - 0.35f * U);
	}
	constexpr float LidLift(float T)
	{
		const float U = LidAlong(T);
		return 4.f * LidArcCm * U * (1.f - U);
	}
	constexpr float LidRollDegrees(float T) { return 360.f * LidTurns * LidAlong(T); }

	// ── What the crash did ───────────────────────────────────────
	constexpr float WakeHealth = 70.0f;     // and a shallow cut on the left forearm

	// What lies in the orange bag beside the pod. The canteen is on the player's
	// belt already (AQRGameMode::GiveStarterKit).
	struct FKitItem { const char* Id; int Count; };
	constexpr FKitItem KitItems[] = {{"MED_BANDAGE", 2}, {"FOD_MRE", 1}, {"EQP_MULTI_TOOL", 1}};

	// ── Still to do outside ──────────────────────────────────────
	// The kit first (the bandages are in it), then the arm, then the sun. Any
	// order counts; the list only says what comes next.
	enum class ETask { Kit, Bandage, Daylight, Done };
	constexpr ETask NextTask(bool bKit, bool bBleeding, bool bHasBandage, bool bDaylight)
	{
		if (bBleeding && bHasBandage) return ETask::Bandage;
		if (!bKit) return ETask::Kit;
		if (!bDaylight) return ETask::Daylight;
		return ETask::Done;   // a cut nobody has a bandage left for closes by itself
	}
	// Nothing here may hold the story up: whoever walks off or dawdles is through.
	constexpr double WalkedOffCm = 12000.0;
	constexpr float LongEnoughSeconds = 900.0f;
	constexpr bool Through(ETask Next, double FromPodCm, float SecondsOut)
	{
		return Next == ETask::Done || FromPodCm > WalkedOffCm || SecondsOut >= LongEnoughSeconds;
	}
	constexpr float EchoAfterKitSeconds = 20.0f;   // Okafor, remembered, when the cut is still open
	constexpr bool EchoDue(bool bShipPlayed, bool bSaid, bool bBleeding, float SecondsSinceKit)
	{
		return bShipPlayed && !bSaid && bBleeding && SecondsSinceKit >= EchoAfterKitSeconds;
	}

	// ── Daylight ─────────────────────────────────────────────────
	// The brightest open place near the pod: this many bearings, each at two
	// distances, judged by how many of the rays toward the sun nothing blocks.
	constexpr int SunBearings = 12;
	constexpr double SunRingCm[2] = {2800.0, 4200.0};
	constexpr int SunRays = 3;
	constexpr float SunRayDegrees[SunRays] = {8.f, 16.f, 28.f};   // the sun's height over the first game hour or so
	constexpr double SpotReachCm = 800.0;
	// Where the sun stands: the light's heading in AQRSkyManager turned about.
	constexpr float SunBearingDegrees(float DayProgress) { return 210.f + 360.f * DayProgress; }
	constexpr bool SunIsUp(float DayProgress) { return DayProgress >= 0.f && DayProgress < 0.5f; }
	// Open sky first, then toward the sun, then higher ground, then the nearer one.
	constexpr double SunSpotScore(int RaysFree, double TowardSun, double HigherCm, double AwayCm)
	{
		return RaysFree * 100.0 + TowardSun * 45.0 + (HigherCm < 0. ? 0. : (HigherCm > 600. ? 600. : HigherCm)) * 0.05 - AwayCm * 0.002;
	}
	// Any sunny place well away from the pod does as well as the one we found.
	constexpr double AwayFromPodCm = 1800.0;
	constexpr bool InDaylight(bool bSunUp, double FromPodCm, double FromSpotCm, int RaysFree)
	{
		return bSunUp && (FromSpotCm <= SpotReachCm || (FromPodCm >= AwayFromPodCm && RaysFree >= 2));
	}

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
	// Once per profile, when the player stands in the first light; whoever never
	// goes there still sees it, later, as long as it is day.
	constexpr float TitleAfterLightSeconds = 1.0f;
	constexpr float TitleAnywaySeconds = 240.0f;   // since climbing out
	constexpr float TitleSeconds = 7.2f;    // 1.6 s in, 4 s held, 1.6 s out
	constexpr bool Daylight(float Hour) { return Hour >= 6.0f && Hour < 18.0f; }
	constexpr bool TitleDue(bool bShownBefore, float SecondsInLight, float SecondsOut, float Hour)
	{
		return !bShownBefore && Daylight(Hour) && (SecondsInLight >= TitleAfterLightSeconds || SecondsOut >= TitleAnywaySeconds);
	}

	// ── The pod calls, and somebody answers ──────────────────────
	// Seconds after everything is done and the title is off the screen.
	constexpr float BeaconLineAt = 4.0f;    // "Beacon active."
	constexpr float LocatorLineAt = 6.0f;   // "Survivor locator transmitting."
	constexpr float PodFlareAt = 9.0f;
	constexpr float FirstAnswerAt = 17.0f;  // survivors nearby
	constexpr float SecondAnswerAt = 23.0f; // somebody a long way off
	constexpr float CallOverAt = 24.0f;
	// Far enough off to be somebody else, near enough to see over the trees.
	constexpr double AnswerNearestCm = 6000.0, AnswerFarthestCm = 90000.0;
	constexpr double AnswerAwayCm(double RealCm)
	{
		return RealCm < AnswerNearestCm ? AnswerNearestCm : (RealCm > AnswerFarthestCm ? AnswerFarthestCm : RealCm);
	}

	// ── A signal flare ───────────────────────────────────────────
	constexpr float FlareClimbSeconds = 3.4f;
	constexpr float FlareTopCm = 14000.0f;
	constexpr float FlareSinkCmPerSecond = 260.0f;   // under its little parachute
	constexpr float FlareBurnSeconds = 32.0f;        // from the launch
	constexpr float FlareHeightCm(float Age)
	{
		if (Age <= 0.f) return 0.f;
		if (Age < FlareClimbSeconds)
		{
			const float U = Age / FlareClimbSeconds;
			return FlareTopCm * U * (2.f - U);
		}
		return FlareTopCm - FlareSinkCmPerSecond * (Age - FlareClimbSeconds);
	}
	// 0..1: a spark on the way up, full at the top, guttering out in the last four seconds.
	constexpr float FlareGlow(float Age)
	{
		if (Age <= 0.f || Age >= FlareBurnSeconds) return 0.f;
		if (Age < FlareClimbSeconds) return 0.35f;
		return Clamp01((FlareBurnSeconds - Age) / 4.f);
	}
	// A flare half a kilometre off is drawn larger, so it is still a light and not a pixel.
	constexpr float FlareBodyCm(double FromViewerCm)
	{
		const double Size = FromViewerCm * 0.0032;
		return Size < 45. ? 45.f : (Size > 420. ? 420.f : float(Size));
	}
}
