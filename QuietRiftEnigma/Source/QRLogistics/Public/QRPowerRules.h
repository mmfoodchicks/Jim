#pragma once

// Electric power for the colony. Engine-free: tested by
// Tools/Tests/power_rules.cpp.
//
// Design: Encyclopedia GDD "Power Continuity" (kW and kWh, P_net = P_gen -
// P_load), Buildables 8.3 / 8.4 (piece ids, outputs, capacity, loads) and
// "17. Power Grid" (throttle, outage under 60 %). The GDD gives no load for
// a station, no reach and no battery rates: those are chosen here and
// listed in Audits/2026-12-22/09_power_micro_research.md.
//
// The rule a player sees:
//   supply >= load          Powered.  Benches that need power run at full
//                           speed, benches that only like it run 25 % faster,
//                           spare supply charges batteries.
//   25 % <= supply < load   Brownout. Benches that need power run at 35 to
//                           100 % speed, the others lose their bonus,
//                           lights and heaters go out under 60 %.
//   supply < 25 %           No power. The breaker opens: nothing runs and
//                           the batteries are not drained for nothing.
// Supply is wind and sun first, then the generator, then the batteries.

#include <algorithm>
#include <array>
#include <cmath>
#include <span>
#include <string_view>
#include <vector>

namespace QRPower
{
	enum class Kind : int { None = 0, Generator, Solar, Wind, Battery, Relay, Floodlight, Heater, Beacon };
	enum class Need : int { None = 0, Optional, Required };
	// What a bench or a piece is told. Unplugged = no power piece in reach.
	enum class State : int { Unplugged = 0, NoPower, Brownout, Powered };

	struct Piece
	{
		const char* Id;         // PlaceableId, GDD Buildables 8.3 / 8.4
		const char* Name;
		Kind What;
		float OutputKW;         // producers
		float LoadKW;           // consumers and the relay
		float CapacityKWh;      // storage; a beacon keeps its hours on the air here
		float ReachMeters;      // how far it joins other power pieces
	};

	// A bench or a lamp plugs into a power piece this close.
	inline constexpr float PlugMeters = 12.f;
	// Power pieces join each other at the larger of their two reaches.
	inline constexpr float NodeMeters = 12.f;
	inline constexpr float RelayMeters = 30.f;

	// The beacon (mission MQ_024, "a high-power beacon array"). The GDD names
	// no figures: 8 kW, more than any two sources give together, is ours. The
	// whole day on the air is the mission's.
	inline constexpr float BeaconKW = 8.f;
	inline constexpr float SignalHours = 24.f;

	inline constexpr std::array<Piece, 8> Pieces{{
		{"PL_FUEL_GEN_T1",        "Fuel Generator",  Kind::Generator,  3.0f, 0.f,   0.f, NodeMeters},
		{"PL_SOLAR_ARRAY_T1",     "Solar Array",     Kind::Solar,      1.2f, 0.f,   0.f, NodeMeters},
		{"PL_WIND_SPIRE_T1",      "Wind Spire",      Kind::Wind,       1.0f, 0.f,   0.f, NodeMeters},
		{"PL_BATTERY_BANK_T1",    "Battery Bank",    Kind::Battery,    0.f,  0.f,   8.f, NodeMeters},
		{"PL_POWER_RELAY_T0",     "Power Relay",     Kind::Relay,      0.f,  0.02f, 0.f, RelayMeters},
		{"PL_FLOODLIGHT_POST_T1", "Floodlight Post", Kind::Floodlight, 0.f,  0.10f, 0.f, 0.f},
		{"PL_HEATER_MODULE_T1",   "Heater Module",   Kind::Heater,     0.f,  0.25f, 0.f, 0.f},
		{"PL_BEACON_ARRAY",       "Beacon Array",    Kind::Beacon,     0.f,  BeaconKW, SignalHours, 0.f},
	}};

	inline constexpr const Piece* Find(std::string_view Id)
	{
		for (const Piece& P : Pieces) if (Id == P.Id) return &P;
		return nullptr;
	}

	// Carries the line: other pieces join through it.
	inline constexpr bool IsNode(Kind What)
	{
		return What == Kind::Generator || What == Kind::Solar || What == Kind::Wind
			|| What == Kind::Battery || What == Kind::Relay;
	}

