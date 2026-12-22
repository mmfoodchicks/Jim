#pragma once

namespace QRCampFood
{
	// Count raw servings go on the fire and Roasts come off: one 80 kcal
	// berry used to make a 460 kcal roast. Berries cook by the handful,
	// tubers in pairs, and a large cut is two meals. Every raw food a fire can
	// help is here: "cook it" must be something people can do (QRFoodRules.h).
	struct Ingredient { const char* Id; const char* Dish; int Count = 1; int Roasts = 1; };
	// One recipe per input so queues keep their chosen cut across saves.
	inline constexpr Ingredient Ingredients[] = {
		{"FOD_LANTERN_BERRY_RIPE", "Roast a handful of lantern berries", 5, 1},
		{"FOD_LATTICE_TUBER", "Bake lattice tubers", 2, 1},
		{"FOD_RUSTCAP_CAP", "Roast rustcaps", 4, 1},
		{"FOD_MAWCAP_CAP", "Roast mawcaps", 2, 1},
		{"FOD_REED_PORRIDGE", "Boil reed pith", 2, 1},
		{"FOD_REED_GRAIN", "Parch reed grain", 3, 1},
		{"FOD_POTATO_EARTH", "Bake potatoes", 3, 1},
		{"FOD_POTATO_MUTATED", "Bake mutant potatoes", 3, 1},
		{"FOD_BOAR_MEAT", "Roast boar"},
		{"FOD_COURSER_MEAT", "Roast courser"},
		{"FOD_DRAY_MEAT", "Roast dray"},
		{"FOD_DRAY_MEAT_LARGE", "Roast large dray cut", 1, 2},
		{"FOD_DRIFTER_MEAT", "Roast drifter"},
		{"FOD_GRAZER_MEAT_LARGE", "Roast grazer", 1, 2},
		{"FOD_HAULER_MEAT_LARGE", "Roast hauler", 1, 2},
		{"FOD_IRONSTAG_MEAT", "Roast ironstag"},
		{"FOD_RAW_MEAT", "Roast raw meat"},
		{"FOD_RIPPER_MEAT", "Roast ripper"},
		{"FOD_RUNNER_MEAT", "Roast runner"},
		{"FOD_SHARDBACK_MEAT", "Roast shardback"},
		{"FOD_SHELLMAW_MEAT", "Roast shellmaw"},
		{"FOD_STALKER_MEAT", "Roast stalker"},
		{"FOD_STRIDER_MEAT", "Roast strider"},
	};
	// Match the inventory label. Spoiled precedes rotten.
	inline constexpr bool Usable(float spoil) { return spoil<.75f; }
}
