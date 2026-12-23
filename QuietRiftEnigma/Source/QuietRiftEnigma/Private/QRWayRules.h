#pragma once
#include <climits>
#include <cstdlib>
#include <queue>
#include <vector>

// The shortest way over a grid of squares. Two users: QRWayCheck.cpp, whether a
// new world can be walked at all, and QRDetourRules.h, how somebody gets round a
// wall. Engine-free: Tools/Tests/way_rules.cpp runs it.
namespace QRWays
{
	enum class EFound : unsigned char { Yes, No, OutOfTime };

	// Cells are Y * W + X. Whether one can walk from a cell to its neighbour is
	// a dear question, so it is only asked along a way that would otherwise do,
	// from its start on, and never twice. The other direction is a question of
	// its own: down a ledge is not up it.
	class FSearch
	{
	public:
		FSearch(int InW, int InH) : W(InW), H(InH), Edges(size_t(InW) * size_t(InH) * 4, 0) {}

		int Asked = 0;
		int Blocked = 0;

		// Very likely a wall between these two neighbours: tried only when every
		// way round it is this many cells longer.
		static constexpr int Doubt = 40;
		void Suspect(int A, int B)
		{
			for (const size_t E : {Key(A, B), Key(B, A)}) if (Edges[E] == 0) Edges[E] = 3;
		}

		// There is a doorway between these two after all.
		void Trust(int A, int B)
		{
			for (const size_t E : {Key(A, B), Key(B, A)}) if (Edges[E] == 3) Edges[E] = 0;
		}

		// May(cell): somebody can be there at all. Walks(a, b): from one to its
		// neighbour. Stop(): no more time; asked again for the same two cells it
		// goes on where it was.
		template<class MayT, class WalksT, class StopT>
		EFound Find(int From, int To, MayT&& May, WalksT&& Walks, StopT&& Stop, std::vector<int>& Way)
		{
			Way.clear();
			if (Planned.empty() || Planned.front() != From || Planned.back() != To) bPlanned = false;
			for (;;)
			{
				if (!bPlanned && !Plan(From, To, May, Planned)) { Planned.clear(); return EFound::No; }
				bPlanned = true;
				for (size_t I = 1; I < Planned.size() && bPlanned; ++I)
				{
					unsigned char& Known = Edges[Key(Planned[I - 1], Planned[I])];
					if (Known == 0 || Known == 3)
					{
						if (Stop()) return EFound::OutOfTime;
						++Asked;
						Known = Walks(Planned[I - 1], Planned[I]) ? 1 : 2;
						Blocked += Known == 2;
					}
					bPlanned = Known == 1;
				}
				if (bPlanned) { Way = Planned; return EFound::Yes; }
				if (Stop()) return EFound::OutOfTime;
			}
		}

	private:
		int W, H;
		std::vector<unsigned char> Edges;   // 0 not asked, 1 walks, 2 doesn't, 3 doubtful
		std::vector<int> Cost, Before, Planned;
		bool bPlanned = false;

		static size_t Key(int A, int B)
		{
			const int By = B - A;
			return size_t(A) * 4 + (By == 1 ? 0 : By == -1 ? 1 : By > 0 ? 2 : 3);
		}

		// The shortest way over everything not yet known to be blocked.
		template<class MayT>
		bool Plan(int From, int To, MayT&& May, std::vector<int>& Way)
		{
			Way.clear();
			if (From < 0 || To < 0 || From >= W * H || To >= W * H || !May(From) || !May(To)) return false;
			Cost.assign(size_t(W) * size_t(H), INT_MAX);
			Before.assign(size_t(W) * size_t(H), -1);
			const auto Left = [&](int C) { return std::abs(C % W - To % W) + std::abs(C / W - To / W); };
			struct FOpen
			{
				int Whole, Gone, Cell;
				bool operator<(const FOpen& O) const { return Whole != O.Whole ? Whole > O.Whole : Gone < O.Gone; }
			};
			std::priority_queue<FOpen> Open;
			Cost[size_t(From)] = 0;
			Open.push({Left(From), 0, From});
			while (!Open.empty())
			{
				const FOpen Here = Open.top();
				Open.pop();
				if (Here.Cell == To) break;
				if (Here.Gone > Cost[size_t(Here.Cell)]) continue;
				const int X = Here.Cell % W, Y = Here.Cell / W;
				const int Around[4] = {X > 0 ? Here.Cell - 1 : -1, X + 1 < W ? Here.Cell + 1 : -1,
					Y > 0 ? Here.Cell - W : -1, Y + 1 < H ? Here.Cell + W : -1};
				for (const int Next : Around)
				{
					if (Next < 0) continue;
					const unsigned char Known = Edges[Key(Here.Cell, Next)];
					const int Gone = Here.Gone + (Known == 3 ? 1 + Doubt : 1);
					if (Known == 2 || Gone >= Cost[size_t(Next)] || !May(Next)) continue;
					Cost[size_t(Next)] = Gone;
					Before[size_t(Next)] = Here.Cell;
					Open.push({Gone + Left(Next), Gone, Next});
				}
			}
			if (Cost[size_t(To)] == INT_MAX) return false;
			for (int C = To; C != -1; C = Before[size_t(C)]) Way.push_back(C);
			for (size_t A = 0, B = Way.size() - 1; A < B; ++A, --B) { const int Keep = Way[A]; Way[A] = Way[B]; Way[B] = Keep; }
			return true;
		}
	};
}