	// ── Stations (agreed canon) ─────────────────────────────────────
	// Camp Workbench, Sawbench, Research Bench: none. Cookfire, forge and
	// kilns burn fuel. Grinder, Machine Bench and Armory run without power
	// and faster with it. Electronics Bench, Chem Bench, Polymer Vat and
	// Remnant Printer need it.
	inline constexpr Need StationNeed(std::string_view Tag)
	{
		if (Tag == "Station.Grinder" || Tag == "Station.MachineBench" || Tag == "Station.ArmoryBench") return Need::Optional;
		if (Tag == "Station.ElectronicsBench" || Tag == "Station.ChemBench" || Tag == "Station.PolymerVat"
			|| Tag == "Station.RemnantPrinter") return Need::Required;
		return Need::None;
	}

	// kW while a recipe is being worked.
	inline constexpr float StationLoadKW(std::string_view Tag)
	{
		if (Tag == "Station.ArmoryBench") return 0.4f;
		if (Tag == "Station.ElectronicsBench") return 0.5f;
		if (Tag == "Station.Grinder" || Tag == "Station.ChemBench") return 0.6f;
		if (Tag == "Station.PolymerVat") return 0.8f;
		if (Tag == "Station.MachineBench") return 1.0f;
		if (Tag == "Station.RemnantPrinter") return 2.0f;
		return 0.f;
	}

	// The station table says "Yes+Stabilizer" for the Remnant Printer alone.
	// The design has no item of that name: the Nadir Power Cradle holds a
	// "power stabilizer reference", and the part found there, the one the
	// power research ("distribution + stabilizer basics") is studied from, is
	// the Inverter Module. It is bolted in, not used up, and comes out again.
	inline constexpr bool NeedsStabilizer(std::string_view Tag) { return Tag == "Station.RemnantPrinter"; }
	inline constexpr const char* StabilizerId = "REF_INVERTER_MODULE";

	// A bench with nothing in work still draws this share (standby).
	inline constexpr float IdleShare = 0.1f;
	// How much faster a bench that only likes power works with it.
	inline constexpr float OptionalBoost = 1.25f;

	// ── Sun and wind ────────────────────────────────────────────────
	// Weather the grid knows about (the game's EQRWeatherEvent, by name).
	enum class Sky : int { Clear = 0, DustStorm, AcidRain, VentEruption, HeatWave, IceFog, MagneticStorm };

	// Share of rated output. DayProgress: 0 dawn, 0.25 noon, 0.5 sunset.
	inline float SolarFactor(float DayProgress, Sky Weather)
	{
		const float P = DayProgress - std::floor(DayProgress);
		if (P >= 0.5f) return 0.f;
		const float Sun = std::sin(P * 2.f * 3.14159265f);
		const float Haze = (Weather == Sky::DustStorm || Weather == Sky::IceFog) ? 0.25f
			: Weather == Sky::AcidRain ? 0.6f : 1.f;
		return Sun * Haze;
	}

	// Wind rises and falls over about seven game hours, never still for
	// long; a dust storm drives the spire at its rating, ice fog is dead air.
	inline float WindFactor(float GameHours, Sky Weather)
	{
		if (Weather == Sky::DustStorm) return 1.f;
		if (Weather == Sky::IceFog) return 0.15f;
		const float Wave = 0.5f + 0.5f * std::sin(GameHours * (2.f * 3.14159265f / 7.f));
		const float Base = 0.3f + 0.7f * Wave;
		return Weather == Sky::HeatWave ? Base * 0.5f : Base;
	}

	// ── Under cover ─────────────────────────────────────────────────
	// The design puts panels and spires outdoors only. Here they may stand
	// anywhere and give less where something is over them. Cover is
	// QRSky::Cover: 0 open sky, a half under trees, 1 under a roof. The shares
	// are ours.
	inline constexpr float TreesFrom = 0.25f;
	inline constexpr float RoofFrom = 0.9f;
	inline constexpr bool WantsSky(Kind What) { return What == Kind::Solar || What == Kind::Wind; }
	inline constexpr float SkyShare(Kind What, float Cover)
	{
		if (!WantsSky(What) || Cover < TreesFrom) return 1.f;
		if (Cover >= RoofFrom) return What == Kind::Solar ? 0.f : 0.1f;
		return What == Kind::Solar ? 0.4f : 0.5f;
	}
	// Said on the prompt and in the overview. "" under open sky.
	inline constexpr const char* CoverNote(Kind What, float Cover)
	{
		if (!WantsSky(What) || Cover < TreesFrom) return "";
		if (Cover >= RoofFrom) return What == Kind::Solar ? "a roof is over it, no sun gets in" : "a roof is over it, hardly any wind gets in";
		return What == Kind::Solar ? "trees take 60 % of its sun" : "trees take half of its wind";
	}

