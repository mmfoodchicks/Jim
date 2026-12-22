// g++ -std=c++20 -Wall -Wextra -Wshadow Tools/Tests/obscura_rules.cpp -o /tmp/obscura_rules && /tmp/obscura_rules
// The trail to the capital: what counts, when the search area appears, and that
// it always closes in on the right place without ever giving the spot away.
#include "../../Source/QuietRiftEnigma/Public/QRObscuraRules.h"
#include <cassert>
#include <cstdio>
#include <cstring>

using namespace QRObscura;

int main()
{
	// Every clue has a line of its own, and the ones that use the name say so.
	for (int K=0; K<Kinds; ++K)
	{
		const FClue& C=Clues[K];
		assert(C.Most>=1 && C.Most<=MostLines && C.Thing && C.Where);
		for (int I=0; I<MostLines; ++I)
		{
			assert((C.Learned[I]!=nullptr)==(I<C.Most));
			if (!C.Learned[I]) continue;
			assert(std::strlen(C.Learned[I])<130);
			if (!C.bNames) assert(!std::strstr(C.Learned[I],"Obscura"));
			for (int L=0; L<K; ++L) for (int J=0; J<Clues[L].Most; ++J) assert(std::strcmp(C.Learned[I],Clues[L].Learned[J])!=0);
		}
		if (C.bNames) assert(std::strstr(C.Learned[0],"Obscura"));
	}

	// Nothing before the third lead, from whatever source, and no one kind is
	// enough for the smallest area.
	int Have[Kinds]={};
	assert(Leads(Have)==0 && !NameKnown(Have) && RingOf(0)==-1 && RingOf(2)==-1 && RingOf(3)==0 && RingOf(12)==9 && RingOf(40)==Rings-1);
	Have[int(EClue::Posts)]=99;
	assert(Leads(Have)==3 && !NameKnown(Have));
	Have[int(EClue::Camps)]=1;
	assert(Leads(Have)==4 && NameKnown(Have));
	for (const FClue& C : Clues) assert(C.Most<LastRing/2);
	// It can be walked to its end without a fight, without friends and without
	// anything from the hearts of the sites.
	{
		int Quiet[Kinds]={};
		for (const EClue K : {EClue::Fragments,EClue::Sites,EClue::Papers,EClue::Posts}) Quiet[int(K)]=9;
		assert(Leads(Quiet)==LastRing);
	}
	assert(AllOfThem()>LastRing+4);

	// The areas: each inside the last, always round the capital, never with the
	// capital in the middle, and clearly smaller every time.
	for (const double Land : {3400.,6800.,13600.,27200.})
		for (std::uint32_t Seed=1; Seed<=400; ++Seed)
		{
			const double CX=Seed%3 ? 0. : 120., CY=Seed%5 ? 0. : -75.;
			double Bends=0.;
			FRing Was;
			for (int R=0; R<Rings; ++R)
			{
				const FRing Now=RingAt(Seed,R,Land,CX,CY);
				const double Away=std::hypot(Now.X-CX,Now.Y-CY);
				assert(Away<=Now.R*.56 && Away>=Now.R*.19);
				assert(Now.R>=LeastM-.01 && Now.R>FoundM);
				assert(std::hypot(Now.X,Now.Y)+Now.R<Land*1.1);
				if (R>0)
				{
					assert(std::hypot(Now.X-Was.X,Now.Y-Was.Y)+Now.R<=Was.R+.01);
					assert(Now.R<Was.R*.9);
					Bends+=std::abs(std::remainder(std::atan2(Now.Y-CY,Now.X-CX)-std::atan2(Was.Y-CY,Was.X-CX),6.2831853));
				}
				Was=Now;
			}
			assert(Bends>.3);
			// The same world draws the same area again.
			const FRing Again=RingAt(Seed,Rings-1,Land,CX,CY);
			assert(Again.X==Was.X && Again.Y==Was.Y && Again.R==Was.R);
		}
	assert(RadiusM(0,3400.)>1800. && RadiusM(9,3400.)<360. && RadiusM(9,27200.)<2000.);

	std::puts("obscura_rules: ok");
	return 0;
}
