#pragma once

#include "QRWildlands.h"

namespace QRWoodland
{
	using QRClearing::Noise;
	using QRClearing::Random;
	using QRClearing::Fade;

	constexpr int Tile = 128;        // metres
	constexpr int Pitch = 8;
	constexpr int Width = Tile / Pitch;
	constexpr int Radius = 3;
	constexpr int Half = QRWildlands::HalfMap / Pitch;
	constexpr int SlotBase = 200000;

	template<class Visit>
	void EachTile(int X, int Y, Visit Add)
	{
		for (int R=0; R<=Radius; ++R)
		for (int J=-R; J<=R; ++J)
		for (int I=-R; I<=R; ++I)
		{
			if (std::max(std::abs(I),std::abs(J)) != R) continue;
			for (int Layer=0; Layer<=(R<=1 ? 1 : 0); ++Layer)
				Add(X+I,Y+J,Layer);
		}
	}

	// One jittered stone per 12 m square. Use the existing 4 m low
	// forest grid, without advancing the placement stream for other props.
	inline bool LooseStone(std::uint32_t Seed,int I,int J)
	{
		const int X=I>=0 ? I/3 : (I-2)/3;
		const int Y=J>=0 ? J/3 : (J-2)/3;
		const int Offset=std::min(8,int(Random(Seed ^ 0xa143u,X,Y)*9));
		return (J-3*Y)*3+I-3*X==Offset;
	}

	struct FCell
	{
		double X, Y;
		int Slot;
		bool Harvest;
	};

	inline FCell Cell(std::uint32_t Seed, int I, int J)
	{
		// A tree stays in its own cell. Even neighbours on opposite
		// sides of a tile seam have at least 3.4 m between trunks.
		const double X = (I+.5)*Pitch + (Random(Seed ^ 0xac241u,I,J)-.5)*4.6;
		const double Y = (J+.5)*Pitch + (Random(Seed ^ 0xa84beu,I,J)-.5)*4.6;
		const int Slot = (I >= -Half && I < Half && J >= -Half && J < Half)
			? SlotBase + (J+Half)*(2*Half) + I+Half : -1;
		return {X,Y,Slot,Random(Seed ^ 0xf729u,I,J) < 1.0/64.0};
	}

	inline double Density(double Biome, double PodDistance)
	{
		// Carry the starter forest past its ridge even when the surface
		// start rolled grassland. Blend back into the regional tree line.
		const double W = Fade((PodDistance-310)/260);
		return .88*(1-W) + Biome*W;
	}

	inline bool Grow(std::uint32_t Seed, int I, int J, const FCell& P,
		double PodX, double PodY, double Biome, double PadDistance)
	{
		if (I < -Half || I >= Half || J < -Half || J >= Half || PadDistance <= 0) return false;
		const double X = P.X-PodX, Y = P.Y-PodY, R = std::hypot(X,Y);
		if (R < (P.Harvest ? 77 : 220)) return false;
		if (QRWildlands::Bank(Seed,X,Y) < 4 || QRWildlands::CreekPath(X,Y)) return false;
		const double Stand = Noise(Seed ^ 0x52a7u,P.X/56,P.Y/56);
		const double Breaks = Noise(Seed ^ 0x37ac9u,(P.X+.35*P.Y)/126,P.Y/89);
		const double Cover = Density(Biome,R)*Fade(PadDistance/25);
		const double Chance = Cover*(.12+.86*Fade(Stand*1.4))*(.25+.75*Fade(Breaks*2.7));
		return Random(Seed ^ 0x738ce3u,I,J) < Chance;
	}
}
