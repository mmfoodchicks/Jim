#pragma once

// Fuel for the four stations with a fire in them (Encyclopedia station
// table: Cookfire, Anvil Forge, Kiln Furnace and Kiln Oven run on Fuel).
// Engine-free: tested by Tools/Tests/fuel_rules.cpp.
//
// Fuel is counted in seconds of work at the station, the same seconds a
// recipe's craft time is written in. With the default 20 minute day one
// second is 1.2 game minutes: a branch (30 s) cooks one piece of meat and
// burns for 36 game minutes, a log (300 s) lasts six game hours.

#include <string_view>

namespace QRFuel
{
	// What kind of fire a station has.
	enum class Fire : int
	{
		None = 0,   // benches: no fuel
		Open,       // cookfire: also gives light and warmth, so it burns down when idle
		Oven,       // kiln oven: closed, wood is fine
		Hot,        // anvil forge, kiln furnace: wood burns twice as fast as charcoal's worth
	};

	// The most a firebox holds. One more piece may always be added below it.
	inline constexpr float MaxSeconds = 1800.f;
	// A new cookfire is laid with the four sticks it is built from.
	inline constexpr float CookfireStartSeconds = 120.f;

	inline constexpr bool EndsWith(std::string_view Text, std::string_view Tail)
	{
		return Text.size() >= Tail.size() && Text.substr(Text.size() - Tail.size()) == Tail;
	}

	inline constexpr bool IsCharcoal(std::string_view Id) { return Id == "MAT_CHARCOAL_CHUNK"; }

	// Burn seconds of one unit in an ordinary fire. 0 = not fuel.
	inline constexpr float BaseSeconds(std::string_view Id)
	{
		if (Id == "MAT_BRANCH") return 30.f;
		if (Id == "MAT_GLASSBARK_FLAKE" || Id == "MAT_ASTERBARK_FLECK" || Id == "MAT_SMOKEBARK_BARK") return 10.f;
		if (Id == "MAT_RESIN_NODULE" || Id == "MAT_SMOKEBARK_RESIN") return 45.f;
		if (IsCharcoal(Id)) return 240.f;
		if (Id.substr(0, 4) == "MAT_" && EndsWith(Id, "_PLANK")) return 75.f;
		if (Id.substr(0, 4) == "MAT_" && EndsWith(Id, "_LOG")) return 300.f;
		return 0.f;
	}

	// What one unit is worth in this station. A forge or furnace needs
	// charcoal's heat: anything else gives half.
	inline constexpr float Seconds(std::string_view Id, Fire Kind)
	{
		if (Kind == Fire::None) return 0.f;
		const float Base = BaseSeconds(Id);
		return (Kind == Fire::Hot && !IsCharcoal(Id)) ? Base * .5f : Base;
	}

	// Fuel burned per second: 1 while a recipe is being worked. An open
	// fire also burns down slowly when idle (a night by the fire costs
	// about five branches); closed fireboxes are banked and keep theirs.
	inline constexpr float Rate(Fire Kind, bool bWorking)
	{
		if (Kind == Fire::None) return 0.f;
		if (bWorking) return 1.f;
		return Kind == Fire::Open ? .25f : 0.f;
	}

	inline constexpr float Burn(float Fuel, float DeltaSeconds, Fire Kind, bool bWorking)
	{
		const float Left = Fuel - DeltaSeconds * Rate(Kind, bWorking);
		return Left > 0.f ? Left : 0.f;
	}

	inline constexpr bool CanAdd(float Fuel) { return Fuel < MaxSeconds; }

	// Whole pieces that come back out of a firebox: of the ones that were laid
	// in it, as many as the fuel left still covers. Takes them off Fuel. The
	// piece on fire is lost, so nothing gains by going in and out.
	inline constexpr int Unburnt(float& Fuel, std::string_view Id, int Laid, Fire Kind)
	{
		const float Worth = Seconds(Id, Kind);
		if (Worth <= 0.f || Laid <= 0) return 0;
		const int Whole = static_cast<int>((Fuel + .001f) / Worth);
		const int Out = Whole < Laid ? Whole : Laid;
		Fuel -= static_cast<float>(Out) * Worth;
		return Out;
	}

