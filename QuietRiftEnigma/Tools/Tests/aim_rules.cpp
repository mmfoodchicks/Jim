// g++ -std=c++20 -Wall -Wextra -Werror aim_rules.cpp -o /tmp/aim && /tmp/aim
#include "../../Source/QuietRiftEnigma/Public/QRAimRules.h"
#include "../../Source/QRCombatThreat/Public/QRArmoryRules.h"
#include <cstdio>
#include <initializer_list>

using namespace QRAimRules;

static bool Near(float A, float B, float Eps = 0.01f) { return (A > B ? A - B : B - A) < Eps; }

int main()
{
	// Both sight points of every gun sit on the middle of the view.
	for (const char* Id : { "WPN_SMG_COMPACT", "WPN_CARBINE", "WPN_LONGRANGE_SNIPER", "WPN_DMR", "WPN_PUMP_SHOTGUN",
		"WPN_BOLT_SNIPER", "WPN_SERVICE_PISTOL", "WPN_CROSSBOW" })
	{
		FSight Sight;
		if (!SightFor(Id, Sight)) { std::printf("no sights: %s\n", Id); return 1; }
		const FHold Hold = HoldFor(Sight);
		float X = 0.0f, Z = 0.0f;
		ToEye(Hold, Sight.RearX, Sight.RearZ, X, Z);
		if (!Near(X, Sight.EyeBack) || !Near(Z, 0.0f)) { std::printf("rear off: %s %f %f\n", Id, X, Z); return 1; }
		ToEye(Hold, Sight.FrontX, Sight.FrontZ, X, Z);
		if (!Near(Z, 0.0f) || X <= Sight.EyeBack) { std::printf("front off: %s %f %f\n", Id, X, Z); return 1; }
		// The gun may tilt a little to get there, never visibly point elsewhere.
		if (Hold.Pitch > 5.0f || Hold.Pitch < -5.0f) { std::printf("tilt: %s %f\n", Id, Hold.Pitch); return 1; }
		// Every gun the armory can fit parts to has a place at the eye.
		if (QRArmoryRules::GunFor(Id).Slots == 0) return 1;
	}
	FSight None; FHold Raised;
	if (SightFor("WPN_RECURVE_BOW", None) || SightFor("WPN_DAGGER_CRUDE", None)) return 1;
	static_assert(GuardStops("WPN_DAGGER_CRUDE") < GuardStops("WPN_SWORD_FERRIC"));
	if (!RaisedHoldFor("WPN_SHORTBOW", 62.0f, Raised) || RaisedHoldFor("WPN_CROSSBOW", 8.0f, Raised)) return 1;
	for (float Top : { 32.0f, 38.0f, 47.0f })
	{
		// Big or small, a shield never covers the eyes, and is lower at rest.
		if (!RaisedHoldFor("WPN_RIOT_SHIELD", Top, Raised) || Raised.Z + Top >= 0.0f) return 1;
		if (ShieldAtRest(Top).Z >= Raised.Z) return 1;
	}

	// It takes the given time to come up and less to go down.
	float Alpha = 0.0f, Time = 0.0f;
	while (Alpha < 1.0f && Time < 5.0f) { Alpha = StepAim(Alpha, true, 0.3f, 1.0f / 120.0f); Time += 1.0f / 120.0f; }
	if (!Near(Time, 0.3f, 0.02f)) return 1;
	Time = 0.0f;
	while (Alpha > 0.0f && Time < 5.0f) { Alpha = StepAim(Alpha, false, 0.3f, 1.0f / 120.0f); Time += 1.0f / 120.0f; }
	if (Time >= 0.3f || Time < 0.15f) return 1;
	static_assert(StepAim(0.5f, true, 0.0f, 10.0f) == 1.0f && Smooth(0.0f) == 0.0f && Smooth(1.0f) == 1.0f);

	// Stronger optics take longer to bring up, as the attachment table says.
	static_assert(QRArmoryRules::PartFor("ATT_16X_SCOPE").AimAdd > QRArmoryRules::PartFor("ATT_8X_SCOPE").AimAdd);
	static_assert(QRArmoryRules::PartFor("ATT_4X_SCOPE").AimAdd > QRArmoryRules::PartFor("ATT_RED_DOT").AimAdd);
	static_assert(QRArmoryRules::PartFor("ATT_STOCK_PAD").AimAdd == 0.0f);
	static_assert(QRArmoryRules::AimSeconds("WPN_SERVICE_PISTOL") < QRArmoryRules::AimSeconds("WPN_CARBINE"));
	static_assert(QRArmoryRules::AimSeconds("WPN_CARBINE") < QRArmoryRules::AimSeconds("WPN_LONGRANGE_SNIPER"));

	// Sway: crouching and rest help, walking and a 16x scope do not, and it is bounded.
	static_assert(SwayDegrees(1.0f, true, 0.0f, 1.0f) < SwayDegrees(1.0f, false, 0.0f, 1.0f));
	static_assert(SwayDegrees(16.0f, true, 0.0f, 1.0f, true) < SwayDegrees(16.0f, true, 0.0f, 1.0f));   // flat on the ground
	static_assert(SwayDegrees(1.0f, false, 350.0f, 1.0f) > SwayDegrees(1.0f, false, 0.0f, 1.0f));
	static_assert(SwayDegrees(16.0f, false, 0.0f, 1.0f) > SwayDegrees(4.0f, false, 0.0f, 1.0f));
	static_assert(SwayDegrees(1.0f, false, 0.0f, 0.1f) > SwayDegrees(1.0f, false, 0.0f, 1.0f));
	static_assert(SwayDegrees(16.0f, false, 9999.0f, -3.0f) <= 0.9f);
	for (int i = 0; i < 20000; ++i)
	{
		float Yaw = 0.0f, Pitch = 0.0f;
		SwayAt(float(i) * 0.05f, Yaw, Pitch);
		if (Yaw > 1.0f || Yaw < -1.0f || Pitch > 1.0f || Pitch < -1.0f) return 1;
	}

	// The mouse slows with the zoom and never stops.
	if (!Near(LookScale(90.0f, 90.0f), 1.0f) || !Near(LookScale(60.0f, 90.0f), 0.577f)) return 1;
	if (LookScale(5.0f, 90.0f) >= LookScale(20.0f, 90.0f) || LookScale(1.0f, 120.0f) < 0.03f) return 1;
	if (LookScale(100.0f, 90.0f) != 1.0f) return 1;
	if (!Near(RaisedFov(90.0f, 1.0f), 90.0f) || !Near(RaisedFov(90.0f, 1.7320508f), 60.0f)) return 1;
	if (RaisedFov(110.0f, 1.73f) <= 60.0f || !Near(RaisedFov(100.0f, 0.0f), 100.0f)) return 1;

	std::puts("aim_rules: ok");
	return 0;
}
