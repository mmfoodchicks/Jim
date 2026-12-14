#pragma once
#include <algorithm>

namespace QRFieldGeometry
{
	constexpr float DollWidth = 366;
	constexpr float DollHeight = 452;
	constexpr float Slot = 74;
	constexpr float Wide = 81;
	constexpr float PackX = 7;
	constexpr float RigX = DollWidth-PackX-Wide;
	static_assert(RigX-PackX-Wide>=184);
	static_assert(PackX >= 0 && RigX+Wide <= DollWidth);
	static_assert(PackX+Wide < (DollWidth-Slot)/2 && RigX > (DollWidth+Slot)/2);

	// Normalised bounds keep independently spawned HUD widgets disjoint.
	struct Region { float Left, Top, Right, Bottom; };
	constexpr Region Vitals{.018f,.69f,.233f,.967f};
	constexpr Region Belt{.245f,.73f,.755f,.967f};
	constexpr Region Readout{.767f,.69f,.982f,.967f};
	constexpr Region Objectives{.708f,.055f,.982f,.385f};
	static_assert(Vitals.Right < Belt.Left && Belt.Right < Readout.Left && Objectives.Bottom < Readout.Top);

	// Both click and drag use a 12-bit grid address on each axis.
	inline int DropIndex(double Local, double Cell, int Count)
	{
		if (!(Cell>0 && Local>=0 && Local<Cell*std::min(Count,4096))) return -1;
		return int(Local/Cell);
	}

	struct Axis { double Position, Size; };
	inline Axis Popup(double View, double Pointer, double Wanted)
	{
		const double Margin = std::clamp((View-1)*.5,0.,8.);
		const double Size = std::clamp(View-2*Margin,1.,Wanted);
		return {std::clamp(Pointer,Margin,std::max(Margin,View-Size-Margin)),Size};
	}
}
