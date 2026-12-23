#pragma once

// Which side a blow came from, for the mark round the middle of the screen
// (AQRHUD::NoteHit). Engine-free; tested by Tools/Tests/hit_side.cpp.

#include <cmath>

namespace QRHitSide
{
	inline constexpr double Pi = 3.14159265358979323846;
	inline constexpr int    Most = 6;              // marks at once
	inline constexpr double RadiusShare = 0.17;    // of the screen's height
	inline constexpr double HoldSeconds = 0.7, FadeSeconds = 1.1;

	// Degrees from the top of the screen, clockwise: 0 ahead, 90 to the right,
	// -90 to the left, 180 behind. X and Y: from the player to whoever hit,
	// in the world (X at yaw 0, Y at yaw 90).
	inline double BearingDeg(double X, double Y, double ViewYawDeg)
	{
		if (X * X + Y * Y < 1.0) return 0.0;
		const double Side = std::atan2(Y, X) * 180.0 / Pi - ViewYawDeg;
		return Side - 360.0 * std::floor((Side + 180.0) / 360.0);
	}
	inline bool SameSide(double AX, double AY, double BX, double BY)
	{
		return std::fabs(BearingDeg(AX, AY, std::atan2(BY, BX) * 180.0 / Pi)) < 14.0;
	}
	// 0 a scratch .. 1 a blow that takes half of somebody.
	inline double Weight(double Damage) { return Damage <= 0.0 ? 0.0 : Damage >= 50.0 ? 1.0 : Damage / 50.0; }
	inline double HalfWidthDeg(double Heavy) { return 11.0 + 11.0 * Heavy; }
	inline double Fade(double Seconds)
	{
		if (Seconds < 0.0 || Seconds >= HoldSeconds + FadeSeconds) return 0.0;
		return Seconds <= HoldSeconds ? 1.0 : 1.0 - (Seconds - HoldSeconds) / FadeSeconds;
	}
}
