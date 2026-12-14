#pragma once

#include <algorithm>
#include <cmath>

// All dimensions are fractions of the allotted surface. Keep type and the
// progress line independent of the photo crop and viewport DPI.
namespace QROrbit
{
	struct Region { float Left, Top, Right, Bottom; };
	inline constexpr Region Title{.058f,.065f,.482f,.192f};
	inline constexpr Region Reason{.57f,.068f,.942f,.096f};
	inline constexpr Region Stage{.058f,.692f,.796f,.78f};
	inline constexpr Region Percent{.8f,.73f,.942f,.78f};
	inline constexpr Region Note{.058f,.833f,.942f,.953f};
	inline constexpr float TrackY = .801f;

	struct Photo { double X, Y, Width, Height; };

	inline Photo Cover(double W, double H, double ImageW, double ImageH, double Progress)
	{
		if (W<=0 || H<=0 || ImageW<=0 || ImageH<=0) return {};
		// Jupiter is at (0.534, 0.275) and sunrise at (0.728, 0.326).
		// Favour the upper part of the image when cropping an ultrawide.
		// The subtle push follows real progress, even across the movie cut.
		const double Scale = std::max(W/ImageW,H/ImageH) * (1+.035*std::clamp(Progress,0.,1.));
		const double Width = ImageW*Scale, Height = ImageH*Scale;
		return {(W-Width)*.66, (H-Height)*.21, Width, Height};
	}

	inline int PercentFor(double Progress)
	{
		return Progress >= 1 ? 100 : std::clamp(int(std::floor(Progress*100+.0001)),0,99);
	}

	inline double Shade(double T, bool Menu)
	{
		const auto Fade = [](double V)
		{
			V = std::clamp(V,0.,1.);
			return V*V*(3.-2.*V);
		};
		if (Menu) return .85*(1-Fade((T-.09)/.43));
		return .46*(1-Fade(T/.26)) + .92*Fade((T-.51)/.34);
	}
}
