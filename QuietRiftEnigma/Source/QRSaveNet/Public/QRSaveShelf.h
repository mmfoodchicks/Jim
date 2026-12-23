#pragma once

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

// The saves on the disk, engine-free (Tools/Tests/save_shelf.cpp).
//
// The game keeps its last eight autosaves in turn (design: AutosaveMaxSnapshots
// = 8). The quick save (pause menu, leaving the game) is a file of its own with
// its own backup. Every file ends in a short label: which turn it was, day,
// hour, place, and a sum over everything before it. The list in the main menu
// needs only the label, and a file without a good one was cut short. Files from
// before the label (one quick save and its backup) are older than any with one.
namespace QRShelf
{
	constexpr int Kept = 8;
	constexpr char Mark[] = "QRSHELF1";     // the very last bytes of a file
	constexpr std::size_t MarkSize = 8, CountSize = 8;

	struct FLabel
	{
		int Turn = 0;              // goes up by one with every save of any kind; no clock can turn it back
		int Version = 0;           // of the save
		int Seed = 0;
		int Day = 1;
		double Hour = 6.0;         // 0 to 24, sunrise = 6
		bool bCreative = false;
		std::string Place;         // empty: nowhere with a name
		std::int64_t Ticks = 0;    // when, by the player's own clock
	};

	inline std::uint64_t Sum(const std::uint8_t* Data, std::size_t Size)
	{
		std::uint64_t H = 14695981039346656037ull;
		for (std::size_t I = 0; I < Size; ++I) H = (H ^ Data[I]) * 1099511628211ull;
		return H;
	}

	// What goes behind the Size bytes of a save.
	inline std::string Foot(const FLabel& L, const std::uint8_t* Data, std::size_t Size)
	{
		std::string Place = L.Place;
		for (char& C : Place) if (C == '\n' || C == '\r') C = ' ';
		char Text[320];
		std::snprintf(Text, sizeof(Text), "\n%d %d %d %d %d %d %lld %llu %llu\n", L.Turn, L.Version, L.Seed,
			L.Day, int(L.Hour * 100.0 + 0.5), L.bCreative ? 1 : 0, static_cast<long long>(L.Ticks),
			static_cast<unsigned long long>(Size), static_cast<unsigned long long>(Sum(Data, Size)));
		std::string Out = Text + Place;
		char Count[16];
		std::snprintf(Count, sizeof(Count), "%08u", static_cast<unsigned>(Out.size()));
		return Out + Count + Mark;
	}

	inline bool HasMark(const std::uint8_t* File, std::size_t Size)
	{
		return Size >= MarkSize && std::memcmp(File + Size - MarkSize, Mark, MarkSize) == 0;
	}

	// False: no label, or the file is not what was written.
	inline bool Read(const std::uint8_t* File, std::size_t Size, FLabel& Out)
	{
		if (!HasMark(File, Size) || Size < MarkSize + CountSize) return false;
		const std::string Count(reinterpret_cast<const char*>(File + Size - MarkSize - CountSize), CountSize);
		const unsigned long long Long = std::strtoull(Count.c_str(), nullptr, 10);
		if (Long < 2 || Long > Size - MarkSize - CountSize) return false;
		const std::size_t Body = Size - MarkSize - CountSize - static_cast<std::size_t>(Long);
		const std::string Text(reinterpret_cast<const char*>(File + Body), static_cast<std::size_t>(Long));
		const std::size_t LineEnd = Text.find('\n', 1);
		if (LineEnd == std::string::npos) return false;
		std::int64_t N[7] = {};
		std::uint64_t Wrote = 0, Total = 0;
		const char* At = Text.c_str() + 1;
		char* Next = nullptr;
		for (int I = 0; I < 9; ++I, At = Next)
		{
			if (I < 7) N[I] = std::strtoll(At, &Next, 10);
			else (I == 7 ? Wrote : Total) = std::strtoull(At, &Next, 10);
			if (Next == At) return false;
		}
		if (Wrote != Body || Total != Sum(File, Body)) return false;
		FLabel L;
		L.Turn = int(N[0]);
		L.Version = int(N[1]);
		L.Seed = int(N[2]);
		L.Day = int(N[3]);
		L.Hour = double(N[4]) / 100.0;
		L.bCreative = N[5] != 0;
		L.Ticks = N[6];
		L.Place = Text.substr(LineEnd + 1);
		Out = L;
		return true;
	}

	// Turns of the autosave files, 0 = missing or not readable. Which one the
	// next autosave writes over: a useless one, else the oldest.
	inline int NextAuto(const std::vector<int>& Turns)
	{
		return int(std::min_element(Turns.begin(), Turns.end()) - Turns.begin());
	}

	// "14:05"
	inline std::string Clock(double Hour)
	{
		const int Minutes = (int(Hour * 60.0) % 1440 + 1440) % 1440;
		char Text[16];
		std::snprintf(Text, sizeof(Text), "%02d:%02d", Minutes / 60, Minutes % 60);
		return Text;
	}
}
