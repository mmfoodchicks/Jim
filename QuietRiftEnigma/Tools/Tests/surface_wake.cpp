// Run from QuietRiftEnigma: g++ -std=c++20 -Wall -Wextra -Werror Tools/Tests/surface_wake.cpp -o /tmp/qr_wake && /tmp/qr_wake
#include "../../Source/QuietRiftEnigma/Public/Prologue/QRSurfaceWakeRules.h"
#include "../../Source/QuietRiftEnigma/Public/Prologue/QRPrologueRules.h"
#include "../../Source/QuietRiftEnigma/Public/QRWorldClock.h"
#include <cassert>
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

	// The order of the wake: black, light, look, three lines, then the controls.
	assert(FadeInAt < GaspAt && GaspAt < GroundLineAt && GroundLineAt < AliveLineAt);
	assert(AliveLineAt < BeaconLineAt && BeaconLineAt < FreeAt);
	assert(FadeInAt + FadeInSeconds <= FreeAt);   // never handed over still dark
	assert(FreeAt <= 10.0f);                      // short: this is a start, not a cut-scene

	// Locks: both at first, the look from the gasp, everything at FreeAt and after.
	assert(MoveLocked(0.f) && LookLocked(0.f));
	assert(MoveLocked(GaspAt) && !LookLocked(GaspAt));
	assert(!MoveLocked(FreeAt) && !LookLocked(FreeAt));
	assert(!MoveLocked(1000.f));

	// A beat fires once, on the frame that reaches it, however long the frame.
	assert(Crossed(0.f, FadeInAt, FadeInAt) && !Crossed(FadeInAt, FadeInAt + .1f, FadeInAt));
	int Fired = 0;
	float T = 0.f;
	for (int Frame = 0; Frame < 400; ++Frame)
	{
		const float Before = T;
		T += (Frame % 7 == 0) ? 0.9f : 0.016f;   // hitches included
		Fired += Crossed(Before, T, FadeInAt) + Crossed(Before, T, GaspAt) + Crossed(Before, T, GroundLineAt)
			+ Crossed(Before, T, AliveLineAt) + Crossed(Before, T, BeaconLineAt) + Crossed(Before, T, FreeAt);
	}
	assert(Fired == 6);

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

	// The title: once, in daylight, after the player has had the controls a moment.
	assert(!TitleDue(true, 100.f, 12.f));
	assert(!TitleDue(false, TitleAfterFreeSeconds - .1f, 12.f));
	assert(TitleDue(false, TitleAfterFreeSeconds, 12.f));
	assert(!TitleDue(false, 100.f, 0.f) && !TitleDue(false, 100.f, 5.9f));   // a night wake waits
	assert(TitleDue(false, 100.f, 6.f) && !TitleDue(false, 100.f, 18.f));
	// A new world starts at dawn: the title comes as soon as the player is free.
	assert(TitleDue(false, TitleAfterFreeSeconds, QRWorldClock::HourOfDay((FreeAt + TitleAfterFreeSeconds) / 1200.f)));
	assert(RevealWaitLimit >= 60.f);

	std::printf("surface wake rules: OK\n");
	return 0;
}
