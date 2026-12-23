#pragma once

#include "QRCampFood.h"
#include "QRFoodRules.h"
#include <algorithm>
#include <cstdint>
#include <string_view>

// Three stores that keep food from going off: the drying rack, the sealed
// crate and the cold store (AQRFoodStore). And one that keeps seed: the vault. Master GDD, threat table, against
// spoilage: "drying, sealed storage, refrigeration/power, pantry discipline".
// The design gives no numbers, so all of these are ours. For comparison: in a
// pack or a general depot food ages at 1, in a pantry (QRDepotRules.h) at .5.
// No engine types: Tools/Tests/food_store.cpp runs this file on its own.
namespace QRStore
{
	enum class EKind : std::uint8_t { None, Rack, Crate, Cold, Vault };

	struct FStore
	{
		std::string_view Id;
		const char* Name;
		const char* Tech;       // the research node that shows it in build mode
		EKind Kind;
		int   Wide, High;       // cells, one stack each
		float MaxKg, MaxLitres;
		float Deep, Broad, Tall;   // the room it takes up, cm; its front looks to -X
	};
	inline constexpr FStore Stores[] = {
		{"PL_DRYING_RACK_T0",  "Drying Rack",       "TN_FOOD_BASICS",    EKind::Rack,  4, 2, 16.0f, 20.0f,   70.0f, 190.0f, 165.0f},
		{"PL_SEALED_CRATE_T0", "Sealed Food Crate", "TN_AGRICULTURE_T1", EKind::Crate, 5, 4, 60.0f, 75.0f,   70.0f, 100.0f, 65.0f},
		{"PL_COLD_STORE_T1",   "Cold Store",        "TN_POWER_T2",       EKind::Cold,  8, 5, 160.0f, 200.0f, 75.0f, 80.0f,  175.0f},
		{"PL_SEED_VAULT_T1",   "Seed Vault",        "TN_AGRICULTURE_T1", EKind::Vault, 4, 2, 24.0f, 30.0f,   60.0f, 90.0f, 70.0f},
	};
	constexpr const FStore* Find(std::string_view Id)
	{
		for (const FStore& S : Stores) if (S.Id == Id) return &S;
		return nullptr;
	}

	// ── The drying rack ──────────────────────────────────────────
	// Meat becomes jerky, mushrooms and tubers become dried slices. Grain,
	// berries and milk do not dry on a rack.
	struct FDrying
	{
		std::string_view Dried;   // "" = not for the rack
		float Hours = 0.0f;       // in dry air by day
		int   Count = 1;          // so many raw pieces ...
		int   Makes = 1;          // ... give so many dried ones, as over a fire
	};
	constexpr FDrying DryingOf(std::string_view Food)
	{
		const QRFood::FSource* Source = QRFood::FindFood(Food);
		const bool bTuber = Food == "FOD_LATTICE_TUBER" || Food == "FOD_POTATO_EARTH" || Food == "FOD_POTATO_MUTATED";
		const bool bMeat = Source && Source->Body == QRFood::EBody::Animal;
		const bool bCap  = Source && Source->Body == QRFood::EBody::Mushroom;
		if (!bTuber && !bMeat && !bCap) return {};
		for (const QRCampFood::Ingredient& Raw : QRCampFood::Ingredients)
			if (Food == Raw.Id)
				return {bMeat ? "FOD_JERKY_STRIP" : "FOD_DRIED_SLICES", bMeat ? 16.0f : bTuber ? 12.0f : 8.0f, Raw.Count, Raw.Roasts};
		return {};   // milk: no fire helps it, and no rack either
	}

	inline constexpr float NightAir = 0.7f, RainStops = 0.9f, HeatHelps = 0.4f, FireHelps = 0.5f, FireMeters = 4.0f;
	// Hours of drying that one hour brings. Wet: 1 = heavy rain, 0 = dry air
	// or a roof. Heat: 1 = the worst heat wave. A fire close by dries by itself.
	constexpr float DryRate(bool bNight, float Wet, float Heat, bool bFire)
	{
		const float Air = (bNight ? NightAir : 1.0f) + HeatHelps * std::clamp(Heat, 0.0f, 1.0f);
		return Air * (1.0f - RainStops * std::clamp(Wet, 0.0f, 1.0f)) + (bFire ? FireHelps : 0.0f);
	}
	// How fast food ages while it hangs. A day of heavy rain ruins meat.
	constexpr float RackSpoil(float Wet) { return 0.4f + 0.5f * std::clamp(Wet, 0.0f, 1.0f); }

