#pragma once
#include <cstdint>

// Rules for wildlife that streams in around the players. Engine-free, so
// Tools/Tests/fauna_cells.cpp can run them. The map is cut into square
// territories; each holds a few slots, and what a slot holds is a pure
// function of (world seed, cell, slot), so a valley keeps its herd.
namespace QRFaunaCells
{
	constexpr int Slots = 3;

	inline std::uint64_t Mix(std::uint64_t X)
	{
		X += 0x9E3779B97F4A7C15ull;
		X = (X ^ (X >> 30)) * 0xBF58476D1CE4E5B9ull;
		X = (X ^ (X >> 27)) * 0x94D049BB133111EBull;
		return X ^ (X >> 31);
	}

	inline std::uint64_t Key(int Seed, int X, int Y, int Slot, int Salt)
	{
		std::uint64_t H = Mix(std::uint64_t(std::uint32_t(Seed)) ^ 0xFA07A5EEDull);
		H = Mix(H ^ std::uint64_t(std::uint32_t(X)));
		H = Mix(H ^ (std::uint64_t(std::uint32_t(Y)) << 1));
		H = Mix(H ^ (std::uint64_t(std::uint32_t(Slot)) << 2));
		return Mix(H ^ (std::uint64_t(std::uint32_t(Salt)) << 3));
	}

	// [0, 1)
	inline double Unit(std::uint64_t H) { return double(H >> 11) * (1.0 / 9007199254740992.0); }

	struct FEntry
	{
		double Weight;
		int    MinGroup;
		int    MaxGroup;
		bool   bPredator;
	};

	struct FGroup
	{
		int    Entry = -1;   // -1: the slot is empty
		int    Size = 0;
		double U = 0.5;      // anchor inside the cell, 0..1
		double V = 0.5;
		int    HerdId = 0;
	};

	// PerSlot: animals this slot should hold on average. Group size does
	// not change the density: big herds are rarer. Hunters are thinned to
	// PredatorShare of their rolls, and range wider at night.
	inline FGroup Roll(int Seed, int X, int Y, int Slot, const FEntry* Entries, int Count,
		double PerSlot, double PredatorShare, bool bNight)
	{
		FGroup G;
		double Total = 0.0;
		for (int I = 0; I < Count; ++I) Total += Entries[I].Weight > 0.0 ? Entries[I].Weight : 0.0;
		if (Count <= 0 || Total <= 0.0 || PerSlot <= 0.0) return G;

		const double Pick = Unit(Key(Seed, X, Y, Slot, 1)) * Total;
		int Chosen = Count - 1;
		double Acc = 0.0;
		for (int I = 0; I < Count; ++I)
		{
			Acc += Entries[I].Weight > 0.0 ? Entries[I].Weight : 0.0;
			if (Pick < Acc) { Chosen = I; break; }
		}
		const FEntry& E = Entries[Chosen];
		const int Lo = E.MinGroup > 1 ? E.MinGroup : 1;
		const int Hi = E.MaxGroup > Lo ? E.MaxGroup : Lo;

		double Chance = PerSlot / (0.5 * (Lo + Hi));
		if (E.bPredator) Chance *= PredatorShare * (bNight ? 1.6 : 0.8);
		if (Chance > 0.95) Chance = 0.95;
		if (Unit(Key(Seed, X, Y, Slot, 2)) >= Chance) return G;

		G.Entry = Chosen;
		G.Size = Lo + int(Unit(Key(Seed, X, Y, Slot, 3)) * (Hi - Lo + 1));
		if (G.Size > Hi) G.Size = Hi;
		// Keep the anchor off the cell edge so the herd stays in its cell.
		G.U = 0.15 + 0.7 * Unit(Key(Seed, X, Y, Slot, 4));
		G.V = 0.15 + 0.7 * Unit(Key(Seed, X, Y, Slot, 5));
		G.HerdId = 100000 + int(Key(Seed, X, Y, Slot, 6) % 800000ull);
		return G;
	}

	// Where member N stands around the anchor, in [-Spread, Spread]. Try
	// counts up when the first spot is taken or has no ground.
	inline void Offset(int Seed, int X, int Y, int Slot, int Member, int Try, double Spread,
		double& OutX, double& OutY)
	{
		const int Salt = 100 + Member * 16 + Try;
		OutX = (Unit(Key(Seed, X, Y, Slot, Salt)) * 2.0 - 1.0) * Spread;
		OutY = (Unit(Key(Seed, X, Y, Slot, Salt + 4096)) * 2.0 - 1.0) * Spread;
	}

