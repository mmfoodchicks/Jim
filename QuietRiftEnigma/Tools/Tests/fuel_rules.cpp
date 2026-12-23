// g++ -std=c++20 -Wall -Wextra -Werror Tools/Tests/fuel_rules.cpp -o /tmp/fuel && /tmp/fuel
#include "../../Source/QRCraftingResearch/Public/QRFuelRules.h"
#include "../../Source/QRItems/Public/QRCampFood.h"
#include <cassert>
#include <cstdio>
#include <string_view>

using namespace QRFuel;

// What is and is not fuel.
static_assert(BaseSeconds("MAT_BRANCH") == 30.f && BaseSeconds("MAT_CHARCOAL_CHUNK") == 240.f);
static_assert(BaseSeconds("MAT_GLASSBARK_LOG") == 300.f && BaseSeconds("MAT_SMOKEBARK_LOG") == 300.f);
static_assert(BaseSeconds("MAT_VELVETSPINE_PLANK") == 75.f && BaseSeconds("MAT_GLASSBARK_FLAKE") == 10.f);
static_assert(BaseSeconds("MAT_STONE_CHUNK") == 0.f && BaseSeconds("WPN_CAPTAINS_LOG") == 0.f && BaseSeconds("") == 0.f);
// Four planks are worth the log they were sawn from: sawing wins nothing.
static_assert(4 * BaseSeconds("MAT_GLASSBARK_PLANK") == BaseSeconds("MAT_GLASSBARK_LOG"));

// A bench has no fire: nothing is fuel there and nothing burns.
static_assert(Seconds("MAT_BRANCH", Fire::None) == 0.f && Rate(Fire::None, true) == 0.f);
static_assert(Burn(50.f, 10.f, Fire::None, true) == 50.f);

// Charcoal is the forge fuel: a log gives half its worth there, and the
// two charcoal a log makes (RC_MAT_CHARCOAL_CHUNK) beat burning it raw.
static_assert(Seconds("MAT_GLASSBARK_LOG", Fire::Hot) == 150.f && Seconds("MAT_CHARCOAL_CHUNK", Fire::Hot) == 240.f);
static_assert(2 * Seconds("MAT_CHARCOAL_CHUNK", Fire::Hot) > 3 * Seconds("MAT_GLASSBARK_LOG", Fire::Hot));
static_assert(Seconds("MAT_GLASSBARK_LOG", Fire::Oven) == 300.f && Seconds("MAT_BRANCH", Fire::Open) == 30.f);

// Burning: one second per second of work; only the open fire burns idle.
static_assert(Burn(30.f, 10.f, Fire::Open, true) == 20.f && Burn(30.f, 40.f, Fire::Open, true) == 0.f);
static_assert(Burn(30.f, 40.f, Fire::Open, false) == 20.f);
static_assert(Burn(30.f, 4000.f, Fire::Hot, false) == 30.f && Burn(30.f, 4000.f, Fire::Oven, false) == 30.f);

// Feel. A cooked meal (30 s, RC_FOD_COOKED_MEAT) costs one branch; a camp
// roast (6 s) a fifth of one; the longest cookfire recipe (132 s) five.
static_assert(Seconds("MAT_BRANCH", Fire::Open) >= 30.f && 132.f / Seconds("MAT_BRANCH", Fire::Open) < 5.f);
// A log is a whole evening: six game hours of cooking on a 20 minute day.
static_assert(GameMinutes(Seconds("MAT_GLASSBARK_LOG", Fire::Open), 1200.f) == 360.f);
static_assert(GameMinutes(30.f, 1200.f) == 36.f && GameMinutes(30.f, 0.f) == 0.f);
// A new cookfire cooks at once: its four sticks roast twenty servings.
static_assert(CookfireStartSeconds == 4 * BaseSeconds("MAT_BRANCH") && CookfireStartSeconds / 6.f == 20.f);
// A night by the fire (half a day, idle) costs five branches.
static_assert(600.f * Rate(Fire::Open, false) == 5 * BaseSeconds("MAT_BRANCH"));
// An average forge job (153 s) is under one charcoal; a log's two charcoal cover three.
static_assert(153.f < Seconds("MAT_CHARCOAL_CHUNK", Fire::Hot));

static_assert(CanAdd(0.f) && CanAdd(MaxSeconds - 1.f) && !CanAdd(MaxSeconds));

int main()
{
	// Every id a station may take is fuel in that station, and nothing a
	// station takes by itself is a plank or resin.
	for (Fire Kind : { Fire::Open, Fire::Oven, Fire::Hot })
	{
		const List Auto = AutoOrder(Kind), Hand = HandOrder(Kind);
		assert(Auto.Num > 0 && Hand.Num >= Auto.Num);
		for (int i = 0; i < Auto.Num; ++i)
		{
			const std::string_view Id = Auto.Ids[i];
			assert(Seconds(Id, Kind) > 0.f);
			assert(!EndsWith(Id, "_PLANK") && Id.find("RESIN") == std::string_view::npos);
			bool bInHand = false;
			for (int j = 0; j < Hand.Num; ++j) bInHand = bInHand || Id == Hand.Ids[j];
			assert(bInHand);
		}
		for (int i = 0; i < Hand.Num; ++i) assert(Seconds(Hand.Ids[i], Kind) > 0.f);
		assert(OutLine(Kind)[0]);
	}
	assert(std::string_view(AutoOrder(Fire::Hot).Ids[0]) == "MAT_CHARCOAL_CHUNK");
	assert(std::string_view(HandOrder(Fire::Open).Ids[0]) == "MAT_BRANCH");

	// Camp food counts: one berry is not a meal.
	int Large = 0;
	for (const auto& Food : QRCampFood::Ingredients)
	{
		const std::string_view Id = Food.Id;
		assert(Food.Count >= 1 && Food.Roasts >= 1);
		if (Id.find("BERRY") != std::string_view::npos) assert(Food.Count == 5 && Food.Roasts == 1);
		else if (Id.find("TUBER") != std::string_view::npos) assert(Food.Count == 2 && Food.Roasts == 1);
		else if (EndsWith(Id, "_LARGE")) { assert(Food.Count == 1 && Food.Roasts == 2); ++Large; }
		else if (EndsWith(Id, "_MEAT")) assert(Food.Count == 1 && Food.Roasts == 1);
		else assert(Food.Count >= 2 && Food.Roasts == 1);   // caps, pith, grain, potatoes: a small thing is no meal
	}
	assert(Large == 3);
	// A firebox that is taken down: whole pieces of what was laid in it, never
	// more than the fuel left is worth, and the piece on fire is lost.
	{
		float Left = 700.f;
		assert(Unburnt(Left, "MAT_CHARCOAL_CHUNK", 5, Fire::Hot) == 2 && Left == 220.f);
		assert(Unburnt(Left, "MAT_BRANCH", 4, Fire::Hot) == 4 && Left == 160.f);        // 15 s each in a firebox
		assert(Unburnt(Left, "MAT_GLASSBARK_LOG", 0, Fire::Hot) == 0 && Left == 160.f);  // none was laid
		assert(Unburnt(Left, "FOD_JERKY_STRIP", 9, Fire::Hot) == 0);
		float Fresh = 240.f;
		assert(Unburnt(Fresh, "MAT_CHARCOAL_CHUNK", 1, Fire::Hot) == 1 && Fresh == 0.f);
		float Lit = 239.f;
		assert(Unburnt(Lit, "MAT_CHARCOAL_CHUNK", 1, Fire::Hot) == 0);
	}
	std::puts("fuel_rules ok");
}
