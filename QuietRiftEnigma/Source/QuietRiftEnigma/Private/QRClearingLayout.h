#pragma once

#include <cmath>
#include <cstdint>

// Local metres relative to the actual safe start, including the smaller
// dev floor's fallback. No draws from worldgen, loot or resource streams.
namespace QRClearing
{
	constexpr int Half = 96;
	constexpr int Pitch = 4;
	constexpr int Side = 2 * Half + 1;
	constexpr int Extent = Half * Pitch;
	constexpr double Pad = 0.16;

	inline double Fade(double X)
	{
		if (X <= 0) return 0;
		if (X >= 1) return 1;
		return X * X * (3 - 2 * X);
	}

	inline double Random(std::uint32_t Seed, int I, int J)
	{
		std::uint32_t V = Seed ^ (std::uint32_t(I) * 0x9e3779b9u) ^ (std::uint32_t(J) * 0x85ebca6bu);
		V ^= V >> 16;
		V *= 0x7feb352du;
		V ^= V >> 15;
		V *= 0x846ca68bu;
		V ^= V >> 16;
		return (V >> 8) / 16777216.0;
	}

	inline double Noise(std::uint32_t Seed, double X, double Y)
	{
		const int I = int(std::floor(X)), J = int(std::floor(Y));
		const double U = Fade(X - I), V = Fade(Y - J);
		const double A = Random(Seed, I, J) * (1 - U) + Random(Seed, I + 1, J) * U;
		const double B = Random(Seed, I, J + 1) * (1 - U) + Random(Seed, I + 1, J + 1) * U;
		return A * (1 - V) + B * V;
	}

	inline double Height(std::uint32_t Seed, double X, double Y)
	{
		const double R = std::sqrt(X * X + Y * Y);
		const double Rim = Fade((Extent - R) / 125.0);
		if (Rim <= 0) return -0.35;
		if (R <= 53) return Pad;
		const double Fold = Noise(Seed ^ 0x9157u, (X + Y * .42) / 105, (Y - X * .42) / 146);
		const double Spurs = Noise(Seed ^ 0xab73u, X / 49, Y / 49);
		const double Hummocks = Noise(Seed ^ 0xa57u, X / 17, Y / 17);
		const double Rise = Fade((R - 53) / 84) * (3 + 7 * Spurs + 1.45 * Hummocks);
		const double Ridge = Fade((R - 85) / 145) * (10 + 39 * Fold * Fold);
		return (Pad + Rise + Ridge + .35) * Rim - .35;
	}

	// Preserve the view from the pod to the grazing meadow and a path
	// along the debris trail. Other sides of the clearing close in sooner.
	inline bool Open(double X, double Y)
	{
		return (X > 0 && X < 69 && std::abs(Y) < 5 + X * .25)
			|| (X > 0 && X < 50 && std::abs(Y + .48 * X) < 7);
	}

	// Stable individual resource slots. Keep the 40 m villager ring clear.
	constexpr int TreeWidth = 19;
	constexpr int TreeCount = TreeWidth * TreeWidth;
	inline bool Tree(std::uint32_t Seed, int Index, double& X, double& Y)
	{
		const int I = Index % TreeWidth - 9, J = Index / TreeWidth - 9;
		X = I * 7 + 4 * Random(Seed ^ 0xe331u, I, J) - 2;
		Y = J * 7 + 4 * Random(Seed ^ 0xc509u, I, J) - 2;
		const double D2 = X * X + Y * Y;
		if (D2 < 24 * 24 || D2 > 66 * 66 || (D2 > 36 * 36 && D2 < 45 * 45) || Open(X, Y)) return false;
		if ((X - 23) * (X - 23) + (Y - 19) * (Y - 19) < 36) return false; // water
		return Random(Seed ^ 0x143u, I, J) < .42;
	}
}
