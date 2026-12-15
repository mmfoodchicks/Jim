#pragma once
#include <algorithm>
#include <cmath>

namespace QRFieldPanels
{
	// Limit Slate objects created per search even with a full item catalog.
	struct Page
	{
		static constexpr int Size = 18;
		int Index, Pages, First, End;
	};
	inline constexpr Page Results(int count, int requested)
	{
		count = std::max(0,count);
		const int pages = count ? 1+(count-1)/Page::Size : 0;
		const int index = std::clamp(requested,0,std::max(0,pages-1));
		const int first = index*Page::Size;
		return {index,pages,first,first+std::min(Page::Size,count-first)};
	}

	inline float Setting(float value, float low, float high, float fallback)
	{
		return std::isfinite(value) ? std::clamp(value,low,high) : fallback;
	}

	struct Recovery { float Fade, Progress; int Seconds; };
	inline Recovery Countdown(double duration, double elapsed)
	{
		if (!(duration>0)) return {1,1,0};
		elapsed = std::clamp(elapsed,0.,duration);
		return {float(std::min(1.,elapsed/std::min(.7,duration*.5))),
			float(elapsed/duration),int(std::ceil(duration-elapsed))};
	}
}
