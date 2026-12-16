#pragma once
#include <algorithm>

namespace QRWork
{
	inline float Score(float Base,float Bias,int Target,int Stock,float DistanceCm)
	{
		const float Deficit=std::clamp(float(Target)/std::max(Stock,1),.5f,3.f);
		return Base*Bias*Deficit/(1.f+std::max(0.f,DistanceCm)/3000.f);
	}

	constexpr int Level(int XP)
	{
		int L=0;
		while (L<10 && XP>=3*(L+1)*(L+1)) { XP-=3*(L+1)*(L+1); ++L; }
		return L;
	}
	constexpr float Rate(float Work,float Skill,int XP)
	{
		return std::clamp(Work*Skill*(1.f+.12f*Level(XP)),.2f,4.f);
	}
	constexpr float Escalation(float Severity,float Hours,float Awareness)
	{
		return Severity*std::max(Hours-6.f,0.f)*Awareness;
	}
	constexpr float Wear(float Age,float Hours,float Health)
	{
		const float Exposure=std::clamp(Age+Hours-48.f,0.f,std::max(0.f,Hours));
		return std::clamp(Health-Exposure/240.f,.5f,1.f);
	}
	constexpr float Progress(float Done,float Dt,float Speed)
	{
		return std::clamp(Done+std::clamp(Dt,0.f,.5f)*Speed/12.f,0.f,1.f);
	}
}

namespace QRWork
{
	// Reserve milestones measure actual depot contents. Repeatedly moving
	// the same stack out and back in cannot increase the peak.
	constexpr int Reserve(int Peak,int Current,bool Timber)
	{
		return std::clamp(std::max(Peak,Current),0,Timber ? 8 : 12);
	}
	constexpr bool Fulfilled(bool Timber,int Peak,int Walls)
	{
		return Timber ? Peak>=8 && Walls>=2 : Peak>=12;
	}
}
