#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

// Country that is dangerous by itself, whatever the weather (Master GDD 1.5
// section 4, Ecology Bible, POI tables): steam vents that hiss and then blast,
// cold between the ice, bad air at the bottom of a sinkhole, and iron ground
// that fools a map and a red dot. Engine-free: Tools/Tests/land_rules.cpp.
// Metres and seconds.
namespace QRLand
{
	// ── Vents ────────────────────────────────────────────────────
	// Nobody places them and nothing about them is sent: where one is and when
	// it blows follows from the spot and the shared clock, so host and guests
	// always see the same.
	struct FVent
	{
		double X = 0.0, Y = 0.0;
		double Period = 18.0, Shift = 0.0;
		std::uint32_t Id = 0;
	};
	enum class EPhase : unsigned char { Quiet, Hiss, Burst };

	constexpr double CellM = 18.0;       // at most one vent in a square of this size
	constexpr double HissS = 2.6, BurstS = 2.4;
	constexpr double ReachM = 2.6;       // of the steam
	constexpr double WarnM = 6.0;        // who hears about it in words
	constexpr double HarmPerSecond = 17.0;
	constexpr int FieldVents = 8;        // round a Thermal Vent Field
	constexpr double FieldInM = 9.0, FieldOutM = 24.0;   // its landmark is 7 m

	constexpr std::uint32_t Mix(std::uint32_t H)
	{
		H ^= H >> 16; H *= 0x7feb352du; H ^= H >> 15; H *= 0x846ca68bu; H ^= H >> 16;
		return H;
	}
	constexpr std::uint32_t Hash(int A, int B, int C = 0)
	{
		return Mix(Mix(Mix(std::uint32_t(A) + 0x9e3779b9u) ^ std::uint32_t(B)) ^ std::uint32_t(C));
	}
	// 0..1, a different one for every Which.
	constexpr double Part(std::uint32_t Id, unsigned Which) { return double(Mix(Id + Which * 0x9e3779b9u) >> 8) / 16777215.0; }

	inline void Settle(FVent& V)
	{
		V.Period = 13.0 + 14.0 * Part(V.Id, 3);
		V.Shift = V.Period * Part(V.Id, 4);
	}
	// Share: how many of the squares have one.
	inline bool InCell(int CX, int CY, double Share, FVent& Out)
	{
		Out.Id = Hash(CX, CY, 77);
		if (Part(Out.Id, 0) >= Share) return false;
		Out.X = (CX + 0.15 + 0.7 * Part(Out.Id, 1)) * CellM;
		Out.Y = (CY + 0.15 + 0.7 * Part(Out.Id, 2)) * CellM;
		Settle(Out);
		return true;
	}
	inline FVent InField(double MidX, double MidY, int Row)
	{
		FVent V;
		V.Id = Hash(int(std::lround(MidX)), int(std::lround(MidY)), 1000 + Row);
		const double Angle = (Row + 0.6 * Part(V.Id, 1)) * 6.28318530718 / FieldVents;
		const double Out = FieldInM + (FieldOutM - FieldInM) * Part(V.Id, 2);
		V.X = MidX + std::cos(Angle) * Out;
		V.Y = MidY + std::sin(Angle) * Out;
		Settle(V);
		return V;
	}
	inline double Into(const FVent& V, double Now)
	{
		const double T = std::fmod(Now + V.Shift, V.Period);
		return T < 0.0 ? T + V.Period : T;
	}
	// The blast is the end of each round, the hiss comes before it.
	inline EPhase PhaseAt(const FVent& V, double Now)
	{
		const double T = Into(V, Now);
		return T >= V.Period - BurstS ? EPhase::Burst : T >= V.Period - BurstS - HissS ? EPhase::Hiss : EPhase::Quiet;
	}
	constexpr double HarmAt(double GapM) { return GapM < ReachM ? HarmPerSecond : 0.0; }

	// ── Cold and bad air ─────────────────────────────────────────
	// As a share of what a locked wreck room does (QRHazardRules.h).
	constexpr double IceM = 14.0, IceCold = 0.6;     // at an Ice Tunnel
	constexpr double IceCountryCold = 0.22;          // in the caves' country round it, in the open
	constexpr double SinkM = 8.0, SinkAir = 0.55;    // at the bottom of a Flooded Sinkhole
	// Full in the middle third, gone at the rim.
	constexpr double Fade(double GapM, double RimM) { return std::clamp((RimM - GapM) / (RimM * 0.66), 0.0, 1.0); }

	// ── Iron in the ground ───────────────────────────────────────
	enum class EPull : unsigned char { None, Some, Full };
	constexpr double DriftM = 140.0;
	// Where the map says you are, against where you are. Wanders slowly.
	inline void Drift(double Now, double& EastM, double& NorthM)
	{
		EastM = DriftM * (0.62 * std::sin(Now * 0.071) + 0.38 * std::sin(Now * 0.19 + 1.3));
		NorthM = DriftM * (0.62 * std::cos(Now * 0.053 + 0.7) + 0.38 * std::sin(Now * 0.23 + 2.9));
	}
	// A red dot over such ground: out about a third of the time.
	inline bool DotLit(EPull Pull, double Now)
	{
		return Pull == EPull::None || (Pull == EPull::Some && std::sin(Now * 9.1) + std::sin(Now * 23.7) + 0.7 > 0.0);
	}
}