	// Where a herd is by the clock: at water around dawn and dusk, under
	// shelter at night, out feeding otherwise.
	enum class EPlace { Feed, Water, Shelter };
	inline EPlace PlaceAt(double HourOfDay)
	{
		if (HourOfDay < 5.0 || HourOfDay >= 21.0) return EPlace::Shelter;
		if (HourOfDay < 8.0 || HourOfDay >= 18.0) return EPlace::Water;
		return EPlace::Feed;
	}

	// ── What a cell remembers about hunting ──────────────────────
	struct FCellMemory
	{
		int    Lost = 0;       // members killed or taken, not yet replaced
		double AtHour = 0.0;   // game hour the recovery clock last moved
		int    Taken = 0;      // of its elite (QREliteRules.h): these do not come back

		bool Empty() const { return Lost <= 0 && Taken <= 0; }
	};

	// One animal returns every HoursPerHead game hours. Part hours carry
	// over, so checking often does not slow the recovery.
	inline void Settle(FCellMemory& M, double NowHour, double HoursPerHead)
	{
		if (M.Lost <= 0) { M.Lost = 0; M.AtHour = NowHour; return; }
		if (HoursPerHead <= 0.0) { M.Lost = 0; M.AtHour = NowHour; return; }
		if (NowHour <= M.AtHour) return;
		int Back = int((NowHour - M.AtHour) / HoursPerHead);
		if (Back <= 0) return;
		if (Back >= M.Lost) { M.Lost = 0; M.AtHour = NowHour; return; }
		M.Lost -= Back;
		M.AtHour += Back * HoursPerHead;
	}

	inline void Lose(FCellMemory& M, double NowHour, double HoursPerHead)
	{
		Settle(M, NowHour, HoursPerHead);
		if (M.Lost == 0) M.AtHour = NowHour;
		++M.Lost;
	}

	inline int Alive(int Size, int Lost)
	{
		return Lost >= Size ? 0 : Size - (Lost > 0 ? Lost : 0);
	}

	// ── Coming and going ─────────────────────────────────────────
	// A group may appear when nobody could watch it arrive. Distances in cm.
	inline bool CanAppear(double Nearest, bool bSeen, bool bBehindLoadingScreen,
		double TooClose, double SightRange)
	{
		if (Nearest < TooClose) return false;
		if (bBehindLoadingScreen) return true;
		return Nearest >= SightRange || !bSeen;
	}

	// An animal leaves only when it is calm, whole, wild, far from every
	// player and not in front of one.
	inline bool CanLeave(bool bTameOrCompanion, bool bWounded, bool bBusy,
		double Nearest, bool bInFront, double LeaveRange, double FarRange)
	{
		if (bTameOrCompanion || bWounded || bBusy) return false;
		if (Nearest < LeaveRange) return false;
		return !bInFront || Nearest >= FarRange;
	}

	// Hunters settle a little toward the nearest herd.
	inline double Pull(double Own, double Prey, double Share) { return Own + (Prey - Own) * Share; }
	constexpr double HerdShare  = 0.35;
	constexpr double TrailShare = 0.65;   // and closer to one that is passing through

	// ── Animals that let others come to them ─────────────────────
	// Nobody meets a trap that lies in the middle of nowhere, so these are
	// set up where animals or people walk anyway. All numbers are ours.
	constexpr double BesideHerdCm = 2000.0;   // from the middle of a herd's feeding ground
	constexpr double HerdMinKg    = 40.0;     // lighter animals are no herd to lie beside
	constexpr double PoolRimCm    = 700.0;    // from the middle of a water pool
	// Per axis; Distance is the straight line between the two spots. Near
	// enough already: it stays where it was rolled.
	inline double Beside(double Own, double Herd, double Gap, double Distance)
	{
		return Distance <= Gap ? Own : Herd + (Own - Herd) * (Gap / Distance);
	}

	// The bible's B_depth: 0 at the rim of the map, where games start, 1 in
	// the middle. DistKm is the distance from the middle.
	inline double Depth(double DistKm, double MapSizeKm)
	{
		if (MapSizeKm <= 0.0) return 0.0;
		const double D = 1.0 - DistKm / (MapSizeKm * 0.5);
		return D < 0.0 ? 0.0 : D > 1.0 ? 1.0 : D;
	}
}