	// ── Hours slept through ─────────────────────────────────────────
	// The clock jumps. The grid goes through those hours in steps, each with
	// its own sun, wind and weather; a jump of more than four days takes
	// longer ones.
	inline constexpr float SkipStepHours = 0.25f;
	inline constexpr int MaxSkipSteps = 400;
	inline constexpr float SkipStep(float Hours)
	{
		const float Even = Hours / float(MaxSkipSteps);
		return Even > SkipStepHours ? Even : SkipStepHours;
	}

	// ── The grid ────────────────────────────────────────────────────
	inline constexpr float TripRatio = 0.25f;       // under this the breaker opens
	inline constexpr float LightsRatio = 0.6f;      // GDD: sensors off under 60 %
	inline constexpr float ChargeKW = 2.f;          // per battery bank
	inline constexpr float DischargeKW = 4.f;       // per battery bank
	inline constexpr float GeneratorIdle = 0.25f;   // least fuel share while it runs
	// Where only the batteries hold the breaker shut, they have to hold this
	// many hours of what is missing: to stay on, and to come back after a trip.
	// Ours: with one number the grid would blink on for a second at a time.
	inline constexpr float ReserveHours = 0.1f;
	inline constexpr float RecloseHours = 0.5f;

	// GDD 17: RateMult = Clamp(0.35 + 0.65 * (P_gen / P_load), 0.35, 1.0).
	inline constexpr float Throttle(float Ratio)
	{
		const float Rate = 0.35f + 0.65f * Ratio;
		return Rate < 0.35f ? 0.35f : Rate > 1.f ? 1.f : Rate;
	}

	struct GridIn
	{
		float RenewableKW = 0.f;    // sun and wind right now
		float GeneratorKW = 0.f;    // rating of the fuelled, switched-on generators
		float LoadKW = 0.f;
		float StoredKWh = 0.f;
		float CapacityKWh = 0.f;
		int Batteries = 0;
		bool HasNode = false;       // any power piece at all
		bool Tripped = false;       // the breaker was open at the last step
	};

	struct GridOut
	{
		State Now = State::Unplugged;
		float Ratio = 0.f;          // supply / load, 0..1
		float SupplyKW = 0.f;
		float GeneratorShare = 0.f; // 0 = stopped, else fuel burned per second
		float StoredKWh = 0.f;      // after this step
		float BatteryKW = 0.f;      // + charging, - draining
		float GeneratorKW = 0.f;    // what the generators give of their rating
		bool Lights = false;
	};

	// One step of Hours game hours for one grid.
	inline constexpr GridOut Solve(const GridIn& In, float Hours)
	{
		GridOut Out;
		Out.StoredKWh = In.StoredKWh < 0.f ? 0.f : In.StoredKWh > In.CapacityKWh ? In.CapacityKWh : In.StoredKWh;
		if (!In.HasNode) return Out;
		const float Step = Hours > 0.f ? Hours : 0.f;
		const float Load = In.LoadKW > 0.f ? In.LoadKW : 0.f;
		const float Room = In.CapacityKWh - Out.StoredKWh;
		// What the batteries could take or give this step.
		const float CanCharge = Step > 0.f ? std::min(float(In.Batteries) * ChargeKW, Room / Step) : 0.f;
		const float CanGive = Step > 0.f ? std::min(float(In.Batteries) * DischargeKW, Out.StoredKWh / Step)
			: (Out.StoredKWh > 0.f ? float(In.Batteries) * DischargeKW : 0.f);

		// Sun and wind first, then the generator for what is left of the
		// load and the charging, then the batteries.
		const float Wanted = Load + CanCharge;
		const float FromRenewable = std::min(In.RenewableKW, Wanted);
		float FromGenerator = std::min(In.GeneratorKW, Wanted - FromRenewable);
		const float Direct = FromRenewable + FromGenerator;
		float FromBattery = 0.f;
		if (Direct < Load) FromBattery = std::min(CanGive, Load - Direct);
		if (Direct < Load * TripRatio && Out.StoredKWh < (Load - Direct) * (In.Tripped ? RecloseHours : ReserveHours)) FromBattery = 0.f;
		const float Supply = std::min(Direct, Load) + FromBattery;

		Out.Ratio = Load > 0.f ? std::min(1.f, Supply / Load) : 1.f;
		if (Load > 0.f && Out.Ratio < TripRatio)
		{
			// Breaker open: nothing is delivered and nothing is drained, but
			// what the sun, wind and generator make still charges.
			Out.Now = State::NoPower;
			Out.Ratio = 0.f;
			FromBattery = 0.f;
			Out.BatteryKW = std::min(Direct, CanCharge);
			// The generator only runs for what the batteries take.
			FromGenerator = Out.BatteryKW > FromRenewable ? Out.BatteryKW - FromRenewable : 0.f;
		}
		else
		{
			Out.Now = Out.Ratio >= 0.999f ? State::Powered : State::Brownout;
			Out.SupplyKW = Supply;
			Out.BatteryKW = FromBattery > 0.f ? -FromBattery : std::min(Direct - std::min(Direct, Load), CanCharge);
			Out.Lights = Out.Ratio >= LightsRatio && Supply > 0.f;
			// Nothing drawing and nothing coming in: a grid of dead batteries.
			if (Load <= 0.f && In.RenewableKW <= 0.f && In.GeneratorKW <= 0.f && Out.StoredKWh <= 0.f) Out.Now = State::NoPower;
		}
		Out.StoredKWh += Out.BatteryKW * Step;
		if (Out.StoredKWh < 0.f) Out.StoredKWh = 0.f;
		if (Out.StoredKWh > In.CapacityKWh) Out.StoredKWh = In.CapacityKWh;
		if (In.GeneratorKW > 0.f && FromGenerator > 0.f)
		{
			const float Share = FromGenerator / In.GeneratorKW;
			Out.GeneratorShare = Share < GeneratorIdle ? GeneratorIdle : Share;
			Out.GeneratorKW = FromGenerator;
		}
		return Out;
	}

