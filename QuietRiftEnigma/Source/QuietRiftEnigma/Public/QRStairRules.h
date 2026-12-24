#pragma once

#include <algorithm>
#include <cmath>

// Stairs between two floors: where the slope lies in its tile, and where somebody
// walks next who wants to go up or down. Everything in cm, seen from the stairs:
// X the way they rise, Z 0 the floor they stand on. The flight fills the half of
// the tile with Y below 0, a landing at the height of the upper floor the other half.
// Used by QRFramePiece.cpp and QRStairs.cpp, tested in Tools/Tests/stair_rules.cpp.
namespace QRStairs
{
	inline constexpr double Half = 200.0, Rise = 320.0;
	// From the middle of somebody on two legs down to the floor they stand on.
	inline constexpr double SoleCm = 92.5;
	inline constexpr double LowX = -170.0, LowZ = 20.0, HighX = 177.0, Thick = 20.0;

	struct FAt { double X, Y, Z; };

	inline double Length() { return std::hypot(HighX - LowX, Rise - LowZ); }
	inline double PitchDegrees() { return std::atan2(Rise - LowZ, HighX - LowX) * 57.29577951308232; }
	// The middle of a box whose upper face is the slope.
	inline FAt Middle()
	{
		const double L = Length(), Sin = (Rise - LowZ) / L, Cos = (HighX - LowX) / L;
		return { (LowX + HighX) * 0.5 + Sin * Thick * 0.5, -Half * 0.5, (LowZ + Rise) * 0.5 - Cos * Thick * 0.5 };
	}
	constexpr double SlopeAt(double X)
	{
		return X <= LowX ? 0.0 : X >= HighX ? Rise : LowZ + (X - LowX) * (Rise - LowZ) / (HighX - LowX);
	}

	constexpr bool WantsUp(double GoalZ) { return GoalZ > Rise * 0.5; }
	constexpr double Off(double A) { return A < 0.0 ? -A : A; }

	// On the slope itself, between the lowest step and the top.
	constexpr bool OnFlight(FAt Me)
	{
		return Me.X > LowX && Me.X < HighX && Me.Y > -Half - 15.0 && Me.Y < 25.0 && Me.Z > 45.0 && Me.Z < 290.0
			&& Off(Me.Z - SlopeAt(Me.X)) < 60.0;
	}
	constexpr bool Below(FAt Me) { return Me.Z > -160.0 && Me.Z < Rise * 0.5; }
	constexpr bool Above(FAt Me) { return Me.Z >= 290.0 && Me.Z < Rise + 90.0; }

	// On the lowest steps with a goal on this floor beyond them: aside first, or they
	// walk up again.
	constexpr bool Aside(FAt Me, FAt Goal)
	{
		return Me.Z > -60.0 && Me.Z <= 45.0 && Me.X > LowX - 10.0 && Me.X < -125.0 && Me.Y > -Half - 5.0 && Me.Y < 25.0 && Goal.X > LowX;
	}

	// These stairs lead somebody who stands at Me towards Goal (both the soles of
	// their feet). Above the upper floor there may be another one with its own stairs.
	constexpr bool Lead(FAt Me, FAt Goal)
	{
		const bool bUp = WantsUp(Goal.Z);
		if (OnFlight(Me)) return true;
		if (bUp && Above(Me)) return Me.X > 130.0 && Me.X < 215.0 && Me.Y < 20.0 && Me.Y > -Half - 5.0 && Goal.X < 150.0 && Goal.Z < Rise + 90.0;
		return bUp ? Below(Me) && Goal.Z > Rise - 70.0 && Goal.Z < Rise * 3.0 + 90.0 : Above(Me) || Aside(Me, Goal);
	}

	// Where to go next. bStraight: do not look for a way round, just walk.
	inline FAt Next(FAt Me, FAt Goal, bool& bStraight)
	{
		const bool bUp = WantsUp(Goal.Z);
		const FAt Top = { 178.0, -100.0, Rise }, Foot = { -240.0, -100.0, 0.0 };
		bStraight = true;
		if (OnFlight(Me)) return bUp ? Top : Foot;
		if (bUp)
		{
			// Off the last step and onto the landing: the hole is behind them.
			if (Above(Me)) return { 165.0, 80.0, Rise };
			if (Me.X > -420.0 && Me.X < -105.0 && Off(Me.Y + 100.0) < 62.0) return Top;
			if (Off(Me.X) < Half + 5.0 && Off(Me.Y) < Half + 5.0)
			{
				if (Me.X < -143.0) return { -152.0, -100.0, 0.0 };
				// Under the stairs, or under the landing: out along the side.
				if (Me.Y < 60.0) return { Me.X, 90.0, 0.0 };
				return { -152.0, 90.0, 0.0 };
			}
			bStraight = false;
			return { -152.0, -100.0, 0.0 };
		}
		if (!Above(Me)) return { -152.0, 70.0, 0.0 };
		if (Me.Y > -Half - 5.0 && Me.X > 95.0 && Me.X < 460.0) return { 115.0, -100.0, Rise };
		if (Off(Me.X) < Half + 5.0 && Me.Y > 20.0 && Me.Y < 160.0) return { 130.0, 80.0, Rise };
		bStraight = false;
		return { 120.0, 90.0, Rise };
	}

	// The three sides of the hole beside the landing, for whoever is upstairs.
	inline constexpr FAt Hole[] = {
		{ -195.0, -195.0, Rise }, { -195.0, 0.0, Rise },
		{ -195.0, 0.0, Rise }, { 120.0, 0.0, Rise },
		{ -195.0, -195.0, Rise }, { 120.0, -195.0, Rise },
	};

	// Somebody further than this from the flight, or whose goal is, has other ways.
	inline constexpr double NearCm = 1600.0;

	// Somebody whose soles are at Feet, and a thing that stands at Low and ends at High.
	// Two thirds of a storey either way: a big store on a slope is still in reach.
	constexpr bool SameFloor(double Feet, double Low, double High)
	{
		return Feet > Low - 210.0 && Feet < std::max(High, Low + 210.0);
	}
	// From floor to floor down to the lowest: Next is what lies under Z.
	constexpr double Lower(double Z, double Next) { return Z - Next > 210.0 ? Next : Z; }

	// A ladder: which way it leads from here, and how far one stands from it.
	constexpr bool ClimbsUp(double FeetOverItsFoot) { return FeetOverItsFoot < Rise * 0.5; }
	inline constexpr double StandOffCm = 62.0, ClimbReachCm = 190.0, OverRailCm = 165.0;
}
