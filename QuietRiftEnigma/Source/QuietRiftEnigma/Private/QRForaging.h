#pragma once
#include "QRWildlands.h"

namespace QRForaging
{
	// Choose a dry approach from either bank. Follow the actual pond
	// outline even where the winding channel widens into the basin.
	struct Shore { double X, Y, Z, Facing; };
	// Same diagonal as the clipped procedural water. A contour of the
	// analytical noise alone can miss the visible shoreline at bends.
	inline double Depth(std::uint32_t Seed, double X, double Y)
	{
		constexpr double P = QRClearing::Pitch;
		const double A = std::floor(X/P)*P, B = std::floor(Y/P)*P;
		const double U=(X-A)/P, V=(Y-B)/P;
		auto D = [=](double I,double J){return QRWildlands::Sample(Seed,I,J).Depth;};
		if (U+V<=1) return D(A,B)*(1-U-V)+D(A+P,B)*U+D(A,B+P)*V;
		return D(A+P,B+P)*(U+V-1)+D(A+P,B)*(1-V)+D(A,B+P)*(1-U);
	}
	inline Shore BankGoal(std::uint32_t Seed, double X, double Y, double Spread)
	{
		const double Row = std::clamp(Y+Spread,-120.,120.);
		const double Center = QRWildlands::ChannelX(Seed,Row);
		double Wet = Center, Dry = Center + (X<Center ? -44. : 44.);
		for (int I=0; I<15; ++I)
		{
			const double At = (Wet+Dry)*.5;
			if (Depth(Seed,At,Row)>0) Wet=At;
			else Dry=At;
		}
		Dry += X<Center ? -.7 : .7;
		return {Dry, Row, QRWildlands::LocalHeight(Seed,Dry,Row), Center<Dry ? -1. : 1.};
	}

	inline bool AtWater(double DistanceCm, double FloorErrorCm, bool Available)
	{
		return Available && DistanceCm <= 120 && std::abs(FloorErrorCm) <= 85;
	}

	enum class EAmbush { Watch, Rest, Surface, Settle, Active };

	inline EAmbush Ambush(bool Hidden, bool Fleeing, bool HasTarget, double Now,
		double SurfacedAt, double Cooldown, double RestUntil)
	{
		if (Hidden && Fleeing) return EAmbush::Surface;
		if (Hidden) return Now < RestUntil ? EAmbush::Rest : EAmbush::Watch;
		if (!Fleeing && !HasTarget && Now-SurfacedAt >= Cooldown) return EAmbush::Settle;
		return EAmbush::Active;
	}

	inline bool AbandonHunt(double Now, double LastSeen, double Start, double Remember)
	{
		return Now >= Remember && (Now-LastSeen >= 3.5 || Now-Start >= 24.);
	}
}
