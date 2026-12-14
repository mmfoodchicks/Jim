#include "../../Source/QuietRiftEnigma/Private/QRMenuState.h"
#include <cassert>
#include <cstdio>
using namespace QRMenuState;

int main()
{
	int Cases = 0;
	for (Stage State : {Stage::Open,Stage::Learned,Stage::Locked})
	{
		int Count = 0;
		for (int I=0; I<3; ++I) Count += ResearchTab(I,State);
		assert(Count==1 && ResearchTab(3,State));
		for (unsigned Mask=0; Mask<64; ++Mask)
		for (float Progress : {0.f,25.f,100.f})
		for (float Goal : {0.f,100.f})
		{
			const bool Active=Mask&1, Cost=Mask&2, Stocked=Mask&4, Paid=Mask&8, Discover=Mask&16, Parts=Mask&32;
			const Action Result = Project(State,Active,Cost&&!Paid,Stocked,Progress,Goal,Paid,Discover,Parts);
			if (State==Stage::Learned) assert(Result==Action::Learned);
			if (State==Stage::Locked) assert(Result==Action::Locked);
			if (State!=Stage::Open || Active) assert(!CanStart(Result));
			if (State==Stage::Open && !Active)
			{
				if (Cost&&!Paid) assert(Result==(Stocked ? Action::Pay : Action::Missing));
				else if (Goal>Progress) assert(CanStart(Result));
				else if (Discover || Parts) assert(!CanStart(Result));
			}
			if (Paid) assert(Result!=Action::Pay && Result!=Action::Missing && Result!=Action::Start);
			if (Result==Action::Pay) assert(Cost && !Paid && Stocked && State==Stage::Open && !Active);
			++Cases;
		}
	}
	assert(Project(Stage::Open,false,false,false,0,0,false,true,false)==Action::Find);
	assert(Project(Stage::Open,false,false,false,50,50,true,false,true)==Action::Study);
	assert(Project(Stage::Open,false,false,false,12,50,false,false,false)==Action::Resume);
	for (int Mask=0;Mask<8;++Mask)
	{
		const bool Open=Mask&1, Stocked=Mask&2, Station=Mask&4;
		assert(BuildTab(0,Open,Stocked,Station));
		assert(BuildTab(1,Open,Stocked,Station)==(Open&&Stocked));
		assert(BuildTab(2,Open,Stocked,Station)==Station);
		assert(BuildTab(3,Open,Stocked,Station)==!Open);
		assert((BuildRank(Open,Stocked)==2)==!Open);
		assert((BuildRank(Open,Stocked)==0)==(Open&&Stocked));
	}
	assert(Trust(0,0)==1 && Trust(25,50)==.5f && Trust(100,50)==1 && Trust(-1,50)==0);
	for (int Goal=1;Goal<=100;++Goal)
	for (int Value=0;Value<=100;++Value) assert((Trust(Value,Goal)==1)==(Value>=Goal));
	std::printf("%d research combinations, 8 build states, 10100 trust samples passed\n",Cases);
}
