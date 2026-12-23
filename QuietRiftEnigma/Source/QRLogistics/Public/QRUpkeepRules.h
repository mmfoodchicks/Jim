#pragma once

// Machines wear, and one day one of them stops. Engine-free: tested by
// Tools/Tests/upkeep_rules.cpp.
//
// Design: Encyclopedia, Math Bible 10.3 Maintenance Debt. A chance of
// Clamp(Debt/250, 0, .35) a day, a Remnant module at .35 against .15 for a
// powered one, and a repair that takes off .8 of what it is worth. The book
// keeps one debt for the whole base. Here every machine has its own wear, 0
// to 100, so a player can see which one is next. The pace a day and the wear
// that is still harmless are ours.
//
// Wears: what makes, holds or uses electric power, and the benches that can
// run on it. Hand benches, fires and kilns do not. Nothing wears in creative.

#include <string_view>
#include "QRPowerRules.h"

namespace QRUpkeep
{
	inline constexpr float Harmless = 25.f;     // no machine stops under this
	inline constexpr float ServiceAt = 25.f;    // the player may service it from here on
	inline constexpr float CrewServiceAt = 40.f;// from here on an engineer sees to it unasked
	inline constexpr float TiredAt = 50.f;      // a source gives less from here on
	inline constexpr float StormTimes = 3.f;    // dust in a spire, acid on a panel
	inline constexpr float IdleTimes = .2f;     // stands, but does no work
	inline constexpr float RepairWorth = .8f;   // GDD: RepairDebtRemoved = RepairPoints * .8
	inline constexpr float WorstChance = .35f;  // GDD, a day
	inline constexpr float WorkSeconds = 8.f;   // an engineer at a pace of 1

	// Wear a game day at full work. A machine that never rests is due for its
	// first service after about five days and may stop from then on.
	inline constexpr float PieceADay(QRPower::Kind What)
	{
		using QRPower::Kind;
		switch (What)
		{
		case Kind::Generator:  return 5.f;
		case Kind::Wind:       return 3.f;
		case Kind::Solar:      return 2.f;
		case Kind::Battery:    return 2.f;
		case Kind::Relay:      return 1.f;
		case Kind::Floodlight: return 2.f;
		case Kind::Heater:     return 2.5f;
		case Kind::Beacon:     return 6.f;
		default:               return 0.f;
		}
	}

	inline constexpr bool IsPrinter(std::string_view Station) { return Station == "Station.RemnantPrinter"; }

	inline constexpr float BenchADay(std::string_view Station)
	{
		if (Station == "Station.MachineBench" || Station == "Station.Grinder") return 5.f;
		if (Station == "Station.ChemBench" || Station == "Station.PolymerVat") return 4.f;
		if (Station == "Station.ElectronicsBench" || Station == "Station.ArmoryBench") return 3.f;
		if (IsPrinter(Station)) return 5.f * .35f / .15f;   // the book's share for Remnant modules
		return 0.f;
	}

	inline constexpr float After(float Wear, float ADay, float Hours, bool Working, float Times = 1.f)
	{
		const float Now = Wear + ADay * (Working ? 1.f : IdleTimes) * Times * (Hours > 0.f ? Hours : 0.f) / 24.f;
		return Now < 0.f ? 0.f : Now > 100.f ? 100.f : Now;
	}

	// The chance that it stops within a day.
	inline constexpr float ADayChance(float Wear)
	{
		const float P = (Wear - Harmless) / 250.f;
		return P <= 0.f ? 0.f : P > WorstChance ? WorstChance : P;
	}
	// The same for a few minutes or hours of it.
	inline float ChanceIn(float Wear, float Hours)
	{
		const float Day = ADayChance(Wear);
		return Day <= 0.f || Hours <= 0.f ? 0.f : 1.f - std::pow(1.f - Day, Hours / 24.f);
	}

	// What a worn generator, panel or spire still gives of its rating.
	inline constexpr float Gives(float Wear) { return Wear <= TiredAt ? 1.f : 1.f - .5f * (Wear - TiredAt) / (100.f - TiredAt); }

	// ── Parts ───────────────────────────────────────────────────────
	// What turns wants fasteners, what only carries current wants fuse links.
	// Both come off the Anvil Forge, so no repair waits for a powered bench.
	inline constexpr const char* Fasteners = "CMP_FASTENER_SET";
	inline constexpr const char* Fuses = "CMP_FUSE_LINK_PACK";
	inline constexpr const char* PieceWants(QRPower::Kind What)
	{
		return What == QRPower::Kind::Generator || What == QRPower::Kind::Wind ? Fasteners : Fuses;
	}
	inline constexpr const char* BenchWants(std::string_view Station)
	{
		return Station == "Station.MachineBench" || Station == "Station.Grinder" || Station == "Station.ArmoryBench" ? Fasteners : Fuses;
	}
	inline constexpr int Parts(bool Broken, bool Large) { return !Broken ? 1 : Large ? 3 : 2; }

	inline constexpr float AfterRepair(float Wear) { return Wear * (1.f - RepairWorth); }
}
