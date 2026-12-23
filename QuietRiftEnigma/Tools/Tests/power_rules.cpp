// g++ -std=c++20 -Wall -Wextra -Werror -I Source/QRLogistics/Public Tools/Tests/power_rules.cpp -o /tmp/pw && /tmp/pw
#include "QRPowerRules.h"
#include <cassert>
#include <iostream>
#include <string>

namespace
{
	bool Near(float A, float B, float Eps = 1e-3f) { return std::fabs(A - B) < Eps; }
}

int main()
{
	using namespace QRPower;

	// pieces: GDD 8.3 / 8.4 numbers
	assert(Find("PL_FUEL_GEN_T1")->OutputKW == 3.0f && Find("PL_SOLAR_ARRAY_T1")->OutputKW == 1.2f);
	assert(Find("PL_WIND_SPIRE_T1")->OutputKW == 1.0f && Find("PL_BATTERY_BANK_T1")->CapacityKWh == 8.0f);
	assert(Near(Find("PL_POWER_RELAY_T0")->LoadKW, 0.02f) && Near(Find("PL_FLOODLIGHT_POST_T1")->LoadKW, 0.10f));
	assert(Near(Find("PL_HEATER_MODULE_T1")->LoadKW, 0.25f) && Find("PL_NOPE") == nullptr);
	for (const Piece& P : Pieces) assert(IsNode(P.What) == (P.ReachMeters > 0.f));

	// the beacon: a heavy load no two sources carry together, three generators do
	{
		const Piece* Beacon = Find("PL_BEACON_ARRAY");
		assert(Beacon && Beacon->What == Kind::Beacon && Beacon->LoadKW == BeaconKW && Beacon->CapacityKWh == SignalHours);
		GridIn In; In.HasNode = true; In.LoadKW = BeaconKW;
		In.GeneratorKW = 2.f * Find("PL_FUEL_GEN_T1")->OutputKW;
		assert(Solve(In, 0.1f).Now == State::Brownout && !OnAir(Solve(In, 0.1f).Now));
		In.GeneratorKW = 3.f * Find("PL_FUEL_GEN_T1")->OutputKW;
		assert(OnAir(Solve(In, 0.1f).Now) && Near(Solve(In, 0.1f).GeneratorShare, 8.f / 9.f));

		// a day in two-second steps (0.04 h) and it is heard, for good
		float Sent = 0.f;
		int Steps = 0;
		while (!Heard(Sent)) { Sent = Signal(Sent, true, 0.04f); assert(++Steps < 1000); }
		assert(Steps > 590 && Steps < 605);
		assert(Signal(Sent, false, 100.f) == SignalHours);
		// an hour of silence costs two in all, and nobody goes below nothing
		Sent = Signal(Signal(10.f, false, 1.f), true, 1.f);
		assert(Near(Sent, 10.f) && Signal(0.5f, false, 3.f) == 0.f && Signal(23.f, true, 9.f) == SignalHours);
		assert(BeaconRaidGap > 0.f && BeaconRaidGap < 1.f);
	}

	// station canon
	assert(StationNeed("Station.Workbench") == Need::None && StationNeed("Station.Sawbench") == Need::None);
	assert(StationNeed("Station.Cookfire") == Need::None && StationNeed("Station.AnvilForge") == Need::None);
	assert(StationNeed("Station.Kiln") == Need::None && StationNeed("Station.KilnOven") == Need::None);
	assert(StationNeed("Station.ResearchBench") == Need::None);
	assert(StationNeed("Station.Grinder") == Need::Optional && StationNeed("Station.MachineBench") == Need::Optional);
	assert(StationNeed("Station.ArmoryBench") == Need::Optional);
	assert(StationNeed("Station.ElectronicsBench") == Need::Required && StationNeed("Station.ChemBench") == Need::Required);
	assert(StationNeed("Station.PolymerVat") == Need::Required && StationNeed("Station.RemnantPrinter") == Need::Required);
	for (const char* Tag : {"Station.Grinder", "Station.MachineBench", "Station.ArmoryBench", "Station.ElectronicsBench",
		"Station.ChemBench", "Station.PolymerVat", "Station.RemnantPrinter"})
		assert(StationLoadKW(Tag) > 0.f);
	assert(StationLoadKW("Station.Workbench") == 0.f);
	// "Yes+Stabilizer": the printer only, and what needs one needs power too
	for (const char* Tag : {"Station.Grinder", "Station.MachineBench", "Station.ElectronicsBench", "Station.ChemBench",
		"Station.PolymerVat", "Station.Workbench"})
		assert(!NeedsStabilizer(Tag));
	assert(NeedsStabilizer("Station.RemnantPrinter") && std::string_view(StabilizerId) == "REF_INVERTER_MODULE");

	// throttle: GDD formula
	assert(Near(Throttle(0.f), 0.35f) && Near(Throttle(1.f), 1.f) && Near(Throttle(0.5f), 0.675f) && Near(Throttle(3.f), 1.f));

	// sun: none at night, most at noon, less in dust
	assert(SolarFactor(0.75f, Sky::Clear) == 0.f && SolarFactor(0.5f, Sky::Clear) == 0.f);
	assert(Near(SolarFactor(0.25f, Sky::Clear), 1.f) && Near(SolarFactor(0.25f, Sky::DustStorm), 0.25f));
	assert(SolarFactor(0.1f, Sky::Clear) > 0.f && SolarFactor(1.25f, Sky::Clear) > 0.99f);
	// wind: always some, full in a dust storm
	for (float H = 0.f; H < 30.f; H += 0.5f)
	{
		const float W = WindFactor(H, Sky::Clear);
		assert(W >= 0.299f && W <= 1.001f && WindFactor(H, Sky::HeatWave) < W + 1e-6f);
	}
	assert(WindFactor(3.f, Sky::DustStorm) == 1.f && Near(WindFactor(3.f, Sky::IceFog), 0.15f));

	// no power piece: unplugged
	assert(Solve({}, 0.1f).Now == State::Unplugged);

	// generator covers the load: powered, burns in proportion, idles at 25 %
	{
		GridIn In; In.HasNode = true; In.GeneratorKW = 3.f; In.LoadKW = 1.5f;
		const GridOut Out = Solve(In, 0.1f);
		assert(Out.Now == State::Powered && Near(Out.Ratio, 1.f) && Near(Out.GeneratorShare, 0.5f) && Out.Lights);
		In.LoadKW = 0.1f;
		assert(Near(Solve(In, 0.1f).GeneratorShare, GeneratorIdle));
		In.LoadKW = 0.f;
		assert(Solve(In, 0.1f).GeneratorShare == 0.f);            // nothing wants it: it stops
	}
	// sun first: the generator only makes up the rest
	{
		GridIn In; In.HasNode = true; In.RenewableKW = 1.f; In.GeneratorKW = 3.f; In.LoadKW = 2.5f;
		const GridOut Out = Solve(In, 0.1f);
		assert(Out.Now == State::Powered && Near(Out.GeneratorShare, 0.5f));
	}
	// spare supply charges, at most 2 kW a bank, never past full
	{
		GridIn In; In.HasNode = true; In.GeneratorKW = 3.f; In.LoadKW = 0.5f; In.Batteries = 1; In.CapacityKWh = 8.f;
		GridOut Out = Solve(In, 1.f);
		assert(Out.Now == State::Powered && Near(Out.BatteryKW, 2.f) && Near(Out.StoredKWh, 2.f) && Near(Out.GeneratorShare, 2.5f / 3.f));
		In.StoredKWh = 7.5f;
		Out = Solve(In, 1.f);
		assert(Near(Out.StoredKWh, 8.f) && Near(Out.BatteryKW, 0.5f));
		In.StoredKWh = 8.f;
		Out = Solve(In, 1.f);
		assert(Near(Out.BatteryKW, 0.f) && Near(Out.GeneratorShare, GeneratorIdle));
	}
	// batteries carry the night, then the grid drops
	{
		GridIn In; In.HasNode = true; In.LoadKW = 1.f; In.Batteries = 1; In.CapacityKWh = 8.f; In.StoredKWh = 8.f;
		int Steps = 0;
		for (;; ++Steps)
		{
			const GridOut Out = Solve(In, 0.5f);
			if (Out.Now != State::Powered) { assert(Out.Now == State::NoPower && Out.StoredKWh < 0.26f); break; }
			assert(Out.BatteryKW < 0.f);
			In.StoredKWh = Out.StoredKWh;
			assert(Steps < 100);
		}
		assert(Steps == 16);                                       // 8 kWh at 1 kW = 8 hours
	}
	// an almost empty bank beside a little sun: long stretches, no blinking
	for (const float Sun : { 0.f, 0.05f, 0.2f, 0.24f })
	{
		GridIn In; In.HasNode = true; In.RenewableKW = Sun; In.LoadKW = 1.f; In.Batteries = 1; In.CapacityKWh = 8.f; In.StoredKWh = 0.3f;
		int Changes = 0, On = 0, LeastOn = 1000;
		constexpr int Seconds = 3600;                              // three days, one second a step
		for (int I = 0; I < Seconds; ++I)
		{
			const GridOut Out = Solve(In, 24.f / 1200.f);
			assert(Out.Now == State::Powered || Out.Now == State::NoPower);
			const bool Trips = Out.Now == State::NoPower;
			if (Trips != In.Tripped) { ++Changes; if (Trips) { LeastOn = std::min(LeastOn, On); On = 0; } }
			if (!Trips) ++On;
			In.Tripped = Trips; In.StoredKWh = Out.StoredKWh;
		}
		assert(LeastOn >= 9 && Changes <= Seconds / 30);
		if (Sun == 0.f) assert(Changes == 1);
	}
	// a full bank still starts a cold grid
	{
		GridIn In; In.HasNode = In.Tripped = true; In.LoadKW = 2.f; In.Batteries = 1; In.CapacityKWh = 8.f; In.StoredKWh = 1.1f;
		assert(Solve(In, 0.02f).Now == State::Powered);
		In.StoredKWh = 0.9f;
		assert(Solve(In, 0.02f).Now == State::NoPower);
	}
	// brownout: short supply slows needed benches, lights out under 60 %
	{
		GridIn In; In.HasNode = true; In.RenewableKW = 0.8f; In.LoadKW = 1.f;
		GridOut Out = Solve(In, 0.1f);
		assert(Out.Now == State::Brownout && Near(Out.Ratio, 0.8f) && Out.Lights);
		assert(Near(BenchRate(Need::Required, Out.Now, Out.Ratio), 0.87f) && BenchRate(Need::Optional, Out.Now, Out.Ratio) == 1.f);
		In.RenewableKW = 0.5f;
		Out = Solve(In, 0.1f);
		assert(Out.Now == State::Brownout && !Out.Lights);
		In.RenewableKW = 0.2f;                                     // under a quarter: breaker opens
		Out = Solve(In, 0.1f);
		assert(Out.Now == State::NoPower && Out.Ratio == 0.f && BenchRate(Need::Required, Out.Now, Out.Ratio) == 0.f);
		assert(BenchRate(Need::Optional, Out.Now, Out.Ratio) == 1.f);   // still works by hand
	}
	// a tripped grid keeps its battery and still charges it from the sun
	{
		GridIn In; In.HasNode = true; In.RenewableKW = 0.2f; In.LoadKW = 20.f; In.Batteries = 1; In.CapacityKWh = 8.f; In.StoredKWh = 1.f;
		const GridOut Out = Solve(In, 1.f);
		assert(Out.Now == State::NoPower && Near(Out.StoredKWh, 1.2f));
	}
	// a tripped grid with nothing to charge does not burn fuel; with a bank it runs only for the bank
	{
		GridIn In; In.HasNode = true; In.GeneratorKW = 3.f; In.LoadKW = 20.f;
		GridOut Out = Solve(In, 0.1f);
		assert(Out.Now == State::NoPower && Out.GeneratorShare == 0.f);
		In.Batteries = 1; In.CapacityKWh = 8.f;
		Out = Solve(In, 0.1f);
		assert(Out.Now == State::Brownout || Out.Now == State::NoPower);
		In.LoadKW = 40.f; In.StoredKWh = 0.f;
		Out = Solve(In, 0.1f);
		assert(Out.Now == State::NoPower && Near(Out.BatteryKW, 2.f) && Near(Out.GeneratorShare, 2.f / 3.f));
	}
	// battery discharge is capped at 4 kW a bank
	{
		GridIn In; In.HasNode = true; In.LoadKW = 8.f; In.Batteries = 1; In.CapacityKWh = 8.f; In.StoredKWh = 8.f;
		const GridOut Out = Solve(In, 0.1f);
		assert(Out.Now == State::Brownout && Near(Out.Ratio, 0.5f) && Near(Out.BatteryKW, -4.f));
	}
	assert(BenchRate(Need::Optional, State::Powered, 1.f) == OptionalBoost && BenchRate(Need::None, State::NoPower, 0.f) == 1.f);
	assert(BenchRate(Need::Required, State::Unplugged, 0.f) == 0.f && BenchRate(Need::Required, State::Powered, 1.f) == 1.f);

	// linking: generator, relay chain, a bench in reach, one out of reach, a second grid
	{
		std::vector<Point> P(7);
		P[0] = {0, 0, 0, NodeMeters};          // generator
		P[1] = {25, 0, 0, RelayMeters};        // relay 25 m away: joins by the relay's reach
		P[2] = {50, 0, 0, RelayMeters};        // second relay
		P[3] = {58, 0, 0, 0};                  // bench 8 m from the second relay
		P[4] = {75, 0, 0, 0};                  // bench 25 m from it: too far
		P[5] = {300, 0, 0, NodeMeters};        // a solar array on its own
		P[6] = {305, 5, 0, 0};                 // a lamp by it
		assert(Link(P) == 2);
		assert(P[0].Grid == 0 && P[1].Grid == 0 && P[2].Grid == 0 && P[3].Grid == 0);
		assert(P[4].Grid == -1 && P[5].Grid == 1 && P[6].Grid == 1);
		// the second relay switched off carries nothing: it hangs on no line, and the bench behind it is cut off
		const Piece* Mast = Find("PL_POWER_RELAY_T0");
		assert(Mast && Mast->What == Kind::Relay && ReachNow(*Mast, true) == RelayMeters && ReachNow(*Mast, false) == 0.f);
		P[2].Reach = ReachNow(*Mast, false);
		assert(Link(P) == 2 && P[1].Grid == 0 && P[2].Grid == -1 && P[3].Grid == -1 && P[5].Grid == 1);
		// two generators 20 m apart do not join without a relay
		std::vector<Point> Q(2);
		Q[0] = {0, 0, 0, NodeMeters};
		Q[1] = {20, 0, 0, NodeMeters};
		assert(Link(Q) == 2 && Q[0].Grid != Q[1].Grid);
		std::vector<Point> None;
		assert(Link(None) == 0);
	}

	// words
	assert(std::string(StateWord(State::Brownout)) == "Brownout" && std::string(Advice(Need::None, State::NoPower)).empty());
	for (State S : {State::Unplugged, State::NoPower, State::Brownout, State::Powered})
		for (Need N : {Need::Optional, Need::Required})
			assert(std::string(Advice(N, S)).size() > 10);

	// open sky: panels and spires only, less under trees, next to nothing under a roof, and always with a reason
	for (const Piece& P : Pieces)
	{
		const bool Sky = P.What == Kind::Solar || P.What == Kind::Wind;
		assert(SkyShare(P.What, 0.f) == 1.f && std::string(CoverNote(P.What, 0.f)).empty());
		for (float Cover : {0.5f, 1.f})
			assert((SkyShare(P.What, Cover) < 1.f) == Sky && std::string(CoverNote(P.What, Cover)).empty() != Sky);
	}
	assert(SkyShare(Kind::Solar, 0.5f) == 0.4f && SkyShare(Kind::Solar, 1.f) == 0.f);
	assert(SkyShare(Kind::Wind, 0.5f) > SkyShare(Kind::Wind, 1.f) && SkyShare(Kind::Wind, 1.f) > 0.f);

	// a night slept through, in steps: the generator burns what the load asks for and the lamp goes out with it
	assert(Near(SkipStep(12.f), 0.25f) && SkipStep(240.f) > 0.25f && 240.f / SkipStep(240.f) <= MaxSkipSteps + .5f);
	{
		// 1 kW of load, a generator with four charcoal pieces: 960 s of fuel, 19.2 hours at full load
		auto Night = [](float Fuel, float Stored, int Banks, float From, float Sleep, float& DarkFrom)
		{
			State Last = State::Powered;
			float Sent = 0.f;
			DarkFrom = -1.f;
			for (float Done = 0.f; Done < Sleep - .001f; Done += SkipStep(Sleep))
			{
				GridIn In; In.HasNode = true; In.LoadKW = 1.f; In.Tripped = Last == State::NoPower;
				In.GeneratorKW = Fuel > 0.f ? 3.f : 0.f;
				In.RenewableKW = 1.2f * SolarFactor((From + Done) / 24.f, Sky::Clear);
				In.Batteries = Banks; In.CapacityKWh = 8.f * float(Banks); In.StoredKWh = Stored;
				const GridOut Out = Solve(In, SkipStep(Sleep));
				Fuel -= SkipStep(Sleep) * 50.f * Out.GeneratorShare;     // 50 real seconds an hour
				Stored = Out.StoredKWh;
				Last = Out.Now;
				if (Last == State::NoPower && DarkFrom < 0.f) DarkFrom = From + Done;
				Sent = Signal(Sent, OnAir(Last), SkipStep(Sleep));
			}
			return Sent;
		};
		float Dark = 0.f;
		// one third load costs a third of the fuel: 960 s last the night
		assert(Near(Night(960.f, 0.f, 0, 12.f, 12.f, Dark), 12.f) && Dark < 0.f);
		// one piece of charcoal lasts a good fourteen hours at that load, one branch does not last an hour
		assert(Night(240.f, 0.f, 0, 12.f, 12.f, Dark) > 11.f && Dark < 0.f);
		assert(Night(15.f, 0.f, 0, 12.f, 12.f, Dark) < 1.f && Dark > 12.f && Dark < 13.5f);
		// no fuel at all, a full bank: about eight hours, and the beacon's count runs back after it
		const float Bank = Night(0.f, 8.f, 1, 12.f, 12.f, Dark);
		assert(Dark > 19.f && Dark < 20.5f && Bank < 5.f);
		// nothing at all: silent from the first step, until the sun is high enough
		assert(Night(0.f, 0.f, 0, 12.f, 12.f, Dark) == 0.f && Near(Dark, 12.f));
	}
	// what a generator gives is told apart from what it could give
	{
		GridIn In; In.HasNode = true; In.GeneratorKW = 3.f; In.LoadKW = 0.3f;
		const GridOut Out = Solve(In, 0.1f);
		assert(Near(Out.GeneratorKW, 0.3f) && Out.GeneratorShare == GeneratorIdle);
	}

	// the overview: what would help, easiest first, and nothing where nothing is short
	{
		View V; V.Now = State::Powered; V.CanMakeKW = 3.f; V.NeedsKW = 1.f;
		assert(!IsShort(V) && WhatHelps(V) == 0u && BankHours(V) == 0.f);
		// the banks carry the rest: fine for a night, a warning for an hour
		V.CanMakeKW = 0.f; V.BatteryKW = -1.f; V.StoredKWh = 8.f; V.CapacityKWh = 8.f;
		assert(!IsShort(V) && Near(BankHours(V), 8.f));
		V.StoredKWh = 1.f;
		assert(IsShort(V) && (WhatHelps(V) & HelpBuild));
		V.BatteryKW = 2.f; V.StoredKWh = 4.f;
		assert(Near(BankHours(V), 2.f) && !IsShort(V));

		V = View(); V.Now = State::NoPower; V.NeedsKW = 2.f; V.DryKW = 3.f;
		assert(WhatHelps(V) == HelpFuel);                      // fuel alone does it
		V.NeedsKW = 5.f; V.OffKW = 1.f;
		assert(WhatHelps(V) == (HelpFuel | HelpSwitchOn | HelpBuild | HelpLess));
		V = View(); V.Now = State::Brownout; V.NeedsKW = 1.f; V.CanMakeKW = 0.5f; V.CoveredKW = 0.7f;
		assert(WhatHelps(V) == HelpSky);
		V = View(); V.Now = State::NoPower; V.NeedsKW = 0.5f; V.SolarWaits = true;
		assert(WhatHelps(V) == (HelpBank | HelpBuild | HelpLess));
		V.NeedsKW = 0.f;
		assert(WhatHelps(V) == 0u);                            // nothing asks for power
		V.NeedsKW = 1.f; V.Now = State::Unplugged;
		assert(!IsShort(V));
	}

	std::cout << "power rules ok\n";
	return 0;
}