	// Everything of one food hangs as one batch. Fresh pieces between old ones
	// hold the batch back in proportion.
	constexpr float BatchHours(float Hours, int Before, int Now)
	{
		return Now <= 0 ? 0.0f : Now <= Before ? Hours : Hours * float(std::max(Before, 0)) / float(Now);
	}
	// What is half gone when it is dry starts its new life a quarter gone.
	constexpr float DriedSpoil(float Raw) { return std::clamp(Raw, 0.0f, 1.0f) * 0.5f; }

	// The porters hang up what would go off. All ours. Food waits until a third
	// of its life is gone, for the cook may still want it fresh; what would go
	// off before it is dry, a night on the rack counted in, stays down. A cold store keeps it better than a
	// rack does. Nobody hangs food out in the rain, half a portion, or the last
	// meal of the camp: what hangs is no ration until it is dry.
	inline constexpr float HangFrom = 0.33f, SpoilsAt = 0.75f, HangWet = 0.2f, KeepsWell = 0.3f;
	inline constexpr int HangAtOnce = 12;
	// So many pieces go up; 0 = leave it where it is.
	constexpr int HangsUp(std::string_view Food, float Spoil, float SpoilPerHour, float StoreSpoil, float Wet, int Pieces, int OtherFood, int Heads)
	{
		const FDrying D = DryingOf(Food);
		if (D.Dried.empty() || Spoil < HangFrom || StoreSpoil < KeepsWell || Wet > HangWet) return 0;
		const float Slow = D.Hours * 2.0f / (1.0f + NightAir);   // day and night in turn
		if (Spoil + SpoilPerHour * RackSpoil(Wet) * Slow >= SpoilsAt) return 0;
		const int Whole = std::min(Pieces, HangAtOnce) / std::max(D.Count, 1) * std::max(D.Count, 1);
		const int Spare = std::max(Heads - OtherFood, 0);   // so many must stay down
		return Pieces - Whole >= Spare ? Whole : 0;
	}

	// ── The sealed crate ─────────────────────────────────────────
	inline constexpr float CrateSpoil = 1.0f / 3.0f;

	// ── The cold store ───────────────────────────────────────────
	inline constexpr float ColdKW = 0.15f, FullColdHours = 6.0f, ChillHours = 2.0f, WarmsUpHours = 2.0f, ColdSpoilRate = 0.125f;
	// Cold is counted in hours it lasts without power: six at most, two hours
	// on the grid to get there, and the last two let the food warm up.
	constexpr float ColdAfter(float Cold, bool bPower, float Hours)
	{
		return std::clamp(Cold + Hours * (bPower ? FullColdHours / ChillHours : -1.0f), 0.0f, FullColdHours);
	}
	constexpr float ColdSpoil(float Cold)
	{
		return 1.0f - (1.0f - ColdSpoilRate) * std::clamp(Cold / WarmsUpHours, 0.0f, 1.0f);
	}

	// ── The seed vault ───────────────────────────────────────────
	// Leader directive 'The Seed Vault': "store safe crop, native crop, and
	// emergency Earth crop starts". Nobody of the crew eats, cooks or carries
	// from it, and raiders find nothing in it worth the time. A potato keeps
	// 200 days in there.
	inline constexpr float VaultSpoil = 0.05f;
	inline constexpr int VaultStart = 4;   // pieces of one crop to start again with

	// ── What goes in ─────────────────────────────────────────────
	// Dried food may stay on the rack until somebody takes it.
	// The vault's own list is the crops (AQRFarmPlotActor::CanSow).
	constexpr bool TakesFood(EKind Kind, std::string_view Food)
	{
		return Kind != EKind::Rack || !DryingOf(Food).Dried.empty() || QRFood::OriginOf(Food) == QRFood::EOrigin::Dried;
	}
	constexpr const char* TakesWhat(EKind Kind)
	{
		return Kind == EKind::Rack ? "The rack takes raw meat, mushrooms and tubers."
			: Kind == EKind::Vault ? "The vault takes what can be sown in a bed." : "This store is only for food.";
	}
}
