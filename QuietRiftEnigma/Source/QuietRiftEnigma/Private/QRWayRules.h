#pragma once
#include <climits>
#include <cstdlib>
#include <queue>
#include <vector>

// A way on foot across the biome grid. The design wants one from the start to
// every depth and every kind of land whenever a world is made. Engine-free:
// Tools/Tests/way_rules.cpp runs it, QRWayCheck.cpp asks the real ground.
namespace QRWays
{
	enum class EFound : unsigned char { Yes, No, OutOfTime };

	// Cells are Y * W + X. Whether the ground between two neighbours can be
	// walked is a dear question, so it is only asked along a way that would
	// otherwise do, and never twice.
	class FSearch
	{
	public:
		FSearch(int InW, int InH) : W(InW), H(InH), Edges(size_t(InW) * size_t(InH) * 2, 0) {}

		int Asked = 0;
		int Blocked = 0;

		// May(cell): somebody can be there at all. Walks(a, b): from one to its
		// neighbour. Stop(): no more time.
		template<class MayT, class WalksT, class StopT>
		EFound Find(int From, int To, MayT&& May, WalksT&& Walks, StopT&& Stop, std::vector<int>& Way)
		{
			while (!Stop())
			{
				if (!Plan(From, To, May, Way)) return EFound::No;
				bool bGood = true;
				for (size_t I = 1; I < Way.size() && bGood; ++I)
				{
					unsigned char& Known = Edges[Key(Way[I - 1], Way[I])];
					if (Known == 0)
					{
						if (Stop()) return EFound::OutOfTime;
						++Asked;
						Known = Walks(Way[I - 1], Way[I]) ? 1 : 2;
						Blocked += Known == 2;
					}
					bGood = Known == 1;
				}
				if (bGood) return EFound::Yes;
			}
			return EFound::OutOfTime;
		}

	private:
		int W, H;
		std::vector<unsigned char> Edges;   // 0 not asked, 1 walks, 2 doesn't
		std::vector<int> Cost, Before;

		size_t Key(int A, int B) const
		{
			const int Low = A < B ? A : B;
			return size_t(Low) * 2 + (std::abs(A - B) == 1 ? 0 : 1);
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
					if (Next < 0 || Here.Gone + 1 >= Cost[size_t(Next)] || Edges[Key(Here.Cell, Next)] == 2 || !May(Next)) continue;
					Cost[size_t(Next)] = Here.Gone + 1;
					Before[size_t(Next)] = Here.Cell;
					Open.push({Here.Gone + 1 + Left(Next), Here.Gone + 1, Next});
				}
			}
			if (Cost[size_t(To)] == INT_MAX) return false;
			for (int C = To; C != -1; C = Before[size_t(C)]) Way.push_back(C);
			for (size_t A = 0, B = Way.size() - 1; A < B; ++A, --B) { const int Keep = Way[A]; Way[A] = Way[B]; Way[B] = Keep; }
			return true;
		}
	};
}
