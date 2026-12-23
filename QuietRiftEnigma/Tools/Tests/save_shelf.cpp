// g++ -std=c++17 -Wall -Wextra -Wshadow Tools/Tests/save_shelf.cpp -o /tmp/save_shelf && /tmp/save_shelf
#include "../../Source/QRSaveNet/Public/QRSaveShelf.h"
#include <cassert>
#include <random>
using namespace QRShelf;

namespace
{
	using FBytes = std::vector<std::uint8_t>;

	FBytes File(const FBytes& Body, const FLabel& L)
	{
		FBytes Out = Body;
		const std::string Tail = Foot(L, Body.data(), Body.size());
		Out.insert(Out.end(), Tail.begin(), Tail.end());
		return Out;
	}
}

int main()
{
	std::mt19937 Dice(7);
	FBytes Body(20000);
	for (auto& B : Body) B = std::uint8_t(Dice());
	FLabel L;
	L.Turn = 41; L.Version = 16; L.Seed = -2047; L.Day = 12; L.Hour = 14.25;
	L.bCreative = true; L.Place = "Razorstone Ridge"; L.Ticks = 638700000000000000ll;

	// What was written is what is read.
	const FBytes Whole = File(Body, L);
	FLabel R;
	assert(HasMark(Whole.data(), Whole.size()) && Read(Whole.data(), Whole.size(), R));
	assert(R.Turn == 41 && R.Version == 16 && R.Seed == -2047 && R.Day == 12);
	assert(R.bCreative && R.Place == L.Place && R.Ticks == L.Ticks && Clock(R.Hour) == "14:15");

	// Cut short anywhere, or changed anywhere in the save: not whole.
	for (std::size_t Cut = 0; Cut < Whole.size(); Cut += Cut + 400 < Whole.size() ? 137 : 1)
		assert(!Read(Whole.data(), Cut, R));
	for (int N = 0; N < 200; ++N)
	{
		FBytes Bad = Whole;
		Bad[Dice() % Body.size()] ^= std::uint8_t(1 + Dice() % 255);
		assert(!Read(Bad.data(), Bad.size(), R));
	}
	// Any other file: not whole, and no crash.
	for (int N = 0; N < 200; ++N)
	{
		FBytes Junk(Dice() % 60);
		for (auto& B : Junk) B = std::uint8_t(Dice());
		if (N % 2) Junk.insert(Junk.end(), Mark, Mark + MarkSize);
		assert(!Read(Junk.data(), Junk.size(), R));
	}
	// No place, or one with a line break in it.
	L.Place.clear();
	FBytes Plain = File(Body, L);
	assert(Read(Plain.data(), Plain.size(), R) && R.Place.empty());
	L.Place = "Two\nlines";
	Plain = File(Body, L);
	assert(Read(Plain.data(), Plain.size(), R) && R.Place == "Two lines");

	// Eight files in turn: always the last eight, whatever is on the disk first.
	std::vector<int> Turns(Kept, 0);
	int Turn = 5;
	for (int N = 0; N < 50; ++N)
	{
		if (N % 3 == 0) ++Turn;           // a quick save in between takes a turn too
		Turns[std::size_t(NextAuto(Turns))] = ++Turn;
		assert(*std::max_element(Turns.begin(), Turns.end()) == Turn);
	}
	const int Oldest = *std::min_element(Turns.begin(), Turns.end());
	Turns[3] = 0;                         // one cannot be read any more: it goes first
	assert(NextAuto(Turns) == 3);
	Turns[3] = ++Turn;
	assert(Turns[std::size_t(NextAuto(Turns))] >= Oldest);

	assert(Clock(0.0) == "00:00" && Clock(23.999) == "23:59" && Clock(24.0) == "00:00" && Clock(6.5) == "06:30");
	std::puts("save shelf ok");
	return 0;
}