	// Game minutes a fire lasts while it is being worked.
	inline constexpr float GameMinutes(float Fuel, float DayLengthSeconds)
	{
		return DayLengthSeconds > 0.f ? Fuel * 1440.f / DayLengthSeconds : 0.f;
	}

	// Fuel a station takes by itself from its own storage and from depots
	// in reach, in this order. Planks and resin are never taken unasked:
	// they are building and crafting stock. Logs come last.
	inline constexpr const char* AutoOpen[] = { "MAT_BRANCH", "MAT_GLASSBARK_FLAKE", "MAT_ASTERBARK_FLECK",
		"MAT_SMOKEBARK_BARK", "MAT_CHARCOAL_CHUNK", "MAT_GLASSBARK_LOG", "MAT_ASTERBARK_LOG", "MAT_SLAGROOT_LOG",
		"MAT_VELVETSPINE_LOG", "MAT_SMOKEBARK_LOG" };
	inline constexpr const char* AutoHot[] = { "MAT_CHARCOAL_CHUNK", "MAT_BRANCH", "MAT_GLASSBARK_LOG",
		"MAT_ASTERBARK_LOG", "MAT_SLAGROOT_LOG", "MAT_VELVETSPINE_LOG", "MAT_SMOKEBARK_LOG" };

	// What the Add Fuel button offers from a pack, best choice first.
	inline constexpr const char* HandOpen[] = { "MAT_BRANCH", "MAT_GLASSBARK_FLAKE", "MAT_ASTERBARK_FLECK",
		"MAT_SMOKEBARK_BARK", "MAT_RESIN_NODULE", "MAT_SMOKEBARK_RESIN", "MAT_CHARCOAL_CHUNK",
		"MAT_GLASSBARK_PLANK", "MAT_ASTERBARK_PLANK", "MAT_SLAGROOT_PLANK", "MAT_VELVETSPINE_PLANK", "MAT_SMOKEBARK_PLANK",
		"MAT_GLASSBARK_LOG", "MAT_ASTERBARK_LOG", "MAT_SLAGROOT_LOG", "MAT_VELVETSPINE_LOG", "MAT_SMOKEBARK_LOG" };
	inline constexpr const char* HandHot[] = { "MAT_CHARCOAL_CHUNK", "MAT_BRANCH", "MAT_RESIN_NODULE",
		"MAT_SMOKEBARK_RESIN", "MAT_GLASSBARK_PLANK", "MAT_ASTERBARK_PLANK", "MAT_SLAGROOT_PLANK",
		"MAT_VELVETSPINE_PLANK", "MAT_SMOKEBARK_PLANK", "MAT_GLASSBARK_LOG", "MAT_ASTERBARK_LOG",
		"MAT_SLAGROOT_LOG", "MAT_VELVETSPINE_LOG", "MAT_SMOKEBARK_LOG" };

	struct List { const char* const* Ids; int Num; };
	inline constexpr List AutoOrder(Fire Kind)
	{
		return Kind == Fire::Hot ? List{ AutoHot, int(sizeof(AutoHot) / sizeof(AutoHot[0])) }
			: List{ AutoOpen, int(sizeof(AutoOpen) / sizeof(AutoOpen[0])) };
	}
	inline constexpr List HandOrder(Fire Kind)
	{
		return Kind == Fire::Hot ? List{ HandHot, int(sizeof(HandHot) / sizeof(HandHot[0])) }
			: List{ HandOpen, int(sizeof(HandOpen) / sizeof(HandOpen[0])) };
	}

	// What to tell the player when the fire is out.
	inline constexpr const char* OutLine(Fire Kind)
	{
		return Kind == Fire::Hot
			? "The fire is out. Add charcoal (best), or branches and logs at half their worth."
			: "The fire is out. Add branches, bark, resin, planks, logs or charcoal.";
	}
}
