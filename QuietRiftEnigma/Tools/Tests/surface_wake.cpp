// Run from QuietRiftEnigma: g++ -std=c++20 -Wall -Wextra -Werror Tools/Tests/surface_wake.cpp -o /tmp/qr_wake && /tmp/qr_wake
#include "../../Source/QuietRiftEnigma/Public/Prologue/QRSurfaceWakeRules.h"
#include "../../Source/QuietRiftEnigma/Public/Prologue/QRPrologueRules.h"
#include "../../Source/QuietRiftEnigma/Public/QRWorldClock.h"
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <string>

using namespace QRSurfaceWake;

int main()
{
	// Only a new survival world that asked for the pod wakes there.
	assert(ShouldWake(true, false, false));
	assert(!ShouldWake(false, false, false));   // the option is missing: today's start
	assert(!ShouldWake(true, true, false));     // creative
	assert(!ShouldWake(true, false, true));     // a loaded save
	assert(CarriesShipCodex(true, false) && !CarriesShipCodex(false, false) && !CarriesShipCodex(true, true));

	// The ship's hand-off asks for the pod; Prologue=1 only when the ship was played.
	const std::string Played = QRPrologueRules::HandoffOptions(false, true, false);
	const std::string Skipped = QRPrologueRules::HandoffOptions(false, false, true);
	assert(Played.find("Start=CrashPod") != std::string::npos && Played.find("Prologue=1") != std::string::npos);
	assert(Skipped.find("Start=CrashPod") != std::string::npos && Skipped.find("Prologue=1") == std::string::npos);
	assert(Skipped.find("QRStart=New") != std::string::npos && Skipped.rfind("?listen") == Skipped.size() - 7);
	assert(QRPrologueRules::HandoffOptions(true, false, false).find("Mode=Creative") == 0);

	// The order of the wake: black, light, look, three lines, then the release answers.
	assert(FadeInAt < GaspAt && GaspAt < GroundLineAt && GroundLineAt < AliveLineAt);
	assert(AliveLineAt < LidLineAt && LidLineAt < HandleAt);
	assert(FadeInAt + FadeInSeconds <= HandleAt);   // never asked for anything in the dark
	assert(HandleAt <= 10.0f);                      // short: this is a start, not a cut-scene

	// The look comes with the gasp, the release with its glow, and it waits for the player.
	assert(LookLocked(0.f) && !LookLocked(GaspAt));
	assert(!CanPull(0.f) && !CanPull(HandleAt - .01f) && CanPull(HandleAt) && CanPull(1000.f));
	assert(WakePitchDegrees < HeadPitchHigh && WakePitchDegrees > HeadPitchLow && OpenPitchLow < HeadPitchLow);

	// A beat fires once, on the frame that reaches it, however long the frame.
	assert(Crossed(0.f, FadeInAt, FadeInAt) && !Crossed(FadeInAt, FadeInAt + .1f, FadeInAt));
	int Fired = 0;
	float T = 0.f;
	for (int Frame = 0; Frame < 400; ++Frame)
	{
		const float Before = T;
		T += (Frame % 7 == 0) ? 0.9f : 0.016f;   // hitches included
		Fired += Crossed(Before, T, FadeInAt) + Crossed(Before, T, GaspAt) + Crossed(Before, T, GroundLineAt)
			+ Crossed(Before, T, AliveLineAt) + Crossed(Before, T, LidLineAt) + Crossed(Before, T, HandleAt);
	}
	assert(Fired == 6);

	// The lid starts where it was bolted, never turns back, lands where it lies,
	// and is down before anybody can have climbed out.
	assert(LidAlong(0.f) == 0.f && std::fabs(LidAlong(LidFlightSeconds) - 1.f) < 1e-5f && LidAlong(9.f) == LidAlong(LidFlightSeconds));
	assert(LidLift(0.f) == 0.f && std::fabs(LidLift(LidFlightSeconds)) < 0.01f);
	float Highest = 0.f;
	for (float S = 0.05f; S <= LidFlightSeconds; S += 0.05f)
	{
		assert(LidAlong(S) > LidAlong(S - 0.05f) - 1e-6f);
		Highest = std::max(Highest, LidLift(S));
	}
	assert(Highest > 0.98f * LidArcCm && Highest <= LidArcCm + 0.01f);
	assert(LidLift(0.1f) > 60.f);   // off the face at once: the eye lies 3 cm under it
	assert(std::fabs(std::fmod(LidRollDegrees(LidFlightSeconds), 360.f)) < 0.01f);
	assert(ClimbPromptAfter + ClimbSeconds > LidFlightSeconds);

	// A save from the first minutes finds what is left; a later one, or creative, nothing.
	assert(ShouldResume(false, true, false));
	assert(!ShouldResume(false, true, true) && !ShouldResume(true, true, false) && !ShouldResume(false, false, false));
	for (int Bits = 0; Bits < 16; ++Bits)   // never a wake and its remains together
		assert(!(ShouldWake(Bits & 1, Bits & 2, Bits & 4) && ShouldResume(Bits & 2, Bits & 4, Bits & 8)));

	// What comes next outside. The bandages are in the kit, so the kit is named first.
	assert(NextTask(false, true, false, false) == ETask::Kit);
	assert(NextTask(true, true, true, false) == ETask::Bandage);
	assert(NextTask(true, true, true, true) == ETask::Bandage);
	assert(NextTask(true, false, true, false) == ETask::Daylight);
	assert(NextTask(true, false, true, true) == ETask::Done);
	assert(NextTask(false, false, false, true) == ETask::Kit);
	assert(NextTask(true, true, false, true) == ETask::Done);    // bandages thrown away: it closes by itself
	assert(NextTask(false, true, true, true) == ETask::Bandage); // one made by hand does as well
	// Nothing here can hold the story up.
	assert(!Through(ETask::Kit, 3000., 60.f) && Through(ETask::Done, 0., 0.f));
	assert(Through(ETask::Kit, WalkedOffCm + 1., 0.f) && Through(ETask::Bandage, 0., LongEnoughSeconds));
	assert(WalkedOffCm > SunRingCm[1] * 1.5);   // going to the light is not walking off

	// Okafor's line: only for who met her, once, twenty seconds after the kit.
	assert(EchoDue(true, false, true, EchoAfterKitSeconds) && !EchoDue(true, false, true, 5.f));
	assert(!EchoDue(false, false, true, 99.f) && !EchoDue(true, true, true, 99.f) && !EchoDue(true, false, false, 99.f));

	// The kit: something to dress a wound with, something to eat, nothing twice.
	bool bBandage = false, bFood = false;
	for (const FKitItem& Item : KitItems)
	{
		assert(Item.Count > 0);
		bBandage = bBandage || std::string(Item.Id) == "MED_BANDAGE";
		bFood = bFood || std::string(Item.Id).rfind("FOD_", 0) == 0;
	}
	assert(bBandage && bFood);

	// Daylight. The sun is up for the first half of a day, and climbs out of 210 degrees.
	assert(SunIsUp(0.f) && SunIsUp(.49f) && !SunIsUp(.5f) && !SunIsUp(.99f));
	assert(SunBearingDegrees(0.f) == 210.f);
	assert(InDaylight(true, 2800., 0., 0));                 // the place it points to
	assert(InDaylight(true, 5000., 9000., 2));              // any other sunny one
	assert(!InDaylight(true, 5000., 9000., 1));             // under the trees
	assert(!InDaylight(true, 100., 2700., 3));              // still at the pod
	assert(!InDaylight(false, 2800., 0., 3));               // before dawn
	for (const double Ring : SunRingCm) assert(Ring - SpotReachCm > AwayFromPodCm);   // the pod is never in the light already
	assert(SunSpotScore(3, -1., 0., SunRingCm[1]) > SunSpotScore(2, 1., 0., SunRingCm[0]) - 1.);   // open sky counts most
	assert(SunSpotScore(3, 1., 0., SunRingCm[0]) > SunSpotScore(3, -1., 300., SunRingCm[0]));
	assert(SunSpotScore(3, 1., 0., SunRingCm[0]) > SunSpotScore(3, 1., 0., SunRingCm[1]));

	// The pod calls after the title, and the answers come from outside the clearing.
	assert(BeaconLineAt < LocatorLineAt && LocatorLineAt < PodFlareAt && PodFlareAt < FirstAnswerAt);
	assert(FirstAnswerAt < SecondAnswerAt && SecondAnswerAt < CallOverAt);
	assert(FirstAnswerAt - PodFlareAt > FlareClimbSeconds);   // they answer what they saw
	assert(AnswerAwayCm(10.) == AnswerNearestCm && AnswerAwayCm(1e9) == AnswerFarthestCm && AnswerAwayCm(20000.) == 20000.);

	// A flare: up, then down, never into the ground before it is out.
	assert(FlareHeightCm(0.f) == 0.f && std::fabs(FlareHeightCm(FlareClimbSeconds) - FlareTopCm) < 1.f);
	for (float S = 0.1f; S < FlareBurnSeconds; S += 0.1f)
	{
		assert(FlareHeightCm(S) > 0.f && FlareGlow(S) >= 0.f && FlareGlow(S) <= 1.f);
		if (S < FlareClimbSeconds - 0.1f) assert(FlareHeightCm(S) > FlareHeightCm(S - 0.1f));
	}
	assert(FlareHeightCm(FlareBurnSeconds) > 5000.f && FlareGlow(FlareBurnSeconds) == 0.f && FlareGlow(10.f) == 1.f);
	assert(FlareBodyCm(1000.) < FlareBodyCm(50000.) && FlareBodyCm(1e7) == FlareBodyCm(2e7));

	// Standing places: distinct, off the cradle itself, clear of the kit.
	for (int A = 0; A < StandSpotCount; ++A)
	{
		const double X = StandSpotX(A), Y = StandSpotY(A);
		assert(X * X + Y * Y >= 120.0 * 120.0);
		const double KitX = X - 54.0, KitY = Y - 94.0;
		assert(KitX * KitX + KitY * KitY >= 90.0 * 90.0);
		for (int B = A + 1; B < StandSpotCount; ++B)
		{
			assert(StandSpotX(A) != StandSpotX(B) || StandSpotY(A) != StandSpotY(B));
		}
	}
	assert(MinGroundNormalZ > 0.93 && MinGroundNormalZ < 0.95);   // cos 20 deg

	// The title: once, in daylight, for whoever stands in it, or later for whoever never does.
	assert(!TitleDue(true, 100.f, 100.f, 12.f));
	assert(!TitleDue(false, -1.f, 60.f, 12.f));
	assert(TitleDue(false, TitleAfterLightSeconds, 30.f, 12.f));
	assert(TitleDue(false, -1.f, TitleAnywaySeconds, 12.f));
	assert(!TitleDue(false, 100.f, 999.f, 0.f) && !TitleDue(false, 100.f, 999.f, 5.9f));   // by night it waits
	assert(TitleDue(false, 100.f, 100.f, 6.f) && !TitleDue(false, 100.f, 100.f, 18.f));
	// A new world starts at dawn: nothing keeps the player waiting for it.
	assert(TitleDue(false, TitleAfterLightSeconds, 30.f, QRWorldClock::HourOfDay((HandleAt + 30.f) / 1200.f)));
	assert(RevealWaitLimit >= 60.f);

	std::printf("surface wake rules: OK\n");
	return 0;
}
