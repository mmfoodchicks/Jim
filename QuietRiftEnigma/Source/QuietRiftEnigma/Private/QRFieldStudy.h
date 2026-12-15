#pragma once
#include <algorithm>
#include <cmath>
#include <utility>

// Centimetres, seconds. Clip the ray at the first opaque obstacle before
// testing the bodies that no longer participate in collision.
namespace QRFieldStudy
{
	constexpr double Range = 3500.;
	constexpr double Duration = 1.2;
	inline double Progress(double seconds)
	{
		return std::clamp(seconds/Duration,0.,1.);
	}

	inline bool ClipAxis(double origin, double direction, double low, double high,
		double& enter, double& leave)
	{
		if (std::abs(direction)<1.e-8) return low<=origin && origin<=high;
		double a = (low-origin)/direction, b = (high-origin)/direction;
		if (b<a) std::swap(a,b);
		enter = std::max(enter,a);
		leave = std::min(leave,b);
		return enter<=leave;
	}
}
