#pragma once
#include <cmath>

// The one recognisable habit of each animal added on 2026-12-22, with no
// engine types, so Tools/Tests/fauna_traits.cpp can run them.
// Centimetres, seconds, kilograms, game hours.
// "Bible" = JIM Final Encyclopedia fauna tables and the Visual World and
// Ecology Bible chapter 6. A number marked "ours" is not in either.
namespace QRFaunaTraits
{
	inline double Clamp(double V, double Lo, double Hi) { return V < Lo ? Lo : V > Hi ? Hi : V; }

	// Bible speeds are top speeds in m/s. Flee at that, walk at under half.
	inline double FleeCm(double BibleMps) { return BibleMps * 100.0; }
	inline double WalkCm(double BibleMps) { return BibleMps * 45.0; }

	// ── Pebble Skitter: lie still like stones, scatter when stepped on ──
	constexpr double SkitterScatterCm  = 450.0;   // ours
	constexpr double SkitterScatterSec = 6.0;     // ours
	enum class ESkitter { Freeze, Scatter };
	inline ESkitter Skitter(double ThreatCm, bool bHurt, bool bSwarmBroke)
	{
		return (bHurt || bSwarmBroke || ThreatCm < SkitterScatterCm) ? ESkitter::Scatter : ESkitter::Freeze;
	}

	// ── Gleam Larver: one snap away, then into the ground ──
	constexpr double LarverSnapSec   = 0.8;    // ours: from the snap to gone
	constexpr double LarverBurrowSec = 25.0;   // ours
	constexpr double LarverClearCm   = 900.0;  // ours: nobody this close when it comes up
	inline bool LarverSurfaces(double Now, double BurrowedAt, double NearestPersonCm)
	{
		return Now - BurrowedAt >= LarverBurrowSec && NearestPersonCm > LarverClearCm;
	}

	// ── Basin Treader: the herd walks a slow circuit ──
	// Bible MoveRate 0.08, read as the share of the circuit walked per day.
	constexpr double TrekRadiusCm = 30000.0;   // ours: the circuit is a 300 m circle
	constexpr double TrekPerDay   = 0.08;
	inline void TrekOffset(int HerdId, double GameHours, double& OutX, double& OutY)
	{
		const double TwoPi = 6.283185307179586;
		const double Start = double((unsigned(HerdId) * 2654435761u) % 3600u) / 3600.0;
		const double Turn = (Start + GameHours / 24.0 * TrekPerDay) * TwoPi;
		OutX = std::cos(Turn) * TrekRadiusCm;
		OutY = std::sin(Turn) * TrekRadiusCm;
	}

	// ── Milkbladder Herdling: milk ──
	constexpr double MilkPerDay = 0.9;   // bible
	inline double MilkEveryHours() { return 24.0 / MilkPerDay; }
	// LastMilked < 0: never milked.
	inline bool MilkReady(double GameHours, double LastMilked)
	{
		return LastMilked < 0.0 || GameHours - LastMilked >= MilkEveryHours();
	}
	inline int MilkHoursLeft(double GameHours, double LastMilked)
	{
		if (MilkReady(GameHours, LastMilked)) return 0;
		return int(std::ceil(MilkEveryHours() - (GameHours - LastMilked)));
	}

	// ── Latchfin Mite: rides livestock and wears it down ──
	constexpr double MiteSeekCm          = 2500.0;  // ours
	constexpr double MiteLatchCm         = 300.0;   // ours
	constexpr double MiteHostMinKg       = 40.0;    // ours
	constexpr double MiteStressPerHour   = 6.0;     // ours; a ridden Courser gains 4
	constexpr double GameHoursPerSecond  = 24.0 / 1200.0;
	inline double MiteStress(double Seconds) { return MiteStressPerHour * GameHoursPerSecond * Seconds; }

	// ── Crackrunner: curls into a hoop; fast downhill, poor uphill ──
	// Downhill is sin(slope) along the way it runs, + is down.
	inline double RollScale(double Downhill) { return Clamp(1.0 + 1.2 * Downhill, 0.75, 1.4); }   // ours

	// ── Tetherback Packgrazer: led on a tether, carries goods ──
	constexpr double TetherStopCm  = 350.0;    // ours
	constexpr double TetherStartCm = 550.0;    // ours
	constexpr double TetherSnapCm  = 6000.0;   // ours: left this far behind, it stops and waits
	enum class ETether { Wait, Walk, Hurry, Snap };
	inline ETether Tether(double GapCm, bool bMoving)
	{
		if (GapCm > TetherSnapCm) return ETether::Snap;
		if (GapCm > 1500.0) return ETether::Hurry;
		if (GapCm > (bMoving ? TetherStopCm : TetherStartCm)) return ETether::Walk;
		return ETether::Wait;
	}

	// ── Drift Stalker: gathers speed while it runs straight ──
	constexpr double GustPerSecond = 0.15;   // ours
	constexpr double GustMax       = 1.6;    // ours: 4.2 m/s becomes 6.7, past a sprinting person
	constexpr double GustTurnDeg   = 25.0;   // ours: a sharper turn than this spills it
	inline double Gust(double Scale, double TurnDeg, double Seconds, bool bChasing)
	{
		if (!bChasing || std::fabs(TurnDeg) > GustTurnDeg) return 1.0;
		return Clamp(Scale + GustPerSecond * Seconds, 1.0, GustMax);
	}
	constexpr double HamstringScale   = 0.6;   // ours
	constexpr double HamstringSeconds = 8.0;   // ours

	// ── Glassjaw Cluster: dangerous together, breaks when thinned ──
	constexpr double GlassjawPanic = 0.55;   // bible PanicThreshold
	// Each mate in reach adds half a bite, up to four mates.
	inline double Overwhelm(double Bite, int MatesNear)
	{
		const int N = MatesNear < 0 ? 0 : MatesNear > 4 ? 4 : MatesNear;
		return Bite * (1.0 + 0.5 * N);   // ours
	}
	inline bool PackBreaks(int Alive, int MostSeen)
	{
		return MostSeen >= 3 && double(Alive) < GlassjawPanic * double(MostSeen);
	}

	// ── Needle Maw ──
	constexpr double NeedleBleedChance = 0.18;   // bible T_bleed
	constexpr double NeedleRetractSec  = 0.7;    // ours: "retracts instantly"
	constexpr double NeedleRearmSec    = 2.5;    // ours

	// ── Silt Hounds: the pack lies low, all rise together ──
	constexpr double HoundRiseCm      = 700.0;    // ours: this close to one, it rises
	constexpr double HoundPackRiseCm  = 3000.0;   // ours: a mate's call brings it up from this far
	inline bool HoundRises(double ThreatCm, bool bCalledByMate)
	{
		return ThreatCm <= (bCalledByMate ? HoundPackRiseCm : HoundRiseCm);
	}
}
