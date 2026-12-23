// g++ -std=c++20 -Wall -Wextra -Werror wreck_rules.cpp -o /tmp/wreck_rules && /tmp/wreck_rules
//
// Locked rooms in the wrecks: the design's arithmetic, a way into every room,
// and what a thousand worlds put in them.
#include "../../Source/QuietRiftEnigma/Private/QRWreckRules.h"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <map>
#include <set>
#include <string>
#include <vector>

using namespace QRWreck;

static bool Close(float A, float B) { return std::fabs(A-B)<1e-4f; }

int main()
{
	// Encyclopedia: PRY 1, CUT 2, POWER 2, AIR 2, HAZMAT 3, COLD 3, RAD 4,
	// CLIMB 1; TierBump = floor(score / 2).
	assert(Score(TagPry)==1 && Score(TagCut)==2 && Score(TagPower)==2 && Score(TagAir)==2);
	assert(Score(TagHazmat)==3 && Score(TagCold)==3 && Score(TagRad)==4 && Score(TagClimb)==1);
	assert(TierBump(TagPry)==0 && TierBump(TagCut|TagPower)==2 && TierBump(TagCut|TagRad)==3);

	// TierMid = min + (max - min) * d^1.35, weights by a bell of .85.
	assert(Close(TierMid(0,3,0.f),0.f) && Close(TierMid(1,4,1.f),4.f));
	assert(Close(TierMid(2,4,.5f),2.f+2.f*std::pow(.5f,1.35f)));
	assert(Close(TierWeight(2,2.f),1.f) && Close(TierWeight(3,2.f),std::exp(-1.f/(2.f*.7225f))));

	// Steps: in the order somebody does them, at least one way in, clearing
	// out last. A danger is never a lock.
	std::set<std::string> Ids;
	std::map<std::string,int> PerSite;
	for (const FRoom& R : Rooms)
	{
		assert(Ids.insert(R.Id).second);
		++PerSite[R.Site];
		EStep Todo[MaxSteps]={};
		const int N=StepsOf(R.Tags,Todo);
		assert(N>=2 && N<=MaxSteps && N==StepCount(R.Tags));
		assert(Todo[N-1]==EStep::Empty && StepAt(R.Tags,99)==EStep::Empty && StepAt(R.Tags,0)==Todo[0]);
		for (int I=0;I<N-1;++I) assert(Todo[I]!=EStep::Empty);
		for (int I=1;I<N;++I) assert(int(Todo[I-1])<int(Todo[I]));
		assert((R.Tags&(TagPry|TagCut|TagPower|TagClimb)) || Todo[0]==EStep::Unseal);
		assert(Close(SecondsFor(EStep::Empty,R.Tags),R.Tags&Dangers ? 12.f : 3.f));
		assert(R.TierLow>=0 && R.TierHigh<=6 && R.TierLow<R.TierHigh && R.OneIn>=1);
		assert(R.Good.Num>0 && R.Finds>=1 && R.Rest.Num>0 && R.RestLow>=1 && R.RestHigh>=R.RestLow);
		int With=0;
		for (int I=0;I<R.Good.Num;++I) With|=R.Good.At[I].With!=nullptr;
		assert(R.Sure.Num+R.Finds*(1+With)+R.RestHigh<=MaxDrops);
	}
	// "0-3 gated compartments" per wreck. The first way in at a wreck near the
	// start asks for no more than the pry bar the opening teaches.
	for (const auto& [Site,Count] : PerSite) assert(Count>=1 && Count<=3);
	assert(PerSite.size()==13);
	for (const char* Easy : {"MajorCrash_CommandBridge","MajorCrash_EngineeringCore","MinorCrash_Luggage","MinorCrash_Galley","MinorCrash_MedBay","BoreEight"})
	{
		bool bOne=false;
		for (const FRoom& R : Rooms) bOne|=!std::strcmp(R.Site,Easy) && R.Tags==TagPry;
		assert(bOne);
	}

	// Each tool that a step asks for exists once, and the bare-handed steps
	// need nothing.
	assert(!*Of(EStep::Unseal).Tool && !*Of(EStep::Empty).Tool);
	for (const EStep S : {EStep::Pry,EStep::Cut,EStep::Power,EStep::Climb})
		assert(*Of(S).Tool && *Of(S).Need && Of(S).Seconds>=3.f && Of(S).Seconds<=20.f);
	for (const FStep& S : Steps) assert(*S.Offer && *S.Doing && *S.State && !*S.Tool==!*S.Need);
	assert(Of(EStep::Cut).NoiseCm>Of(EStep::Pry).NoiseCm && Of(EStep::Pry).NoiseCm>Of(EStep::Power).NoiseCm);

	// The story's things are certain, each in one place.
	{
		std::map<std::string,int> Certain;
		for (const FRoom& R : Rooms)
			for (int I=0;I<R.Sure.Num;++I)
			{
				assert(R.OneIn==1);
				Certain[R.Sure.At[I].Item]+=R.Sure.At[I].Min;
			}
		assert(Certain["TEC_INTEL_FRAGMENT"]==3);
		for (const char* Part : {"REF_LAUNCH_DRIVE","REF_GUIDANCE_CORE","REF_CRYO_CRADLE"}) assert(Certain[Part]==1);
	}

	// The same world gives the same room; another world another one.
	{
		FDrop A[MaxDrops]={}, B[MaxDrops]={};
		const int N=Fill(Rooms[2],1234u,.4f,A), M=Fill(Rooms[2],1234u,.4f,B);
		assert(N==M);
		for (int I=0;I<N;++I) assert(A[I].Item==B[I].Item && A[I].Count==B[I].Count);
		int Differs=0;
		for (std::uint32_t Seed=1;Seed<=50;++Seed)
		{
			FDrop C[MaxDrops]={};
			const int K=Fill(Rooms[2],Seed,.4f,C);
			bool bSame=K==N;
			for (int I=0;I<K && bSame;++I) bSame=A[I].Item==C[I].Item && A[I].Count==C[I].Count;
			Differs+=!bSame;
		}
		assert(Differs>40);
	}

	// A thousand worlds.
	for (const FRoom& R : Rooms)
	{
		int There=0, Total=0;
		float Near=0.f, Far=0.f;
		std::map<std::string,int> Seen;
		for (std::uint32_t Seed=1;Seed<=1000;++Seed)
		{
			There+=InThisWorld(R,Seed*2654435761u);
			for (const float Depth : {.1f,.95f})
			{
				FDrop Out[MaxDrops]={};
				const int N=Fill(R,Seed*2654435761u,Depth,Out);
				assert(N>=R.Sure.Num+1 && N<=MaxDrops);
				std::set<std::string> Once;
				for (int I=0;I<N;++I)
				{
					assert(Out[I].Item && *Out[I].Item && Out[I].Count>=1 && Out[I].Count<=120);
					assert(Once.insert(Out[I].Item).second);        // one heap per thing
					assert(Out[I].bMany || Out[I].Count==1);        // one gun, not three
					(Depth<.5f ? Near : Far)+=float(Out[I].Tier);
					++Seen[Out[I].Item];
					++Total;
				}
				for (int I=0;I<R.Sure.Num;++I) assert(Once.count(R.Sure.At[I].Item));
				for (int I=0;I<R.Good.Num;++I)
					if (R.Good.At[I].With && Once.count(R.Good.At[I].Item)) assert(Once.count(R.Good.At[I].With));
			}
		}
		assert(R.OneIn==1 ? There==1000 : There>250 && There<420);
		// Deeper wrecks hold better things, and no row in a pool is there for
		// nothing.
		assert(Far>=Near);
		for (const FPool* P : {&R.Sure,&R.Good,&R.Rest})
			for (int I=0;I<P->Num;++I)
				if (!Seen.count(P->At[I].Item)) std::printf("  never in %s: %s (tier %d)\n",R.Id,P->At[I].Item,P->At[I].Tier);
		assert(Total>0);
	}

	// Harder rooms are worth it: with the same goods, two tags beat one.
	{
		const FRoom Easy{"A","S","",TagPry,2,4,{},Loot::Guns,1,Loot::Rounds,1,1,1};
		const FRoom Hard{"B","S","",TagCut|TagPower,2,4,{},Loot::Guns,1,Loot::Rounds,1,1,1};
		int A=0,B=0;
		for (std::uint32_t Seed=1;Seed<=2000;++Seed)
		{
			FDrop X[MaxDrops]={}, Y[MaxDrops]={};
			Fill(Easy,Seed*77u,.4f,X); Fill(Hard,Seed*77u,.4f,Y);
			A+=X[0].Tier; B+=Y[0].Tier;
		}
		assert(B>A+2000);
		std::printf("wreck rules: %d rooms in %d wrecks; two locks lift the best find by %.1f tiers\n",RoomCount,int(PerSite.size()),float(B-A)/2000.f);
	}
}
