#pragma once

// Light in the hand and on the head. Engine-free; tested by
// Tools/Tests/carry_light.cpp.
//
// The Visual World Bible lights its nights and caves with headlamps and camp
// light; no document names a torch or gives a number, so the numbers are ours.
//
//   Resin Torch   made by hand from a stick, fiber and resin. It burns while it
//                 is in the hand; its durability is what is left of it.
//   Headlamp      carried anywhere in the pack, switched with L. Its durability
//                 is its charge; a Battery Cell from the pack goes in by itself
//                 when it runs dry, and a grid that has power fills it.

#include <cmath>

namespace QRCarryLight
{
	enum class EKind : unsigned char { None = 0, Torch = 1, Lamp = 2, Both = 3 };   // bits
	constexpr bool Has(EKind Lit, EKind What) { return (int(Lit) & int(What)) != 0; }

	constexpr const char* TorchId = "TOL_RESIN_TORCH";
	constexpr const char* LampId  = "EQP_HEADLAMP";
	constexpr const char* CellId  = "CON_BATTERY_CELL";

	constexpr double Full = 100.0, Spent = 1.0;     // at 0 the pack would call it broken
	constexpr double BurnsHours = 8.0;              // a torch: two thirds of a night
	constexpr double RainTimes = 3.0;               // rain eats it
	constexpr double RunsHours = 30.0;              // a lamp on one charge
	constexpr double FillsHours = 3.0;
	constexpr double StepHours = 0.1;               // at most this much at once: asleep nobody holds a light
	constexpr double LowAt = 15.0;                  // said once from here down

	constexpr double TorchAfter(double Left, double Hours, double Rain)
	{
		if (Hours <= 0.0 || Left <= 0.0) return Left > 0.0 ? Left : 0.0;
		const double Less = Left - (Hours < StepHours ? Hours : StepHours) * Full / BurnsHours * (1.0 + (RainTimes - 1.0) * Rain);
		return Less > 0.0 ? Less : 0.0;
	}
	constexpr double LampAfter(double Charge, double Hours, bool bOn, bool bPlugged)
	{
		if (Hours <= 0.0) return Charge;
		if (bPlugged)
		{
			const double More = Charge + Hours * (Full - Spent) / FillsHours;
			return More < Full ? More : Full;
		}
		if (!bOn || Charge <= Spent) return Charge;
		const double Less = Charge - (Hours < StepHours ? Hours : StepHours) * (Full - Spent) / RunsHours;
		return Less > Spent ? Less : Spent;
	}

	// A light is seen from farther off in the dark, and a flame farther still.
	constexpr double SeenTimes(EKind Lit, bool bDark)
	{
		return !bDark || Lit == EKind::None ? 1.0 : Has(Lit, EKind::Torch) ? 1.35 : 1.25;
	}

	// How bright, in candela, and how far it reaches, in centimetres. A power
	// lamp on the wall is about 19 candela, the cookfire's glow 2.
	struct FShine { double Candela, ReachCm, Red, Green, Blue; };
	constexpr FShine ShineOf(EKind Kind)
	{
		return Kind == EKind::Torch ? FShine{9.0, 1600.0, 1.0, 0.52, 0.19}
			: Kind == EKind::Lamp ? FShine{130.0, 4200.0, 0.93, 0.97, 1.0} : FShine{0.0, 0.0, 0.0, 0.0, 0.0};
	}
	constexpr double LampInnerDeg = 9.0, LampOuterDeg = 31.0;

	// A flame is never still: 0.78 to 1.12 of its light, and never a jump. In
	// its last tenth it gutters.
	inline double Flicker(double Seconds, double Left)
	{
		const double Calm = 0.95 + 0.07 * std::sin(Seconds * 9.1) + 0.05 * std::sin(Seconds * 23.7 + 1.3) + 0.05 * std::sin(Seconds * 4.3 + 0.7);
		const double End = Left >= 10.0 ? 1.0 : 0.45 + 0.055 * Left;
		return Calm * End;
	}
	// A lamp gets weaker only at the very end.
	constexpr double Fade(double Charge) { return Charge >= 10.0 ? 1.0 : 0.4 + 0.06 * Charge; }

	// What the carrier is told. Null: nothing to say.
	enum class ETold { Nothing, NoLight, TorchLow, TorchOut, LampLow, LampDry, FreshCell, Jammed };
	constexpr const char* Says(ETold What)
	{
		return What == ETold::NoLight ? "You carry no light. A torch burns in the hand; a headlamp works from the pack."
			: What == ETold::TorchLow ? "The torch burns low."
			: What == ETold::TorchOut ? "The torch is burnt out."
			: What == ETold::LampLow ? "The headlamp gets weak. It takes a Battery Cell, or an hour or two beside a grid that has power."
			: What == ETold::LampDry ? "The headlamp has run dry. It takes a Battery Cell, or an hour or two beside a grid that has power."
			: What == ETold::FreshCell ? "A fresh cell in the headlamp."
			: What == ETold::Jammed ? "The storm has put the headlamp out. A torch still burns." : nullptr;
	}
}
