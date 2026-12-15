#pragma once
#include <algorithm>
#include <cmath>

namespace QRTeam
{
	constexpr float Worker(bool Match, bool Adjacent)
	{
		return Match ? 1.15f : 1.f/(Adjacent ? 1.15f : 1.35f);
	}

	// An out-of-specialty supervisor cannot turn a penalty into a bonus by stacking auras.
	constexpr float Command(bool Match, bool Veteran, float Baseline, float Doctrine)
	{
		return Match ? Baseline*(1.f+Doctrine) : std::min(.95f,Baseline*(Veteran ? .80f : .60f));
	}

	constexpr float Experience(float Seconds, int Workers, bool Leading)
	{
		return Leading && Workers>0 ? std::clamp(Seconds,0.f,2.f)*Workers*.0025f : 0.f;
	}

	inline int Tier(int Level, int Roll)
	{
		constexpr int Odds[5][5]={{70,25,5,0,0},{55,30,13,2,0},{40,32,20,7,1},
			{25,30,25,15,5},{15,25,30,20,10}};
		for (int I=0; I<5; ++I)
		{
			Roll-=Odds[std::clamp(Level,1,5)-1][I];
			if (Roll<0) return I+1;
		}
		return 5;
	}

	inline float Magnitude(int Band, bool Carry, float Quality, float A, float B)
	{
		constexpr int Speed[] = {4,7,10,14,18,24};
		constexpr int Trip[] = {5,8,12,16,20,25};
		const auto* Range=Carry ? Trip : Speed;
		const int I=std::clamp(Band,1,5)-1;
		const float Roll=std::clamp((A+B)*.5f+.12f*(Quality-.5f),0.f,1.f);
		return (Range[I]+(Range[I+1]-Range[I])*Roll)*.01f;
	}

	struct Cost { int Days, Tokens, Food, Meds, Parts; };
	constexpr Cost Trial(int TierTarget, int Population, int Previous)
	{
		const int T=std::clamp(TierTarget,1,5);
		return {3+2*T+Previous,2+2*T+Previous,40+15*Population,6+2*T,15+10*T};
	}

	// Field morale is an overlay, never a permanent mutation of the underlying morale.
	struct Modifiers { float Pace=1, Technique=1, Travel=1, Morale=0; };
	constexpr Modifiers Effects(bool AtOffice, bool InField, bool Match, bool Veteran,
		float Base, float Doctrine, float Technique, float Logistics, bool Shaken, int Variants=0)
	{
		if (InField) return {1,1,1,12};
		if (!AtOffice) return {};
		const float CommandPace=Command(Match,Veteran,Base,(Variants&1) ? 0.f : Doctrine);
		Modifiers M{CommandPace*(Shaken ? .9f : 1.f),1,1,0};
		if (!Match) return M;
		if (Variants&1) M.Morale=Doctrine*50.f;
		if (Variants&2) M.Pace*=1.f+Technique;
		else M.Technique+=Technique;
		if (Variants&4) M.Technique+=Logistics;
		else M.Travel+=Logistics;
		return M;
	}
}
