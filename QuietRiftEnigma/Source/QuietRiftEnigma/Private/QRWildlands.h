#pragma once

#include "QRClearingLayout.h"
#include <algorithm>

// Metres. Close terrain and water are in pod-local space. The outer relief
// and woodland lattice use world XY so tile order never affects a sample.
namespace QRWildlands
{
	using QRClearing::Fade;
	using QRClearing::Noise;
	using QRClearing::Random;
	constexpr int FirstVersion = 4;
	constexpr int HalfMap = 4000;
	constexpr int Sector = 1000;
	constexpr int Across = 2 * HalfMap / Sector;
	constexpr int Steps = 50;
	constexpr int Pitch = Sector / Steps;

	// Two shallow, winding arms meet in a tarn east of the grazing meadow.
	// The level rises upstream. Clamp the bank to a gentle rise near water
	// so even a high underlying ridge cannot leave a vertical wall.
	inline double ChannelX(std::uint32_t Seed, double Y)
	{
		const double Phase = Random(Seed,17,41) * 6.28;
		return 124 + 12 * std::sin(Y / 30 + Phase) + 5 * std::sin(Y / 13 - Phase);
	}

	inline double Bank(std::uint32_t Seed, double X, double Y)
	{
		if (X < -90 || X > 345 || std::abs(Y) > 325) return 180;
		const double V = std::clamp(Y,-126.0,126.0);
		const double Bend = ChannelX(Seed,V);
		const double River = std::hypot(X - Bend,Y - V) - 7.5 - 2 * Noise(Seed,X/23,Y/18);
		const double Pond = std::hypot((X - ChannelX(Seed,0)) * 1.1,Y * .76)
			- 21 - 6 * Noise(Seed ^ 0xfa45u,X/16,Y/20);
		return std::min(River,Pond);
	}

	inline bool CreekPath(double X, double Y)
	{
		return X >= 58 && X <= 145 && std::abs(Y - 4*std::sin(X/16)) < 5.5;
	}

	inline double Level(double Y)
	{
		const double Up = std::max(0.0, std::abs(Y) - 42);
		return 1.25 + Up * Up * .00028;
	}

	inline double LocalHeight(std::uint32_t Seed, double X, double Y)
	{
		const double Raw = QRClearing::Height(Seed,X,Y);
		const double D = Bank(Seed,X,Y);
		if (D >= 170) return Raw;
		const double Bed = Level(Y) - .52 + 1.65 * Fade((D + 4) / 10);
		// Limit the cut itself, not just the horizontal blend distance.
		// That keeps a 40 m ridge from collapsing into a steep cliff.
		const double Run = std::max(0.0,D - 8);
		if (Raw >= Bed) return std::min(Raw, Bed + .40 * Run);
		const double Rise = (1 - Fade(Run/21)) * Fade((X - 68) / 12);
		return Raw + (Bed - Raw) * Rise;
	}

	// Signed depth at a 4 m terrain vertex. The negative mask beyond
	// the bank prevents the water sheet from reappearing on low ground.
	struct WaterVertex { double X, Y, Z, Depth; };
	inline WaterVertex Sample(std::uint32_t Seed, double X, double Y)
	{
		const double Z = Level(Y);
		return {X,Y,Z,Bank(Seed,X,Y) <= 8 ? Z - LocalHeight(Seed,X,Y) : -1.0};
	}

	// Clip each triangle against signed depth, matching the exact diagonal
	// and piecewise linear heights of the collision mesh. No square pool rim.
	template<typename Emit>
	void Clip(const WaterVertex& A, const WaterVertex& B, const WaterVertex& C, Emit Triangle)
	{
		WaterVertex Poly[4];
		int Count = 0;
		WaterVertex Prev = C;
		for (const WaterVertex& P : {A,B,C})
		{
			if ((Prev.Depth > 0) != (P.Depth > 0))
			{
				const double T = Prev.Depth / (Prev.Depth - P.Depth);
				Poly[Count++] = {Prev.X + (P.X-Prev.X)*T, Prev.Y + (P.Y-Prev.Y)*T,
					Prev.Z + (P.Z-Prev.Z)*T, 0};
			}
			if (P.Depth > 0) Poly[Count++] = P;
			Prev = P;
		}
		for (int I = 2; I < Count; ++I) Triangle(Poly[0],Poly[I-1],Poly[I]);
	}

	template<typename Emit>
	void WaterSurface(std::uint32_t Seed, Emit Triangle)
	{
		constexpr int P = QRClearing::Pitch;
		for (int Y=-144; Y<144; Y+=P)
		for (int X=72; X<180; X+=P)
		{
			const WaterVertex A = Sample(Seed,X,Y), B = Sample(Seed,X,Y+P);
			const WaterVertex C = Sample(Seed,X+P,Y), D = Sample(Seed,X+P,Y+P);
			Clip(A,B,C,Triangle);
			Clip(C,B,D,Triangle);
		}
	}

	inline double Relief(std::uint32_t Seed, double X, double Y, double FromPod, double FromPad)
	{
		const double Edge = HalfMap - std::max(std::abs(X),std::abs(Y));
		const double Weight = Fade((FromPod - 395) / 155) * Fade(FromPad / 158) * Fade(Edge / 145);
		if (Weight <= 0) return -.65;
		const double Valley = Noise(Seed ^ 0x5231u,X/570,Y/400);
		const double Ridge = Noise(Seed ^ 0x7e13u,(X + .43 * Y)/203,(Y - .43 * X)/311);
		const double Spur = Noise(Seed ^ 0x148bu,X/78,Y/74);
		return -.65 + Weight * (2 + 18*Valley*Valley + 26*Ridge*Ridge + 5*Spur);
	}
}
