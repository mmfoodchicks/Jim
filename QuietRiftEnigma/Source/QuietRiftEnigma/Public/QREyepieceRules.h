#pragma once

// The map eyepiece: the late map on the HUD. Engine-free; tested by
// Tools/Tests/eyepiece_rules.cpp.
//
// Encyclopedia 4.3 and 5, "Tier 2, Local Mapping HUD": a hands-free map of
// explored ground only, unlocked by research and engineering, that needs power.
// It is equipment: it can be built, powered, damaged, repaired and lost, and
// when the power or the thing itself fails the paper map is still there. The
// documents give no numbers, so every number here is ours.
//
//   research   TN_CARTOGRAPHY_T2, made at the Electronics Bench
//   engineer   fits an Optic Lens to it: the lens is a fitted part of the item
//   power      its durability is its charge; it fills beside a grid that has
//              power, or at once from a Battery Cell (the pack's Repair line)

#include "QRMapRules.h"

namespace QREyepiece
{
	constexpr const char* ItemId = "EQP_MAP_EYEPIECE";
	constexpr const char* LensId = "CMP_OPTIC_LENS";

	constexpr double Full       = 100.0;    // its Durability in DT_ItemStats.csv
	constexpr double Spent      = 1.0;      // never less: at 0 the pack would call it broken
	constexpr double RunsHours  = 24.0;     // one charge shows the map for a game day
	constexpr double FillsHours = 3.0;      // from spent to full beside a grid
	constexpr double WakesAt    = 4.0;      // a spent one comes back from here, so it doesn't flicker
	constexpr double LowAt      = 20.0;     // from here down the sheet says how much is left
	constexpr double PlugCm     = 1500.0;   // this close to anything on a grid that has power
	constexpr double StepHours  = 0.1;      // at most this much is used up at once: asleep nobody looks

	enum class EState : int { Nothing=0, NoLens, Flat, Off, On };

	constexpr EState Now(bool bCarried, bool bLens, double Charge, bool bWanted, EState Was)
	{
		if (!bCarried) return EState::Nothing;
		if (!bLens) return EState::NoLens;
		if (Charge<=(Was==EState::Flat ? WakesAt : Spent)) return EState::Flat;
		return bWanted ? EState::On : EState::Off;
	}

	constexpr double ChargeAfter(double Charge, double Hours, bool bOn, bool bPlugged)
	{
		if (Hours<=0.0) return Charge;
		if (bPlugged)
		{
			const double More = Charge+Hours*(Full-Spent)/FillsHours;
			return More<Full ? More : Full;
		}
		if (!bOn || Charge<=Spent) return Charge;
		const double Less = Charge-(Hours<StepHours ? Hours : StepHours)*(Full-Spent)/RunsHours;
		return Less>Spent ? Less : Spent;
	}

	// Which of several in one pack is looked through: one with a lens, then the fullest.
	constexpr double Rank(bool bLens, double Charge) { return (bLens ? 1000.0 : 0.0)+Charge; }

	// Said once, when the state changes. Null: nothing to say.
	constexpr const char* Says(EState Was, EState Is)
	{
		if (Was==Is) return nullptr;
		if (Is==EState::NoLens) return "The map eyepiece has no lens. Bring it and an Optic Lens to an engineer in camp.";
		if (Is==EState::Flat) return "The map eyepiece has run dry. It fills beside anything on a grid that has power.";
		if (Is==EState::On && Was==EState::NoLens) return "The map eyepiece works. Your own map is in the corner of your sight.";
		return nullptr;
	}

	// ── The sheet in the corner ─────────────────────────────────────────────

	constexpr int    Wide = 236, High = 168;   // units of the HUD
	constexpr float  AtLeft = .018f, AtTop = .055f, AtRight = .20f, AtBottom = .33f;   // where, as shares of the screen
	constexpr double MetresPerUnit = 2.2;      // about 520 m from edge to edge
	constexpr double Spare = 0.3;              // the painted picture goes this share past each edge
	constexpr double RedrawAt = 0.6;           // and is painted anew when this much of that is used up
	constexpr double SecondsPerPicture = 0.25, SecondsPerGround = 1.0;

	// Off = metres from the middle of the picture to the middle of the sheet,
	// Half = half of what each shows, in metres.
	constexpr bool Outgrown(double OffEast, double OffNorth, double HalfSheetE, double HalfSheetN,
		double HalfPictureE, double HalfPictureN)
	{
		const double E = OffEast<0.0 ? -OffEast : OffEast, N = OffNorth<0.0 ? -OffNorth : OffNorth;
		return E>(HalfPictureE-HalfSheetE)*RedrawAt || N>(HalfPictureN-HalfSheetN)*RedrawAt;
	}

	// The part of a sheet that lies in a view, a block to spare on every side: the
	// small picture is painted again and again, and a colony's whole map is large.
	inline QRMap::FGround Cut(const QRMap::FGround& From, double East, double North, double HalfE, double HalfN)
	{
		const auto Block = [](double Metres) { return QRMap::BlockOf(QRMap::SquareOf(Metres)); };
		const double Xm = QRMap::WorldXOf(East), Ym = QRMap::WorldYOf(North);
		QRMap::FGround Out;
		for (int By=Block(Ym-HalfN)-1; By<=Block(Ym+HalfN)+1; ++By)
		for (int Bx=Block(Xm-HalfE)-1; Bx<=Block(Xm+HalfE)+1; ++Bx)
		{
			const auto It = From.All().find(QRMap::KeyOf(Bx,By));
			if (It!=From.All().end()) Out.JoinBlock(It->first,It->second);
		}
		return Out;
	}
}
