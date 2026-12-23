// Standalone test for QRArmoryRules.h.
//   g++ -std=c++20 -Wall -Wextra -Werror Tools/Tests/armory_rules.cpp -o /tmp/armory_rules && /tmp/armory_rules
#include "../../Source/QRCombatThreat/Public/QRArmoryRules.h"

#include <array>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <string_view>

using namespace QRArmoryRules;

static bool Near(float A, float B, float Tol = 0.001f) { return std::fabs(A - B) <= Tol; }

int main()
{
	using sv = std::string_view;
	const std::array<sv, 0> None{};

	// Rows match DT_ArmoryAttachments.csv.
	static_assert(PartFor("ATT_SUPPRESSOR").Slot == ESlot::Muzzle);
	assert(Near(PartFor("ATT_SUPPRESSOR").Noise, 0.62f) && Near(PartFor("ATT_SUPPRESSOR").KickV, 1.05f));
	assert(Near(PartFor("ATT_EXT_MAG").Mag, 1.35f) && Near(PartFor("ATT_EXT_MAG").Reload, 1.08f));
	assert(Near(PartFor("ATT_16X_SCOPE").Zoom, 16.0f) && Near(PartFor("ATT_8X_SCOPE").Zoom, 8.0f));
	assert(Near(PartFor("ATT_4X_SCOPE").Zoom, 4.0f) && PartFor("ATT_RED_DOT").bAimSpread);
	static_assert(PartFor("WPN_CARBINE").Slot == ESlot::None);
	static_assert(PartFor("AMO_PISTOL").Slot == ESlot::None);

	// Where things fit.
	static_assert(CanFit("WPN_CARBINE", "ATT_SUPPRESSOR", std::array<sv, 0>{}) == EFit::Ok);
	assert(CanFit("WPN_CARBINE", "ATT_COMPENSATOR", std::array<sv, 1>{ "ATT_SUPPRESSOR" }) == EFit::SlotTaken);
	assert(CanFit("WPN_CARBINE", "ATT_EXT_MAG", std::array<sv, 1>{ "ATT_SUPPRESSOR" }) == EFit::Ok);
	assert(CanFit("WPN_PUMP_SHOTGUN", "ATT_SUPPRESSOR", None) == EFit::NoSlotOnGun);
	assert(CanFit("WPN_PUMP_SHOTGUN", "ATT_EXT_MAG", None) == EFit::NoSlotOnGun);
	assert(CanFit("WPN_SERVICE_PISTOL", "ATT_4X_SCOPE", None) == EFit::ZoomTooStrong);
	assert(CanFit("WPN_SERVICE_PISTOL", "ATT_RED_DOT", None) == EFit::Ok);
	assert(CanFit("WPN_CARBINE", "ATT_8X_SCOPE", None) == EFit::ZoomTooStrong);
	assert(CanFit("WPN_DMR", "ATT_8X_SCOPE", None) == EFit::Ok);
	assert(CanFit("WPN_LONGRANGE_SNIPER", "ATT_16X_SCOPE", None) == EFit::Ok);
	assert(CanFit("WPN_BOLT_SNIPER", "ATT_VERTICAL_GRIP", None) == EFit::NoSlotOnGun);
	assert(CanFit("WPN_RECURVE_BOW", "ATT_RED_DOT", None) == EFit::NoSlotOnGun);
	assert(CanFit("WPN_WOOD_CLUB", "ATT_STOCK_PAD", None) == EFit::NoSlotOnGun);
	assert(CanFit("WPN_CARBINE", "MAT_FIBER_BUNDLE", None) == EFit::NotAPart);
	// A bow's chosen arrow sits in the same list and never blocks a slot.
	assert(CanFit("WPN_CROSSBOW", "ATT_4X_SCOPE", std::array<sv, 1>{ "AMO_BOLT_EXPLOSIVE" }) == EFit::Ok);

	// Combined effect.
	FMods M;
	Add(M, "ATT_SUPPRESSOR"); Add(M, "ATT_VERTICAL_GRIP"); Add(M, "ATT_EXT_MAG"); Add(M, "ATT_4X_SCOPE");
	Add(M, "AMO_ARROW_FIRE");   // ignored
	assert(M.bSuppressed && M.bOptic);
	assert(Near(M.Noise, 0.62f) && Near(M.KickV, 1.05f * 0.90f) && Near(M.KickH, 0.80f));
	assert(Near(M.Spread, 0.92f) && Near(M.AimSpread, 0.75f) && Near(M.Zoom, 4.0f));
	static_assert(MagSize(30, 1.35f) == 40);
	static_assert(MagSize(15, 1.35f) == 20);
	static_assert(MagSize(5, 1.0f) == 5);
	static_assert(MagSize(1, 1.35f) == 1);
	static_assert(ScopeViewMultiplier(16.0f) == 4.0f && ScopeViewMultiplier(8.0f) == 2.0f);
	static_assert(ScopeViewMultiplier(4.0f) == 1.0f && ScopeViewMultiplier(1.0f) == 1.0f);

	// Arrows.
	static_assert(SameFamily("AMO_ARROW_STANDARD", "AMO_ARROW_POISON"));
	static_assert(!SameFamily("AMO_ARROW_STANDARD", "AMO_BOLT_EXPLOSIVE"));
	static_assert(SameFamily("AMO_BOLT_STANDARD", "AMO_BOLT_ARMOR_PIERCING"));
	static_assert(!SameFamily("AMO_PISTOL", "AMO_ARROW_POISON"));
	// The pistol takes the quiet round as well; every other gun only its own.
	static_assert(SameFamily("AMO_PISTOL", "AMO_SUBSONIC_PISTOL") && SameFamily("AMO_RIFLE", "AMO_RIFLE"));
	static_assert(!SameFamily("AMO_SMG", "AMO_SUBSONIC_PISTOL") && !SameFamily("AMO_RIFLE", "AMO_DMR") && !SameFamily("", ""));
	static_assert(RoundFor("AMO_SUBSONIC_PISTOL").Noise < 0.8f && RoundFor("AMO_SUBSONIC_PISTOL").Damage < 1.0f);
	static_assert(RoundFor("AMO_PISTOL").Noise == 1.0f && RoundFor("AMO_RIFLE").Damage == 1.0f);
	// Bands load their own rounds; the hardest ones have better.
	static_assert(RaiderLoot(1, 0, 0, 0, 0, 1, 0).AmmoLoad && !RaiderLoot(3, 0, 0, 0, 0, 1, 0).AmmoLoad);
	static_assert(!RaiderLoot(1, .9f, 0, 0, 0, 1, 0).AmmoLoad);
	static_assert(ArrowFor("AMO_ARROW_STANDARD").Kind == EArrow::Standard);
	static_assert(ArrowFor("AMO_ARROW_BROADHEAD").Kind == EArrow::Broadhead);
	static_assert(ArrowFor("AMO_BOLT_ARMOR_PIERCING").Kind == EArrow::ArmorPiercing);
	static_assert(ArrowFor("AMO_ARROW_TRANQ").SleepSeconds > 0.0f);
	static_assert(ArrowFor("AMO_ARROW_EXPLOSIVE").RadiusCm > 0.0f && ArrowFor("AMO_ARROW_EXPLOSIVE").RecoverMiss == 0.0f);
	static_assert(ArrowFor("AMO_ARROW_TRACKER").MarkSeconds > 0.0f);
	// Poison's total beats a standard arrow's 55 only if the target lives 20 s.
	assert(Near(ArrowFor("AMO_ARROW_POISON").DotPerSecond * ArrowFor("AMO_ARROW_POISON").DotSeconds, 60.0f));

	// Armour piercing: 50% armour, 60% ignored -> the target takes 80, not 50.
	assert(Near(PierceDamage(100.0f, 0.5f, 0.6f) * (1.0f - 0.5f), 80.0f));
	assert(Near(PierceDamage(100.0f, 0.0f, 0.6f), 100.0f));
	assert(Near(PierceDamage(100.0f, 0.5f, 0.0f), 100.0f));
	assert(PierceDamage(100.0f, 2.0f, 1.0f) > 0.0f);   // clamped, finite

	assert(Near(BlastDamage(90.0f, 0.0f, 300.0f), 90.0f));
	assert(Near(BlastDamage(90.0f, 100.0f, 300.0f), 90.0f));
	assert(Near(BlastDamage(90.0f, 300.0f, 300.0f), 22.5f));
	assert(BlastDamage(90.0f, 301.0f, 300.0f) == 0.0f);

	// Raider loot: never more than three stacks, never a gun from a green raider.
	int Guns[4] = {}, Blades[4] = {}, Extras[4] = {}, Rounds[4] = {};
	const int N = 20;
	for (int Tier = 0; Tier < 4; ++Tier)
	{
		for (int a = 0; a < N; ++a) for (int b = 0; b < N; ++b) for (int c = 0; c < N; ++c)
		{
			const float R0 = (a + 0.5f) / N, R1 = (b + 0.5f) / N, R2 = (c + 0.5f) / N;
			const FLoot L = RaiderLoot(Tier, R0, R1, R2, R1, R2, R0);
			assert(L.Stacks() <= MaxBodyStacks);
			if (L.WeaponId && sv(L.WeaponId) == "WPN_SERVICE_PISTOL")
			{
				++Guns[Tier];
				assert(Tier > 0);
				assert(L.WeaponCondition >= 0.20f && L.WeaponCondition <= 0.61f);
				assert(L.LoadedRounds >= 0 && L.LoadedRounds <= 6);
				assert(L.AmmoCount >= 2 && L.AmmoCount <= 11);
				Rounds[Tier] += L.LoadedRounds + L.AmmoCount;
			}
			else if (L.WeaponId)
			{
				++Blades[Tier];
				assert(L.LoadedRounds < 0 && !L.AmmoId);
				assert(L.WeaponCondition >= 0.25f && L.WeaponCondition <= 0.60f);
			}
			if (L.ExtraId) { ++Extras[Tier]; assert(L.ExtraCount == 1); }
		}
	}
	const float Total = float(N * N * N);
	assert(Guns[0] == 0);
	assert(Near(Guns[1] / Total, 0.10f, 0.01f) && Near(Guns[2] / Total, 0.20f, 0.01f) && Near(Guns[3] / Total, 0.30f, 0.01f));
	for (int Tier = 0; Tier < 4; ++Tier)
	{
		std::printf("tier %d: pistol %.2f  blade %.2f  extra %.2f  rounds per body %.2f\n", Tier,
			Guns[Tier] / Total, Blades[Tier] / Total, Extras[Tier] / Total, Rounds[Tier] / Total);
	}

	std::puts("armory_rules ok");
	return 0;
}
