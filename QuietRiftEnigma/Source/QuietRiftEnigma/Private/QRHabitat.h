#pragma once

#include "QRWildlands.h"

namespace QRHabitat
{
	using QRClearing::Fade;
	constexpr int Field = 40;
	constexpr double Step = 2.0 * QRWildlands::HalfMap / Field;

	// One byte per cell on the wire. The canopy column preserves the v4
	// resource distribution. RGBA are successive material lerp factors.
	enum Kind : std::uint8_t { Barren, Dune, Basin, Crack, Rim, Fen, Plain, Moss, Shade, Melt, Shelf, Canyon, Other };
	struct Mix { double Canopy, Green, Silt, Frost, Rock; };
	constexpr Mix Palette[] = {
		{0,0,0,0,.75}, {.04,0,0,0,.04}, {.04,0,0,.92,.10},
		{.16,0,0,0,.87}, {.16,.04,0,.78,.32}, {.32,.35,.86,0,.05},
		{.45,.12,0,0,.1}, {.95,.96,.08,0,.03}, {.95,.85,.11,0,.53},
		{.77,.48,.73,.15,.12}, {.77,.35,0,0,.85}, {.59,.25,.62,0,.3}, {.59,.22,0,0,.24}
	};
	static_assert(sizeof(Palette)/sizeof(Mix) == Other+1);

	inline Mix Blend(Mix A, Mix B, double T)
	{
		const double S = 1-T;
		return {A.Canopy*S+B.Canopy*T, A.Green*S+B.Green*T, A.Silt*S+B.Silt*T,
			A.Frost*S+B.Frost*T, A.Rock*S+B.Rock*T};
	}

	inline Mix At(const std::uint8_t* Grid, double X, double Y)
	{
		const double U = std::clamp((X+QRWildlands::HalfMap)/Step-.5,0.,double(Field-1));
		const double V = std::clamp((Y+QRWildlands::HalfMap)/Step-.5,0.,double(Field-1));
		const int I = std::min(Field-2,int(U)), J = std::min(Field-2,int(V)), K = J*Field+I;
		const auto Read = [Grid](int Index) { return Palette[Grid[Index]<=Other ? Grid[Index] : int(Other)]; };
		const double T = Fade(U-I);
		return Blend(Blend(Read(K),Read(K+1),T), Blend(Read(K+Field),Read(K+Field+1),T), Fade(V-J));
	}

	inline Mix GroundMix(Mix Region, std::uint32_t Seed, double DX, double DY, double NormalZ)
	{
		const double R = std::hypot(DX,DY);
		const double Patch = QRClearing::Noise(Seed^0xf312u,DX/26,DY/26);
		const double Floor = Fade((R-7)/24) * (.53+.44*Patch);
		const Mix Local{.88, Floor, .04, 0, .05+.12*Patch};
		Mix M = Blend(Local,Region,Fade((R-310)/260));
		const double Wet = 1-Fade((QRWildlands::Bank(Seed,DX,DY)-1.5)/10);
		M.Silt += Wet*(1-M.Silt);
		M.Rock *= 1-Wet;
		M.Rock += Fade((.985-NormalZ)/.095)*(1-M.Rock);
		return M;
	}
}
