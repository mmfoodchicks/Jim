// g++ -std=c++20 -Wall -Wextra -Werror -I ../../Source/QuietRiftEnigma/Public camp_home.cpp -o /tmp/camp_home && /tmp/camp_home
#include "QRCampHomeRules.h"
#include <cassert>
#include <cstdio>
#include <fstream>
#include <initializer_list>
#include <sstream>
#include <string>

static void Words(const char* Text)
{
	const std::string S(Text);
	assert(S.size() > 12 && S.size() < 240);
	for (const char C : S) assert(static_cast<unsigned char>(C) < 128);
}

int main()
{
	using namespace QRCampHome;

	// ── who is about ──
	for (int K = 0; K < int(Kind::Count); ++K)
	{
		const Kind Which = Kind(K);
		for (int People = 0; People <= 80; ++People)
			for (int Soldiers = 0; Soldiers <= People; Soldiers += 3)
			{
				const int Hands = Idle(People, Soldiers, 0, true, QRCamp::Talks(Which));
				const int All = Fighters(Which, Soldiers, Hands);
				assert(All >= Soldiers && All <= Soldiers + Hands && Hands <= People);
				const int Day = GuardsUp(Which, Soldiers, All, false, false), Night = GuardsUp(Which, Soldiers, All, true, false);
				const int Alarm = GuardsUp(Which, Soldiers, All, false, true);
				assert(Night <= Day && Day <= Alarm && Alarm <= Life(Which).GuardsOut && Alarm <= All);
				assert((Soldiers == 0 && All == 0) || Night >= 1);
				assert(WalkersUp(Which, Hands, true, false) <= WalkersUp(Which, Hands, false, false));
				assert(WalkersUp(Which, Hands, false, true) == 0 && WalkersUp(Which, Hands, false, false) <= Hands);
			}
	}
	// A hideout on the first day: five people, two of them soldiers, one leads.
	// Three guns and a leader is too much for a knife, and can be done at night.
	const int Raiders = Fighters(Kind::Splinter, 2, Idle(5, 2, 0, true, false));
	assert(Raiders == 4);
	assert(GuardsUp(Kind::Splinter, 2, Raiders, false, false) == 2 && GuardsUp(Kind::Splinter, 2, Raiders, true, false) == 1);
	assert(GuardsUp(Kind::Splinter, 2, Raiders, false, true) == 4);
	// The capital never has more than eight up at once, however large it grew.
	assert(GuardsUp(Kind::Concordat, 40, 52, false, true) == 8 && GuardsUp(Kind::Concordat, 40, 52, true, false) == 4);
	// Somebody shoots everywhere, and somebody comes close except at the capital.
	for (int K = 0; K < int(Kind::Count); ++K) assert(Shoots(Kind(K), 0) && Shoots(Kind(K), 1) == (Kind(K) == Kind::Concordat));

	// ── friend or foe ──
	for (int K = 0; K < int(Kind::Count); ++K)
	{
		assert(ShootsAtSight(Kind(K), false, true, true));
		assert(ShootsAtSight(Kind(K), false, false, false) == !QRCamp::Talks(Kind(K)));
	}
	assert(ShootsAtSight(Kind::Engineers, true, false, false));
	assert(!ShootsAtSight(Kind::Concordat, true, false, true));
	assert(ReserveSeconds(true) > ReserveSeconds(false));

	// ── when they have had enough ──
	assert(!Breaks(Kind::Splinter, 5, 2, true) && Breaks(Kind::Splinter, 5, 1, true) && Breaks(Kind::Splinter, 5, 1, false));
	assert(!Breaks(Kind::Splinter, 0, 0, true));
	for (int K = 0; K < int(Kind::Count); ++K)
		for (int Start = 1; Start < 50; ++Start)
		{
			assert(Breaks(Kind(K), Start, 0, true));
			assert(!Breaks(Kind(K), Start, Start, true));
			if (Start > 1) assert(!Breaks(Kind(K), Start, Start - 1, false) || Start < 3);
			// Without the leader never later than with them.
			for (int Left = 0; Left <= Start; ++Left) if (Breaks(Kind(K), Start, Left, true)) assert(Breaks(Kind(K), Start, Left, false));
		}
	assert(!Breaks(Kind::Concordat, 30, 1, true) && Breaks(Kind::Concordat, 30, 14, false) && !Breaks(Kind::Concordat, 30, 16, false));

	// ── words and things ──
	static_assert(TalkCount == int(Kind::Splinter));
	for (const Talk& T : Talks)
	{
		for (const char* Line : T.Guard) Words(Line);
		for (const char* Line : T.Walker) Words(Line);
		Words(T.Leader);
	}
	for (const char* Line : { Sour, AtNight, ImrieSees, ImrieFights, ImrieAlone }) Words(Line);
	std::ifstream File("../../Content/QuietRift/Data/DT_ItemStats.csv");
	std::stringstream All;
	All << File.rdbuf();
	assert(!All.str().empty());
	for (const Find& F : Loot)
	{
		assert(All.str().find("\n" + std::string(F.Id) + ",") != std::string::npos);
		assert(Share(F, 0.f) == F.Least && Share(F, 1.f) == F.Most);
	}
	std::puts("camp_home: ok");
}
