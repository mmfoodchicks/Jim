// g++ -std=c++17 -Wall -Wextra -Wshadow Tools/Tests/morale_rules.cpp -o /tmp/morale && /tmp/morale
#include "../../Source/QuietRiftEnigma/Private/QRMoraleRules.h"
#include <algorithm>
#include <cassert>
#include <cstdio>
#include <string_view>
using namespace QRMorale;

int main()
{
	// The design's bands.
	static_assert(BandOf(0)==Band::Broken && BandOf(19.9f)==Band::Broken && BandOf(20)==Band::Low && BandOf(49.9f)==Band::Low);
	static_assert(BandOf(50)==Band::Steady && BandOf(79.9f)==Band::Steady && BandOf(80)==Band::High && BandOf(100)==Band::High);

	// Refusal: worse mood, more danger and no head never make people more willing.
	for (int B=0; B<4; ++B)
		for (int L=0; L<2; ++L)
		{
			assert(RefuseShare(Band(B),Danger::Wild,L)>=RefuseShare(Band(B),Danger::Rough,L));
			assert(RefuseShare(Band(B),Danger::Wild,false)>=RefuseShare(Band(B),Danger::Wild,true));
			if (B) assert(RefuseShare(Band(B-1),Danger::Wild,L)>=RefuseShare(Band(B),Danger::Wild,L));
		}
	static_assert(RefuseShare(Band::High,Danger::Wild,false)==0.f && RefuseShare(Band::Steady,Danger::Rough,false)==0.f);
	static_assert(RefuseShare(Band::Steady,Danger::Wild,true)==0.f);
	// "Frequent": more days than not. "Sometimes": less than half.
	static_assert(RefuseShare(Band::Broken,Danger::Wild,false)>.5f && RefuseShare(Band::Low,Danger::Wild,false)<.5f);

	// The roll is even, and what somebody does in the wild follows from what they do near by.
	int No=0, NoRough=0;
	for (int Name=1; Name<=200; ++Name)
		for (int Day=1; Day<=50; ++Day)
		{
			const bool bWild=Refuses(std::uint32_t(Name)*2654435761u,Day,35.f,Danger::Wild,false);
			const bool bRough=Refuses(std::uint32_t(Name)*2654435761u,Day,35.f,Danger::Rough,false);
			assert(!bRough || bWild);
			No+=bWild;
			NoRough+=bRough;
			const float R=Roll(std::uint32_t(Name),Day,7);
			assert(R>=0.f && R<1.f);
		}
	assert(No>2700 && No<3300 && NoRough>800 && NoRough<1200);

	// The evening a warning points to is a full day off and never more than two.
	for (double Hour=0.; Hour<96.; Hour+=.25)
	{
		const double At=EveningAfter(Hour+NoticeHours);
		assert(At-Hour>=24. && At-Hour<48.+1e-9 && std::fmod(At,24.)==SlipAwayAt);
	}

	// Causes: the heaviest is named, each has its words and a remedy.
	static_assert(Heaviest(0)==NoCause && Heaviest(Hungry|NoBed)==Hungry && Heaviest(NoBed|Disorder)==NoBed);
	static_assert(Heaviest(Raids|Hungry)==Hungry && Heaviest(Raids|Hurt|Disorder)==Raids);
	for (int I=0; I<6; ++I)
		for (int J=0; J<I; ++J)
			assert(std::string_view(Words(std::uint8_t(1<<I)))!=Words(std::uint8_t(1<<J)) &&
				std::string_view(Remedy(std::uint8_t(1<<I)))!=Remedy(std::uint8_t(1<<J)));

	// A broken camp of eight, nobody does anything: one warning at a time,
	// a day before, never two in a night.
	{
		FMind Crew[8];
		double Warned[8]={}, LastGone=-100.;
		int Gone=0;
		for (double Now=30.; Now<30.+24.*20.; Now+=.1)
			for (int I=0; I<8; ++I)
			{
				bool bOther=false;
				for (int J=0; J<8; ++J) bOther|=J!=I && Crew[J].LeaveAt>0.;
				switch (Look(Crew[I],12.f,Hungry,Now,bOther,true))
				{
				case Turn::Warns: Warned[I]=Now; assert(!bOther); break;
				case Turn::Leaves:
					assert(Now-Warned[I]>=NoticeHours-1e-6 && Now-LastGone>=24.-.2);
					LastGone=Now;
					++Gone;
					break;
				default: break;
				}
			}
		assert(Gone==8);
	}
	// Waking after a long sleep still loses only the one who had given notice.
	{
		FMind A, B;
		assert(Look(A,10.f,0,30.,false,true)==Turn::Warns && Look(B,10.f,0,30.,true,true)==Turn::None);
		assert(Look(A,10.f,0,200.,false,true)==Turn::Leaves && Look(B,10.f,0,200.,false,true)==Turn::Warns);
		assert(Look(A,90.f,0,201.,false,true)==Turn::None);      // gone is gone
	}
	// Cured: the named cause put right, or the mood back up. Then quiet for two days.
	{
		FMind M;
		assert(Look(M,10.f,Hungry|NoBed,30.,false,true)==Turn::Warns && M.Named==Hungry);
		assert(Look(M,10.f,Hungry|NoBed,40.,false,true)==Turn::None);
		assert(Look(M,10.f,NoBed,41.,false,true)==Turn::Settles && M.LeaveAt==0.);
		assert(Look(M,10.f,NoBed,88.,false,true)==Turn::None && Look(M,10.f,NoBed,90.,false,true)==Turn::Warns && M.Named==NoBed);
		assert(Look(M,24.f,NoBed,91.,false,true)==Turn::None && Look(M,25.f,NoBed,92.,false,true)==Turn::Settles);
	}
	// Nobody walks out in the middle of a fight or from a trip: another evening.
	{
		FMind M;
		Look(M,10.f,0,30.,false,true);
		const double At=M.LeaveAt;
		assert(Look(M,10.f,0,At,false,false)==Turn::None && M.LeaveAt==At+24.);
	}
	// Talking: trust helps, trouble weighs, nothing is certain.
	static_assert(StayShare(100,0,true)==.95f && StayShare(0,31,false)==.1f && StayShare(80,Hungry,false)>StayShare(20,Hungry,false));
	static_assert(StayShare(50,Hungry,false)>.5f && StayShare(50,Hungry|NoBed|Worn,false)<.5f);
	{
		FMind M;
		Look(M,10.f,0,30.,false,true);
		TalkedRound(M,40.);
		assert(M.LeaveAt==0. && Look(M,10.f,0,111.,false,true)==Turn::None && Look(M,10.f,0,112.5,false,true)==Turn::Warns);
	}
	// Running from raids: three in a row are too many. One raid counts once
	// however often somebody runs in it, and it wears off.
	{
		FRuns R;
		assert(Ran(R,10.) && !Ran(R,12.) && !Ran(R,15.9) && R.Count==1);
		assert(Ran(R,40.) && Ran(R,70.) && R.Count==RunsTooMany);
		Forget(R,100.);
		assert(R.Count==3);
		Forget(R,142.);
		Forget(R,142.);
		assert(R.Count==2);
		Stood(R);
		Stood(R);
		Stood(R);
		assert(R.Count==0);
		for (int I=0; I<20; ++I) Ran(R,200.+I*24.);
		assert(R.Count==RunsKept);                       // it never takes months to forget
		// One raid a week is something people can live with, one every other day is not.
		FRuns Seldom, Often;
		int Worst=0;
		for (double Now=0.; Now<24.*60.; Now+=1.)
		{
			if (std::fmod(Now,168.)==20.) Ran(Seldom,Now);
			if (std::fmod(Now,48.)==20.) Ran(Often,Now);
			Forget(Seldom,Now);
			Forget(Often,Now);
			Worst=std::max(Worst,Seldom.Count);
		}
		assert(Worst<RunsTooMany && Often.Count>=RunsTooMany);
	}
	std::puts("morale rules ok");
}
