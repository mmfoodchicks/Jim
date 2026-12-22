#include "../../Source/QRCombatThreat/Public/QRCombatRules.h"
#include <cstdio>

using namespace QRCombatRules;

static constexpr bool Near(float A, float B) { return (A > B ? A - B : B - A) < 1e-4f; }

int main()
{
	// Fouling follows the gun's condition and is clamped.
	static_assert(FoulingFromCondition(100, 100) == 0.0f && FoulingFromCondition(0, 100) == 1.0f);
	static_assert(Near(FoulingFromCondition(75, 100), 0.25f));
	static_assert(FoulingFromCondition(-1, 100) == 0.0f && FoulingFromCondition(50, 0) == 0.0f);
	static_assert(FoulingFromCondition(140, 100) == 0.0f);

	// Only firearms jam; a clean one almost never, and it never gets better with dirt.
	static_assert(JamChance(false, 1.0f) == 0.0f);
	static_assert(JamChance(true, 0.0f) == CleanJamChance && JamChance(true, FoulingGrace) == CleanJamChance);
	static_assert(Near(JamChance(true, 1.0f), FouledJamChance) && JamChance(true, 7.0f) == JamChance(true, 1.0f));
	float Last = 0.0f;
	for (int i = 0; i <= 100; ++i)
	{
		const float J = JamChance(true, i / 100.0f);
		if (J < Last || J > FouledJamChance + 1e-4f) return 1;
		Last = J;
	}

	// Ten 30-round magazines stay inside the grace band; a thousand shots foul it solid.
	static_assert(ShotConditionLoss(false, false) * 300.0f <= FoulingGrace + 1e-4f);
	static_assert(ShotConditionLoss(false, false) * 1000.0f >= 1.0f - 1e-4f);
	static_assert(Near(ShotConditionLoss(true, true), ConditionLossPerShot * 7.5f));

	// 180 cm person standing on Z = 1000: head is the top ~25 cm.
	static_assert(IsHeadshot(1170, 1000, 180) && !IsHeadshot(1140, 1000, 180) && !IsHeadshot(1090, 1000, 180));
	static_assert(!IsHeadshot(1170, 1000, 0));

	static_assert(ToolSwingDamage(true, false, false, 14) > ToolSwingDamage(false, true, false, 14));
	static_assert(ToolSwingDamage(false, true, false, 14) > ToolSwingDamage(false, false, true, 14));
	static_assert(ToolSwingDamage(false, false, false, 14) == 14.0f);

	std::puts("combat_rules ok");
	return 0;
}