	// Speed of a bench: 0 = cannot work.
	inline constexpr float BenchRate(Need Wants, State Now, float Ratio)
	{
		if (Wants == Need::None) return 1.f;
		if (Wants == Need::Optional) return Now == State::Powered ? OptionalBoost : 1.f;
		if (Now == State::Powered) return 1.f;
		return Now == State::Brownout ? Throttle(Ratio) : 0.f;
	}

	// ── The beacon ──────────────────────────────────────────────────
	// On the air only with its whole load: a weak signal is no signal. Off
	// the air the count runs back as fast as it rose, so a short gap costs
	// twice its length and never the whole day. Heard once is heard for good.
	inline constexpr bool OnAir(State Now) { return Now == State::Powered; }
	inline constexpr bool Heard(float HoursSent) { return HoursSent >= SignalHours - 0.1f; }
	inline constexpr float Signal(float HoursSent, bool bOnAir, float Hours)
	{
		if (Heard(HoursSent)) return SignalHours;
		const float Next = HoursSent + (bOnAir ? Hours : -Hours);
		return Next < 0.f ? 0.f : Next > SignalHours ? SignalHours : Next;
	}
	// "Broadcast draws raids" (MQ_024): camps that raid wait this share of
	// their usual time between two raids while a beacon is on the air.
	inline constexpr float BeaconRaidGap = 0.5f;

	// ── Who is on which grid ────────────────────────────────────────
	struct Point
	{
		float X = 0.f, Y = 0.f, Z = 0.f;   // metres
		float Reach = 0.f;                  // 0 = a consumer (bench, lamp, heater)
		int Grid = -1;                      // out: -1 = unplugged
	};

	// A relay that is switched off joins nothing: it hangs on the line like a
	// lamp. Every other piece carries the line on, whether it runs or not.
	inline constexpr float ReachNow(const Piece& P, bool SwitchedOn)
	{
		return P.What == Kind::Relay && !SwitchedOn ? 0.f : P.ReachMeters;
	}

	inline float Distance(const Point& A, const Point& B)
	{
		const float DX = A.X - B.X, DY = A.Y - B.Y, DZ = A.Z - B.Z;
		return std::sqrt(DX * DX + DY * DY + DZ * DZ);
	}

