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

	// Both equipment views keep the actual buttons on the same canvas.
	struct GearRect { float X,Y,W,H; };
	inline constexpr GearRect Gear(int Kind, bool List)
	{
		constexpr float Y[] = {0,28,126,224,75,190,345,345};
		if (Kind<1 || Kind>7) return {};
		if (List) return {6,6+float(Kind-1)*63,DollWidth-12,59};
		return {Kind==4 || Kind==5 || Kind==7 ? RigX : PackX,Y[Kind],Wide,Slot};
	}

	inline constexpr float Fraction(float Value, float Max)
	{
		return Max>0 ? std::clamp(Value/Max,0.f,1.f) : 0.f;
	}

	inline constexpr bool Low(float Value, float Max)
	{
		return Max>0 && Fraction(Value,Max)<=.2f;
	}

	inline constexpr int Condition(float Value, float Max)
	{
		if (Max<=0) return -1;
		if (Value<0 || Value>=Max) return 100;
		if (Value<.0001f) return 0;
		return std::clamp(int(100*Fraction(Value,Max)+.5f),1,99);
	}

	constexpr float Tile=72, Gap=5, IconSize=40, Footer=18;
	static_assert(IconSize+Footer+10 <= Tile);
	constexpr float BeltWidth=9*(Tile+Gap);
	constexpr float MeterWidth=138;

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
