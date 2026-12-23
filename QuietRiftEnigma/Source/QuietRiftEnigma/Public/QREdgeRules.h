#pragma once
#include <algorithm>
#include <cmath>

// The rim of the world: a belt of dust where the wind only gets stronger, and
// a wall in it that nobody passes. The bible asks for both and gives the
// belt's width; how hard it blows is ours. Metres from the middle of the map.
// Engine-free: Tools/Tests/edge_rules.cpp runs it.
namespace QREdge
{
	constexpr double WallGapM = 40.0;    // the wall stands this far inside the last ground
	constexpr double AheadM   = 60.0;    // first gusts, while the air is still good
	constexpr double ForgetM  = 200.0;   // this far back in, and it is all said again next time

	struct FRim
	{
		double InnerM = 0.0;   // the belt begins
		double WallM  = 0.0;
		constexpr bool Exists() const { return InnerM > 0.0 && WallM > InnerM; }
	};
	// The belt of UQRWorldGenSubsystem::GenerateCellRows: five kilometres, and
	// no more than 15 % of the way out on a small map.
	constexpr FRim Rim(double SizeKm, double BeltM)
	{
		const double Half = SizeKm * 500.0;
		if (Half <= 0.0 || BeltM <= 0.0) return {};
		const double Belt = BeltM < Half * 0.15 ? BeltM : Half * 0.15;
		return {Half - Belt, Half - WallGapM};
	}

	// 0 outside the belt, 1 at the wall and behind it.
	constexpr double Depth(const FRim& R, double DistM)
	{
		return R.Exists() ? std::clamp((DistM - R.InnerM) / (R.WallM - R.InnerM), 0.0, 1.0) : 0.0;
	}
	// The dust starts a little before the belt does. 0..1.
	constexpr double Dust(const FRim& R, double DistM)
	{
		if (!R.Exists()) return 0.0;
		const double First = std::clamp((DistM - R.InnerM + AheadM) / AheadM, 0.0, 1.0);
		return 0.25 * First + 0.75 * Depth(R, DistM);
	}

	// The share of a step outward that the wind takes. At the wall: all of it.
	constexpr double Push(double Deep)
	{
		const double D = std::clamp(Deep, 0.0, 1.0);
		return D >= 1.0 ? 1.0 : D < 0.9 ? 0.7 * (D / 0.9) * (D / 0.9) : 0.7 + 3.0 * (D - 0.9);
	}
	struct FStep { double X = 0.0, Y = 0.0; };
	// What is left of a step at a place (AtX, AtY from the middle). Only the
	// part that leads outward gets smaller: along the rim and back is free.
	inline FStep Lean(FStep Wish, double AtX, double AtY, double Deep)
	{
		const double Far = std::hypot(AtX, AtY);
		if (Far <= 0.0 || Deep <= 0.0) return Wish;
		const double Ox = AtX / Far, Oy = AtY / Far, Out = Wish.X * Ox + Wish.Y * Oy;
		if (Out <= 0.0) return Wish;
		const double Lost = Out * Push(Deep);
		return {Wish.X - Ox * Lost, Wish.Y - Oy * Lost};
	}

	// Times the belt's drain on the breath, and the wear on a filter.
	constexpr double Air(double Deep) { return Deep <= 0.0 ? 1.0 : 0.6 + 1.2 * std::min(Deep, 1.0); }

	// What there is to say on the way out, once each.
	enum class EWord : unsigned char { None, Ahead, Deep, Wall };
	constexpr EWord WordAt(const FRim& R, double DistM)
	{
		if (!R.Exists() || DistM < R.InnerM - AheadM) return EWord::None;
		const double D = Depth(R, DistM);
		return D >= 0.97 ? EWord::Wall : D >= 0.45 ? EWord::Deep : EWord::Ahead;
	}
	// In the dust nobody can say where on the map they stand.
	constexpr bool Lost(const FRim& R, double DistM) { return Depth(R, DistM) > 0.0; }
	constexpr bool Forgets(const FRim& R, double DistM) { return !R.Exists() || DistM < R.InnerM - ForgetM; }

	// ── No ground under the feet ────────────────────────────────
	// A hole in the land, or the end of it, is not the player's mistake.
	constexpr double FellCm    = 3000.0;     // this far below where they last stood
	constexpr double NothingCm = 200000.0;   // and no ground for this much further
}
