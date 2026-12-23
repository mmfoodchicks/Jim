// g++ -std=c++20 -Wall -Wextra -Wshadow Tools/Tests/home_rules.cpp -o /tmp/home && /tmp/home
#include "../../Source/QuietRiftEnigma/Private/QRHomeRules.h"
#include <cassert>
#include <cmath>
#include <cstdio>
using namespace QRHome;

int main()
{
	// What people had before stays what it was: a bunk under a roof counts as before.
	static_assert(Of({Bed::Bunk,true,false,false,1})==Grade::Plain && Rest(Grade::Plain)==1.f && Heal(Grade::Plain)==1.f && Mood(Grade::Plain)==0.f);
	static_assert(Of({Bed::Bunk,false,true,true,0})==Grade::Rough && Of({Bed::Proper,false,true,true,0})==Grade::Rough);
	// Warmth and light make it good, a proper bed and a room of one's own make it fine.
	static_assert(Of({Bed::Bunk,true,true,true,2})==Grade::Good);
	static_assert(Of({Bed::Bunk,true,true,true,0})==Grade::Good);
	static_assert(Of({Bed::Proper,true,true,true,0})==Grade::Fine);
	static_assert(Of({Bed::Proper,true,true,true,1})!=Grade::Fine);
	static_assert(Of({Bed::Bunk,true,false,false,6})==Grade::Rough);

	// Every improvement is one: nothing better ever makes a home worse.
	for (int K=1; K<=2; ++K)
		for (int Bits=0; Bits<8; ++Bits)
			for (int Others=0; Others<8; ++Others)
			{
				const FPlace At{Bed(K),bool(Bits&1),bool(Bits&2),bool(Bits&4),Others};
				const auto Up=[&At](auto Change) { FPlace To=At; Change(To); assert(Of(To)>=Of(At)); };
				Up([](FPlace& P) { P.bRoof=true; });
				Up([](FPlace& P) { P.bWarm=true; });
				Up([](FPlace& P) { P.bLit=true; });
				Up([](FPlace& P) { P.Kind=Bed::Proper; });
				Up([](FPlace& P) { P.Others=P.Others>0 ? P.Others-1 : 0; });
			}
	for (int G=1; G<4; ++G)
		assert(Rest(Grade(G))>Rest(Grade(G-1)) && Heal(Grade(G))>Heal(Grade(G-1)) && Mood(Grade(G))>Mood(Grade(G-1)));

	assert(TableMood(0,8)==0.f && TableMood(8,8)==2.f && TableMood(8,16)==1.f && TableMood(16,8)==2.f && TableMood(8,0)==0.f);
	// Nobody stands in somebody else's place, and nobody on the table.
	for (int A=0; A<SeatsPerTable; ++A)
	{
		assert(std::fabs(Seat(A).X)>100. && std::fabs(Seat(A).Y)<100.);
		for (int B=A+1; B<SeatsPerTable; ++B) assert(std::hypot(Seat(A).X-Seat(B).X,Seat(A).Y-Seat(B).Y)>50.);
	}
	std::puts("home_rules: ok");
}