	// Numbers the grids 0..N-1 and returns N. Power pieces (Reach > 0) join
	// when they are within the larger of their reaches; a consumer plugs
	// into the nearest power piece within PlugMeters.
	inline int Link(std::span<Point> Points)
	{
		int Grids = 0;
		for (Point& P : Points) P.Grid = -1;
		std::vector<int> Open;
		for (std::size_t Seed = 0; Seed < Points.size(); ++Seed)
		{
			if (Points[Seed].Reach <= 0.f || Points[Seed].Grid >= 0) continue;
			Points[Seed].Grid = Grids;
			Open.assign(1, int(Seed));
			while (!Open.empty())
			{
				const Point From = Points[std::size_t(Open.back())];
				Open.pop_back();
				for (std::size_t I = 0; I < Points.size(); ++I)
				{
					Point& To = Points[I];
					if (To.Reach <= 0.f || To.Grid >= 0) continue;
					if (Distance(From, To) <= std::max(From.Reach, To.Reach))
					{
						To.Grid = Grids;
						Open.push_back(int(I));
					}
				}
			}
			++Grids;
		}
		for (Point& P : Points)
		{
			if (P.Reach > 0.f) continue;
			float Best = PlugMeters;
			for (const Point& Node : Points)
			{
				if (Node.Reach <= 0.f) continue;
				const float D = Distance(P, Node);
				if (D <= Best) { Best = D; P.Grid = Node.Grid; }
			}
		}
		return Grids;
	}

	// ── The overview of one grid ────────────────────────────────────
	struct View
	{
		State Now = State::Unplugged;
		float CanMakeKW = 0.f;      // sun, wind and generators with fuel, right now
		float NeedsKW = 0.f;
		float BatteryKW = 0.f;      // + filling, - draining
		float StoredKWh = 0.f;
		float CapacityKWh = 0.f;
		float DryKW = 0.f;          // generators that are on and have no fuel
		float OffKW = 0.f;          // sources switched off by hand, at their rating
		float CoveredKW = 0.f;      // what trees and roofs take right now
		bool SolarWaits = false;    // a solar array, and it is night
	};
	// Hours until the banks are empty (they drain) or full (they fill). 0 = neither.
	inline constexpr float BankHours(const View& V)
	{
		if (V.BatteryKW < -0.001f) return V.StoredKWh / -V.BatteryKW;
		if (V.BatteryKW > 0.001f) return (V.CapacityKWh - V.StoredKWh) / V.BatteryKW;
		return 0.f;
	}
	// Banks that will be empty this soon count as a shortage already. Ours.
	inline constexpr float LowHours = 4.f;
	inline constexpr bool IsShort(const View& V)
	{
		if (V.NeedsKW <= 0.f || V.Now == State::Unplugged) return false;
		return V.Now != State::Powered || (V.BatteryKW < -0.001f && BankHours(V) < LowHours);
	}
	// What would help a grid that is short, a bit each, the easiest first.
	enum Help : unsigned { HelpFuel = 1, HelpSwitchOn = 2, HelpSky = 4, HelpBank = 8, HelpBuild = 16, HelpLess = 32 };
	inline constexpr unsigned WhatHelps(const View& V)
	{
		if (!IsShort(V)) return 0u;
		unsigned Out = 0u;
		if (V.DryKW > 0.f) Out |= HelpFuel;
		if (V.OffKW > 0.f) Out |= HelpSwitchOn;
		if (V.CoveredKW > 0.05f) Out |= HelpSky;
		if (V.SolarWaits && V.CapacityKWh <= 0.f) Out |= HelpBank;
		// When all of that is not enough, something has to be built or has to wait.
		if (!Out || V.CanMakeKW + V.DryKW + V.OffKW + V.CoveredKW < V.NeedsKW) Out |= HelpBuild | HelpLess;
		return Out;
	}

	// ── Words for the panel ─────────────────────────────────────────
	inline constexpr const char* StateWord(State Now)
	{
		return Now == State::Powered ? "Powered" : Now == State::Brownout ? "Brownout"
			: Now == State::NoPower ? "No power" : "Not connected";
	}

	// What to do about it, for a bench.
	inline constexpr const char* Advice(Need Wants, State Now)
	{
		if (Wants == Need::None) return "";
		if (Now == State::Powered)
			return Wants == Need::Optional ? "Running 25 % faster on power." : "Running at full speed.";
		if (Now == State::Unplugged)
			return Wants == Need::Optional
				? "Works by hand. Build a generator, battery or relay within 12 m to run it 25 % faster."
				: "Needs power. Build a generator, battery or relay within 12 m.";
		if (Now == State::Brownout)
			return Wants == Need::Optional
				? "The grid is short, so this bench gets no bonus. Add a generator or switch something off."
				: "The grid is short, so work is slow. Add fuel or a generator, or switch something off.";
		return Wants == Need::Optional
			? "The grid is down. The bench still works by hand. Fuel the generator or wait for sun or wind."
			: "The grid is down. Fuel the generator, charge a battery or wait for sun or wind.";
	}
}
