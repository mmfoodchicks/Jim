#pragma once

// Streaming rings for more than one player, engine-free
// (Tools/Tests/tile_rings.cpp). Used by the resource and dressing
// streamers on the server, where every player needs tiles under them.
//
// Wanted  = the union of a (2R+1)^2 ring round each centre, each tile once.
// Dropped = a live tile more than R+1 from EVERY centre. The one-tile
//           buffer stops a player walking along a tile edge from
//           destroying and respawning a row on each crossing.
// Budget  = at most MaxCenters distinct centre tiles are served. Players
//           standing in the same tile share one ring, so four players can
//           never ask for more than MaxCenters rings however they spread.
//
// TPoint needs public integer X and Y (FIntPoint, or a test struct).
namespace QRTileRings
{
	constexpr int MaxCenters = 4;

	template <typename TPoint>
	int RingDistance(const TPoint& A, const TPoint& B)
	{
		const int Dx = A.X > B.X ? A.X - B.X : B.X - A.X;
		const int Dy = A.Y > B.Y ? A.Y - B.Y : B.Y - A.Y;
		return Dx > Dy ? Dx : Dy;
	}

	// Copies the first MaxCenters distinct centres, in order (pass the
	// host first so it is never the one left out). Returns how many.
	template <typename TPoint>
	int DistinctCenters(const TPoint* In, int NumIn, TPoint* Out)
	{
		int Num = 0;
		for (int i = 0; i < NumIn && Num < MaxCenters; ++i)
		{
			bool bSeen = false;
			for (int j = 0; j < Num; ++j)
				if (Out[j].X == In[i].X && Out[j].Y == In[i].Y) { bSeen = true; break; }
			if (!bSeen) Out[Num++] = In[i];
		}
		return Num;
	}

	template <typename TPoint>
	int NearestRing(const TPoint& Tile, const TPoint* Centers, int Num)
	{
		int Best = 0x7fffffff;
		for (int i = 0; i < Num; ++i)
		{
			const int D = RingDistance(Tile, Centers[i]);
			if (D < Best) Best = D;
		}
		return Best;
	}

	// Squared straight-line distance to the nearest centre: build order.
	template <typename TPoint>
	long long NearestSq(const TPoint& Tile, const TPoint* Centers, int Num)
	{
		long long Best = 0x7fffffffffffffffLL;
		for (int i = 0; i < Num; ++i)
		{
			const long long Dx = static_cast<long long>(Tile.X) - Centers[i].X;
			const long long Dy = static_cast<long long>(Tile.Y) - Centers[i].Y;
			const long long D = Dx * Dx + Dy * Dy;
			if (D < Best) Best = D;
		}
		return Best;
	}

	template <typename TPoint>
	bool IsWanted(const TPoint& Tile, const TPoint* Centers, int Num, int Radius)
	{
		return Num > 0 && NearestRing(Tile, Centers, Num) <= Radius;
	}

	// With no centres nothing is dropped: a frame without pawns (a respawn,
	// a join in progress) must not empty the world.
	template <typename TPoint>
	bool ShouldDrop(const TPoint& Tile, const TPoint* Centers, int Num, int Radius)
	{
		return Num > 0 && NearestRing(Tile, Centers, Num) > Radius + 1;
	}

	// Upper bound on tiles the wanted set can hold.
	constexpr int MaxWanted(int Radius) { return MaxCenters * (2 * Radius + 1) * (2 * Radius + 1); }
}
