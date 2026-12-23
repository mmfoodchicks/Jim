#pragma once
#include <algorithm>

// How good a home is: what the bed is, and what is round it. No engine types:
// Tools/Tests/home_rules.cpp runs this file.
//
// The design asks for residential tiers that change recovery and gives no
// numbers (merge patch 1.17, "Housing / morale / recovery"); they are ours. A
// plain home is what a bunk under a roof always was: its numbers are 1.
namespace QRHome
{
	enum class Grade : unsigned char { Rough, Plain, Good, Fine };
	enum class Bed : unsigned char { None, Bunk, Proper };

	constexpr int CrowdFrom=4;           // so many beds in one room are a dormitory
	struct FPlace
	{
		Bed Kind=Bed::None;
		bool bRoof=false, bWarm=false, bLit=false;
		int Others=0;                    // other beds in the same room
	};
	constexpr int Points(const FPlace& At)
	{
		if (At.Kind==Bed::None) return 0;
		int Sum=At.Kind==Bed::Proper ? 2 : 1;
		if (!At.bRoof) return Sum;       // a lamp and a fire in the open make no home
		Sum+=1+(At.bWarm ? 1 : 0)+(At.bLit ? 1 : 0);
		if (At.Others==0) ++Sum;
		if (At.Others>=CrowdFrom-1) --Sum;
		return Sum;
	}
	constexpr Grade Of(const FPlace& At)
	{
		if (!At.bRoof) return Grade::Rough;
		const int Sum=Points(At);
		return Sum>=6 ? Grade::Fine : Sum>=4 ? Grade::Good : Sum>=2 ? Grade::Plain : Grade::Rough;
	}

	constexpr const char* Name(Grade G)
	{
		return G==Grade::Fine ? "Fine home" : G==Grade::Good ? "Good home" : G==Grade::Plain ? "Plain home" : "Rough home";
	}
	// What a grade does: how fast they rest, how fast they heal in bed, points of mood.
	constexpr float Rest(Grade G) { return G==Grade::Fine ? 1.20f : G==Grade::Good ? 1.10f : G==Grade::Plain ? 1.f : .90f; }
	constexpr float Heal(Grade G) { return G==Grade::Fine ? 1.40f : G==Grade::Good ? 1.20f : G==Grade::Plain ? 1.f : .80f; }
	constexpr float Mood(Grade G) { return G==Grade::Fine ? 4.f : G==Grade::Good ? 2.f : G==Grade::Plain ? 0.f : -2.f; }

	// ── The table ───────────────────────────────────────────────
	constexpr int SeatsPerTable=8;
	constexpr float TableMood(int Seats,int Heads)
	{
		return Seats<=0 || Heads<=0 ? 0.f : 2.f*std::min(1.f,float(Seats)/float(Heads));
	}
	constexpr float TableMorale=1.f;     // on top of the hot meal, on days they eat it together
	// Where the seat stands, from the middle of a table of 2 m, in cm.
	struct FSpot { double X,Y; };
	constexpr FSpot Seat(int Number)
	{
		const int I=((Number%SeatsPerTable)+SeatsPerTable)%SeatsPerTable;
		return {I%2 ? 125. : -125.,-78.+52.*double(I/2)};
	}
}
