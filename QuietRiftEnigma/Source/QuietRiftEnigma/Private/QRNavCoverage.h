#pragma once

namespace QRNavCoverage
{
	// Extents in centimeters. Cover the test plate and include the new
	// ridges while retaining any extra coverage the brush already had.
	inline double ScaleFactor(double HalfExtent, double Required)
	{
		return HalfExtent > 0 && Required > HalfExtent ? Required / HalfExtent : 1.0;
	}

	// A single good frame during a tile rebuild is insufficient. A
	// blocked spoke (e.g. a pod) should not hold up the entire stage.
	inline bool Sample(bool Center, int Spokes, bool& Previous)
	{
		const bool Ready = Center && Spokes >= 3;
		const bool Stable = Ready && Previous;
		Previous = Ready;
		return Stable;
	}
}
