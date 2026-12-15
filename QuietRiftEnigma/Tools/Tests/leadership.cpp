#include "../../Source/QuietRiftEnigma/Private/QRTeamRules.h"
#include "../../Source/QuietRiftEnigma/Private/QRFrameRules.h"
#include <cassert>
#include <cstdio>

using namespace QRTeam;

int main()
{
	static_assert(Worker(true,true)>1.f && Worker(false,false)<Worker(false,true) && Worker(false,true)<1.f);
	static_assert(Experience(1,4,true)==.01f && Experience(1,3,false)==0 && Experience(90,0,true)==0);
	static_assert(Experience(10000,1,true)==.005f);
	constexpr auto first=Trial(1,8,0);
	static_assert(first.Tokens==4 && first.Food==160 && first.Meds==8 && first.Parts==25 && first.Days==5);
	constexpr auto fifth=Trial(5,10,4);
	static_assert(fifth.Tokens==16 && fifth.Days==17 && fifth.Meds==16 && fifth.Parts==65 && fifth.Food==190);
	const int counts[5][5]={{70,25,5,0,0},{55,30,13,2,0},{40,32,20,7,1},{25,30,25,15,5},{15,25,30,20,10}};
	int checks=0;
	for (int level=1;level<=5;level++)
	{
		int rolled[5]={};
		for (int i=0;i<100;++i) ++rolled[Tier(level,i)-1];
		for (int i=0;i<5;++i) assert(rolled[i]==counts[level-1][i]);
		for (int q=0;q<=10;++q)
		for (int a=0;a<=10;++a)
		for (int b=0;b<=10;++b)
		for (int variant=0;variant<8;++variant)
		{
			const float v=Magnitude(level,false,.1f*q,.1f*a,.1f*b);
			const float carry=Magnitude(level,true,.1f*q,.1f*a,.1f*b);
			assert(v>.0399f && v<.2401f && carry>.0499f && carry<.2501f);
			const float base=1.05f+.03f*q;
			auto normal=Effects(true,false,true,false,base,v,v,carry,false,variant);
			assert(normal.Pace>1 && normal.Travel>=1 && normal.Technique>=1);
			assert((normal.Morale>0)==bool(variant&1));
			auto shaken=Effects(true,false,true,false,base,v,v,carry,true,variant);
			assert(shaken.Pace<normal.Pace);
			auto newLead=Effects(true,false,false,false,base,v,v,carry,false,variant);
			auto veteran=Effects(true,false,false,true,base,v,v,carry,false,variant);
			assert(newLead.Pace<veteran.Pace && veteran.Pace<1);
			assert(veteran.Technique==1 && veteran.Travel==1 && veteran.Morale==0);
			auto field=Effects(false,true,false,true,base,v,v,carry,true,variant);
			assert(field.Morale==12 && field.Pace==1 && field.Technique==1 && field.Travel==1);
			auto absent=Effects(false,false,true,false,base,v,v,carry,false,variant);
			assert(absent.Morale==0 && absent.Pace==1 && absent.Technique==1 && absent.Travel==1);
			++checks;
		}
	}
	using namespace QRFrame;
	for (auto k : {Kind::Bunk,Kind::Lamp,Kind::Office,Kind::School})
	{
		assert(Furniture(k) && !Deck(k) && !Lid(k) && !Bearing(k));
		assert(Dimensions(k).X<400 && Dimensions(k).Y<400 && Dimensions(k).Z<300);
	}
	std::printf("%d leader combinations, tier odds, field duty, training bills and furniture passed\n",checks);
}
