#pragma once

namespace QRCampFood
{
	struct Ingredient { const char* Id; const char* Dish; };
	// One recipe per input so queues keep their chosen cut across saves.
	inline constexpr Ingredient Ingredients[] = {
		{"FOD_LANTERN_BERRY_RIPE", "Roast lantern berries"},
		{"FOD_LATTICE_TUBER", "Bake lattice tuber"},
		{"FOD_BOAR_MEAT", "Roast boar"},
		{"FOD_COURSER_MEAT", "Roast courser"},
		{"FOD_DRAY_MEAT", "Roast dray"},
		{"FOD_DRAY_MEAT_LARGE", "Roast large dray cut"},
		{"FOD_DRIFTER_MEAT", "Roast drifter"},
		{"FOD_GRAZER_MEAT_LARGE", "Roast grazer"},
		{"FOD_HAULER_MEAT_LARGE", "Roast hauler"},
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
