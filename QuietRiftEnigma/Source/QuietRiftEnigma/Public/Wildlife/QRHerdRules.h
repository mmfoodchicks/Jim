#pragma once
#include <cmath>
#include <string_view>

// Herds that move on. The bible gives each migrating species a rate, the days
// it stays at one pasture and the routes it may take. It names those routes
// without saying where they run: their shapes, the length of a leg and the
// pace are ours. Where a herd is follows from the world seed and the herds'
// clock alone. Engine-free: Tools/Tests/herd_rules.cpp runs it.
namespace QRHerd
{
	enum ERoute { RidgeLoop_A, Meltline_B, FenArc_C, BasinLoop_D, CraterRing_E, BasaltSpine_F, RouteCount };
	constexpr int Stops = 4;             // pastures on a round
	constexpr double WalkShare = 0.2;    // of the time from one pasture to the next, spent walking

	struct FHabit
	{
		const char* Species;
		double PerDay;               // MoveRate: share of the round in a day
		double MinDays, MaxDays;     // at one pasture (CampDaysMinMax)
		double LegCm;                // ours, by how fast it walks
		int    Routes;
		ERoute Pool[3];
	};
	constexpr FHabit Habits[] = {
		{"ANI_SHARDBACK_GRAZER",  0.10, 2, 5, 60000.0, 3, {RidgeLoop_A, Meltline_B, FenArc_C}},
		{"ANI_SILT_STRIDER",      0.12, 1, 4, 60000.0, 2, {FenArc_C, BasinLoop_D, FenArc_C}},
		{"ANI_PILLARBACK_HAULER", 0.06, 3, 7, 55000.0, 2, {CraterRing_E, BasaltSpine_F, CraterRing_E}},
		{"ANI_BASIN_TREADER",     0.08, 2, 6, 45000.0, 2, {BasinLoop_D, RidgeLoop_A, BasinLoop_D}},
		{"ANI_RIDGE_COURSER",     0.14, 1, 3, 65000.0, 2, {RidgeLoop_A, BasaltSpine_F, RidgeLoop_A}},
	};
	constexpr const FHabit* Of(std::string_view Species)
	{
		for (const FHabit& H : Habits) if (Species == H.Species) return &H;
		return nullptr;
	}

	struct FSpot { double X = 0.0, Y = 0.0; };
	inline double Gap(FSpot A, FSpot B) { return std::hypot(A.X - B.X, A.Y - B.Y); }
	inline FSpot Mix(FSpot A, FSpot B, double T) { return {A.X + (B.X - A.X) * T, A.Y + (B.Y - A.Y) * T}; }

	// The four pastures of each route, in legs, home first.
	constexpr FSpot Shape[RouteCount][Stops] = {
		{{0, 0}, {1, .15}, {1.85, .65}, {.8, .6}},      // along a ridge and back below it
		{{0, 0}, {1, -.05}, {2, 0}, {1, .2}},           // up the meltwater and down again
		{{0, 0}, {.8, .6}, {1.8, .6}, {.9, .35}},       // round the edge of a fen
		{{0, 0}, {.71, -.71}, {1.41, 0}, {.71, .71}},   // round a basin
		{{0, 0}, {.5, .87}, {1.5, .87}, {1, 0}},        // round a crater
		{{0, 0}, {1, 0}, {2, 0}, {1, 0}},               // out along the basalt and home
	};
	constexpr double ReachCm = 150000.0;                // no pasture lies further from home

	// Each herd's round is turned and mirrored its own way (Turn in 0..1).
	inline FSpot Pasture(ERoute Route, int Stop, double LegCm, double Turn, bool bMirror)
	{
		const FSpot P = Shape[Route][Stop];
		const double A = Turn * 6.283185307179586, Y = bMirror ? -P.Y : P.Y;
		return {(P.X * std::cos(A) - Y * std::sin(A)) * LegCm, (P.X * std::sin(A) + Y * std::cos(A)) * LegCm};
	}

	// ── The herds' clock ─────────────────────────────────────────
	// The bible: RouteProgress += MoveRate * (1 + .15 Scarcity - .10 Threat).
	// Both 0..1: pasture that storms have spoilt, and hunters about.
	constexpr double Pace(double Scarcity, double Threat) { return 1.0 + 0.15 * Scarcity - 0.10 * Threat; }
	constexpr double SpoiltDays = 3.0;       // ours: until burnt pasture is green again
	constexpr double FollowLagDays = 0.25;   // ours: hunters keep this far behind a herd

	struct FWhere
	{
		int    Stop = 0;         // here, or on the way from here to the next
		double Along = 0.0;      // 0: grazing; up to 1: on the way
		double DaysLeft = 0.0;   // until it sets out, or until it arrives
	};
	inline FWhere At(double Start, double PerDay, double Days)
	{
		double Turn = Start + Days * PerDay;
		Turn -= std::floor(Turn);
		FWhere W;
		W.Stop = int(Turn * Stops);
		if (W.Stop >= Stops) W.Stop = Stops - 1;
		const double In = Turn * Stops - W.Stop, Stay = 1.0 - WalkShare, StopDays = 1.0 / (PerDay * Stops);
		W.Along = In > Stay ? (In - Stay) / WalkShare : 0.0;
		W.DaysLeft = (In > Stay ? 1.0 - In : Stay - In) * StopDays;
		return W;
	}

	// ── People ───────────────────────────────────────────────────
	// Ours: a herd keeps away from where people live. Its pastures are moved
	// out, and a leg that would lead through goes round.
	constexpr double ClearOfCampCm = 25000.0;
	inline FSpot Clear(FSpot P, FSpot Camp)
	{
		const double D = Gap(P, Camp);
		if (D >= ClearOfCampCm) return P;
		if (D < 1.0) return {Camp.X + ClearOfCampCm, Camp.Y};
		return Mix(Camp, P, ClearOfCampCm / D);
	}
	inline FSpot Walk(FSpot A, FSpot B, double T, const FSpot* Camp)
	{
		const double Long = Gap(A, B);
		if (!Camp || Long < 1.0) return Mix(A, B, T);
		const double Near = ((Camp->X - A.X) * (B.X - A.X) + (Camp->Y - A.Y) * (B.Y - A.Y)) / (Long * Long);
		if (Near <= 0.0 || Near >= 1.0) return Mix(A, B, T);
		const FSpot Closest = Mix(A, B, Near);
		const double D = Gap(Closest, *Camp);
		if (D >= ClearOfCampCm) return Mix(A, B, T);
		// Straight through the middle: round it on the left.
		const FSpot Out = D > 1.0 ? FSpot{(Closest.X - Camp->X) / D, (Closest.Y - Camp->Y) / D}
			: FSpot{-(B.Y - A.Y) / Long, (B.X - A.X) / Long};
		const FSpot Round = {Camp->X + Out.X * ClearOfCampCm, Camp->Y + Out.Y * ClearOfCampCm};
		const double First = Gap(A, Round), Whole = First + Gap(Round, B), Done = Whole * T;
		return Done < First ? Mix(A, Round, Done / First) : Mix(Round, B, (Done - First) / (Whole - First));
	}

	// ── What people make of it ───────────────────────────────────
	constexpr double NoticeCm = 20000.0;     // near enough to see that a herd is leaving
	constexpr double KnownCm  = 12000.0;     // and to tell one herd from another

	inline const char* Until(double DaysLeft)
	{
		return DaysLeft < 0.3 ? "a few hours" : DaysLeft < 0.8 ? "most of a day" : DaysLeft < 1.5 ? "a day" :
			DaysLeft < 2.5 ? "two days" : "a few days";
	}
}
