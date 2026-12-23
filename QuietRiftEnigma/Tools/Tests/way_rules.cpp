// g++ -std=c++20 -Wall -Wextra -Werror way_rules.cpp -o /tmp/way_rules && /tmp/way_rules
#include "../../Source/QuietRiftEnigma/Private/QRWayRules.h"
#include <cassert>
#include <cstdio>
#include <string>

using namespace QRWays;

int main()
{
	// '#' nobody can be there, '|' a cliff on the right side of that cell.
	const std::vector<std::string> Land = {
		"S...|.....",
		"....|.....",
		"....|..##.",
		"....|..#X#",
		".....|.##.",
		"....|....G",
	};
	const int W = 10, H = 6;
	const auto Of = [&](char C) { for (int I = 0; I < W * H; ++I) if (Land[size_t(I / W)][size_t(I % W)] == C) return I; return -1; };
	const auto May = [&](int C) { return Land[size_t(C / W)][size_t(C % W)] != '#'; };
	int Steps = 0;
	const auto Walks = [&](int A, int B)
	{
		++Steps;
		const int Low = A < B ? A : B;
		return !(std::abs(A - B) == 1 && Land[size_t(Low / W)][size_t(Low % W)] == '|');
	};
	const auto Never = [] { return false; };
	std::vector<int> Way;

	// Round the cliff: row 4's own cliff stands one further right, so the way
	// slips through between them.
	FSearch Search(W, H);
	assert(Search.Find(Of('S'), Of('G'), May, Walks, Never, Way) == EFound::Yes);
	assert(Way.front() == Of('S') && Way.back() == Of('G'));
	for (size_t I = 1; I < Way.size(); ++I)
	{
		const int D = std::abs(Way[I] - Way[I - 1]);
		assert((D == 1 || D == W) && May(Way[I]));
		assert(Walks(Way[I - 1], Way[I]));
	}
	assert(Search.Blocked >= 1);
	// Asked once each, however many ways go over the same ground.
	const int Asked = Search.Asked;
	assert(Search.Find(Of('S'), Of('G'), May, Walks, Never, Way) == EFound::Yes && Search.Asked == Asked);

	// Walled in on all sides; and off the map.
	assert(Search.Find(Of('S'), Of('X'), May, Walks, Never, Way) == EFound::No);
	assert(Search.Find(Of('S'), 99, May, Walks, Never, Way) == EFound::No && Way.empty());
	assert(Search.Find(Of('S'), Of('S'), May, Walks, Never, Way) == EFound::Yes && Way.size() == 1);

	// A cliff right across the map: it gives up when the time is up, and
	// says no when it has all the time in the world.
	const auto Rift = [](int A, int B) { const int Low = A < B ? A : B; return !(std::abs(A - B) == 1 && Low % 200 == 99); };
	const auto Anywhere = [](int) { return true; };
	FSearch Hurried(200, 200), Patient(200, 200);
	int Clock = 0;
	assert(Hurried.Find(0, 200 * 200 - 1, Anywhere, Rift, [&] { return ++Clock > 150; }, Way) == EFound::OutOfTime);
	assert(Patient.Find(0, 200 * 200 - 1, Anywhere, Rift, Never, Way) == EFound::No && Patient.Blocked == 200);

	// In small slices it does the same work, not more of it.
	FSearch Sliced(200, 200);
	int Slices = 0;
	EFound Says = EFound::OutOfTime;
	while (Says == EFound::OutOfTime)
	{
		int Left = 3;
		Says = Sliced.Find(0, 200 * 200 - 1, Anywhere, Rift, [&] { return --Left < 0; }, Way);
		assert(++Slices < 40000);
	}
	assert(Says == EFound::No && Sliced.Asked == Patient.Asked && Slices > 50);

	// Told of a wall it goes round at once; the wall is tried when the way
	// round is much longer, or when there is none.
	for (const int Gap : {25, 90, -1})
	{
		const auto Fence = [&](int A, int B) { const int Low = A < B ? A : B; return !(std::abs(A - B) == 1 && Low % 100 == 49 && Low / 100 != Gap); };
		FSearch Told(100, 100), Blind(100, 100);
		for (int Y = 0; Y < 100; ++Y) if (Y != Gap) Told.Suspect(Y * 100 + 49, Y * 100 + 50);
		const EFound Want = Gap < 0 ? EFound::No : EFound::Yes;
		assert(Told.Find(10 * 100 + 45, 10 * 100 + 55, Anywhere, Fence, Never, Way) == Want);
		const size_t Long = Way.size();
		assert(Blind.Find(10 * 100 + 45, 10 * 100 + 55, Anywhere, Fence, Never, Way) == Want && Way.size() == Long);
		if (Gap == 25) assert(Told.Blocked == 0 && Told.Asked == 40 && Blind.Blocked > 15);
	}
	{
		// What was taken for a wall is a way after all.
		FSearch Wrong(100, 100);
		for (int Y = 0; Y < 100; ++Y) Wrong.Suspect(Y * 100 + 49, Y * 100 + 50);
		assert(Wrong.Find(4545, 4555, Anywhere, [](int, int) { return true; }, Never, Way) == EFound::Yes && Way.size() == 11);
	}

	// The full map, 64 km in cells of 128 m: only the way itself is asked for.
	FSearch Big(500, 500);
	const int From = 250 * 500 + 55, To = 250 * 500 + 250;
	assert(Big.Find(From, To, [](int) { return true; }, [](int, int) { return true; }, Never, Way) == EFound::Yes);
	assert(int(Way.size()) == 196 && Big.Asked == 195);
	assert(Steps > 0);
	std::puts("way rules: ok");
}
