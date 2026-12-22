#pragma once
#include <algorithm>
#include <cstdint>
#include <vector>

// Pure placement planner. Never reorder the inventory's instance array or
// commit a partially packed grid if a large footprint cannot fit.
namespace QRGridPlan
{
	struct Piece { int Index, Width, Height, Group; };
	struct Spot { int Index, X, Y, W, H; bool Rotated; };
	inline bool SplitAllowed(int Quantity, int Take, int Limit, int Used, int Slots, int Liquid, int Loaded)
	{
		return Take>0 && Take<Quantity && Quantity<=Limit && Used<Slots && Liquid==0 && Loaded<0;
	}

	template<typename Free>
	bool FirstFit(Piece P, int W, int H, Free IsFree, Spot& Result)
	{
		if (P.Width<1 || P.Height<1 || W<=0 || H<=0) return false;
		for (int Turn=0; Turn<2; ++Turn)
		{
			if (Turn && P.Width==P.Height) break;
			const int SX = Turn ? P.Height : P.Width;
			const int SY = Turn ? P.Width : P.Height;
			for (int Y=0; Y<=H-SY; ++Y)
			for (int X=0; X<=W-SX; ++X)
			{
				if (!IsFree(X,Y,SX,SY)) continue;
				Result = {P.Index,X,Y,SX,SY,Turn!=0};
				return true;
			}
		}
		return false;
	}

	inline bool Pack(std::vector<Piece> Pieces, int W, int H, std::vector<Spot>& Result)
	{
		if (W<=0 || H<=0) return false;
		std::stable_sort(Pieces.begin(),Pieces.end(),[](Piece A, Piece B)
		{
			const auto L = std::int64_t(A.Width)*A.Height, R = std::int64_t(B.Width)*B.Height;
			return L!=R ? L>R : A.Group<B.Group;
		});
		std::vector<Spot> Plan;
		auto Free = [&Plan](int X,int Y,int SX,int SY)
		{
			for (const Spot& S : Plan)
				if (X<S.X+S.W && X+SX>S.X && Y<S.Y+S.H && Y+SY>S.Y) return false;
			return true;
		};
		for (const Piece& P : Pieces)
		{
			Spot S{};
			if (!FirstFit(P,W,H,Free,S)) return false;
			Plan.push_back(S);
		}
		Result.swap(Plan);
		return true;
	}

	// Several grids at once: the rig, the pockets and the pack.
	struct Grid { int Kind, Width, Height; };
	struct Put { int Index, Kind, X, Y, W, H; bool Rotated; };

	// First free cells for one piece, the grids tried in the order given.
	inline bool PlaceIn(const Piece& P, const std::vector<Grid>& Grids, std::vector<Put>& Taken)
	{
		for (const Grid& G : Grids)
		{
			auto Free = [&](int X,int Y,int SX,int SY)
			{
				for (const Put& T : Taken)
					if (T.Kind==G.Kind && X<T.X+T.W && X+SX>T.X && Y<T.Y+T.H && Y+SY>T.Y) return false;
				return true;
			};
			Spot S{};
			if (!FirstFit(P,G.Width,G.Height,Free,S)) continue;
			Taken.push_back({P.Index,G.Kind,S.X,S.Y,S.W,S.H,S.Rotated});
			return true;
		}
		return false;
	}

	// Biggest first. Taken only changes when every piece found cells.
	inline bool PlaceAll(std::vector<Piece> Pieces, const std::vector<Grid>& Grids, std::vector<Put>& Taken)
	{
		std::stable_sort(Pieces.begin(),Pieces.end(),[](const Piece& A, const Piece& B)
		{
			return std::int64_t(A.Width)*A.Height > std::int64_t(B.Width)*B.Height;
		});
		std::vector<Put> Plan = Taken;
		for (const Piece& P : Pieces)
			if (!PlaceIn(P,Grids,Plan)) return false;
		Taken.swap(Plan);
		return true;
	}
}
