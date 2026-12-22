#pragma once
#include "QRFaunaCells.h"
#include <cmath>

// Elite animals (encyclopedia 7.4): further in, some groups of a species are
// its elite kind. Engine-free; Tools/Tests/elite_rules.cpp.
//
// A territory's elite is a one-off. Kill it and the ordinary herd has the
// valley back for good, which is what makes meeting one worth something.
namespace QRElites
{
	struct FKind
	{
		const char* Elite;
		const char* Parent;
		double      MinDepth;   // bible B_depth: 0 = the rim, 1 = the middle of the map
		int         MinGroup;
		int         MaxGroup;
	};

	// The bible gives groups for the Gale Pack and the Sappers; the others
	// go alone (ours).
	inline constexpr FKind Kinds[] = {
		{ "ANI_PILLARBACK_TITAN",         "ANI_PILLARBACK_HAULER", 0.75, 1, 1 },
		{ "PRD_SUTURE_WISP_PRIME",        "PRD_SUTURE_WISP",       0.70, 1, 1 },
		{ "PRD_VANE_RIPPERS_GALEPACK",    "PRD_VANE_RIPPERS",      0.65, 6, 12 },
		{ "PRD_TRENCH_DIGGERS_SAPPER",    "PRD_TRENCH_DIGGERS",    0.80, 2, 3 },
		{ "ANI_RIDGE_COURSER_STORMLINE",  "ANI_RIDGE_COURSER",     0.75, 1, 1 },
		{ "ANI_VAULTBACK_DRAY_BASTION",   "ANI_VAULTBACK_DRAY",    0.80, 1, 1 },
	};
	inline constexpr int Count = int(sizeof(Kinds) / sizeof(Kinds[0]));

	// The plant among them, PLT_MAWCAP_BLOOM_PRIME (AQRResourceStreamer).
	constexpr double MawcapMinDepth = 0.70;
	constexpr double MawcapShare    = 0.12;   // ours: of the plants there, one or two to a 250 m tile

	// Share of the parent's groups that are elite: an eighth where the kind
	// begins, nearly a third in the middle of the map (ours).
	inline double Share(double Depth, double MinDepth)
	{
		if (Depth < MinDepth || MinDepth >= 1.0) return 0.0;
		const double In = (Depth - MinDepth) / (1.0 - MinDepth);
		return 0.12 + 0.18 * (In > 1.0 ? 1.0 : In);
	}
	// A slot's own dice, apart from those of the herd (salts 1 to 7), so
	// every ordinary valley keeps the animals it had.
	inline bool Rolls(int Seed, int X, int Y, int Slot, double Depth, double MinDepth)
	{
		return QRFaunaCells::Unit(QRFaunaCells::Key(Seed, X, Y, Slot, 8)) < Share(Depth, MinDepth);
	}
	inline int Size(int Seed, int X, int Y, int Slot, const FKind& K)
	{
		const int N = K.MinGroup + int(QRFaunaCells::Unit(QRFaunaCells::Key(Seed, X, Y, Slot, 9)) * (K.MaxGroup - K.MinGroup + 1));
		return N > K.MaxGroup ? K.MaxGroup : N;
	}

	// ── Pillarback Titan: does not run, turns on whoever is close ──
	constexpr double TitanAngerCm = 1400.0;   // ours
	// The stamp of either Pillarback is felt all round: full in the middle, a
	// quarter at the edge.
	inline double StompShare(double GapCm, double RadiusCm)
	{
		if (RadiusCm <= 0.0 || GapCm >= RadiusCm) return 0.0;
		return 1.0 - 0.75 * (GapCm < 0.0 ? 0.0 : GapCm / RadiusCm);
	}

	// ── Vane Rippers: half the pack goes round (bible: Scout, Flank, Drag) ──
	constexpr double FlankFromCm = 4500.0;   // ours
	constexpr double FlankTillCm = 800.0;    // ours: nearer than this everybody goes in
	constexpr double FlankSec    = 6.0;      // ours: a pack that takes longer just charges
	// Which way pack member N goes: 0 straight in, -1 and +1 round a side. The
	// Gale Pack comes from both sides at once and from nowhere in front.
	inline int Wing(int Member, bool bDouble)
	{
		if (bDouble) return Member % 2 == 0 ? -1 : 1;
		return Member % 3 == 1 ? -1 : Member % 3 == 2 ? 1 : 0;
	}
	// A point beside the prey, as seen from the hunter.
	inline void FlankPoint(double HunterX, double HunterY, double PreyX, double PreyY, int Side, double& OutX, double& OutY)
	{
		double DX = HunterX - PreyX, DY = HunterY - PreyY;
		const double Len = std::sqrt(DX * DX + DY * DY);
		if (Len < 1.0 || Side == 0) { OutX = PreyX; OutY = PreyY; return; }
		DX /= Len; DY /= Len;
		// Three quarters of the way round to the side, seven metres off.
		constexpr double C = 0.17, S = 0.985;   // 80 degrees
		const double T = Side < 0 ? -S : S;
		OutX = PreyX + (DX * C - DY * T) * 700.0;
		OutY = PreyY + (DX * T + DY * C) * 700.0;
	}
	// From beside or behind the victim. Forward is where the victim faces, To
	// points from the victim to the hunter; neither has to be a unit vector.
	inline bool FromBehind(double ForwardX, double ForwardY, double ToX, double ToY)
	{
		const double Len = std::sqrt((ForwardX * ForwardX + ForwardY * ForwardY) * (ToX * ToX + ToY * ToY));
		return Len > 0.0 && (ForwardX * ToX + ForwardY * ToY) / Len < 0.25;
	}

	// ── Suture Wisp: throws filaments round the legs, then closes in ──
	struct FBind { double RangeCm; double Seconds; double EverySec; };
	inline constexpr FBind Bind      = { 700.0, 4.0, 12.0 };   // range and seconds: the class; the pause is ours
	inline constexpr FBind PrimeBind = { 950.0, 5.5, 8.0 };    // ours
	constexpr double BindSpeed = 0.35;   // of your pace while the filaments hold (the class: 0.65 off)

	// ── Proof Token: "elite encounters", 6 to 14 % (bible) ──
	// The chance is the encounter's, so a pack shares it.
	inline double TokenChance(int Group)
	{
		constexpr double Encounter = 0.14;
		return Group <= 1 ? Encounter : 1.0 - std::pow(1.0 - Encounter, 1.0 / Group);
	}
}
