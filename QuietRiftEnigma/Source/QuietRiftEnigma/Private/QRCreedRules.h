#pragma once
#include "QRTraitRules.h"
#include <algorithm>
#include <cmath>

// What people believe in, and what the camp has become known for. A camp has a
// number from -1 to 1 on each of the design's eight axes (the leader's
// CampPolicyVector, order of QRQuest::Axis), moved by what the players do.
// Everybody of the crew cares about two of them and cannot stand a third, drawn
// from the name, so a colony of an old save has its opinions as well.
// No engine types: Tools/Tests/creed_rules.cpp.
//
// The axes are the design's, the numbers ours. A camp that never takes a side
// is where it always was: nobody minds, nobody cheers.
namespace QRCreed
{
	enum EAxis { Compassion, Security, Science, Autonomy, Infrastructure, Isolation, Extraction, Remnant, Axes };

	// What a camp is known for, on one side and the other.
	struct FWords { const char* For; const char* Against; };
	inline constexpr FWords Known[]={
		{"taking people in","looking after your own first"},
		{"a strong guard","an open door"},
		{"working out how things function","leaving things alone"},
		{"everybody deciding for themselves","one person giving the orders"},
		{"building for years","living day by day"},
		{"keeping to yourselves","dealing with other camps"},
		{"taking what the land has","sparing the land"},
		{"using Remnant machines","staying away from Remnant machines"}
	};
	static_assert(sizeof(Known)/sizeof(Known[0])==size_t(Axes));
	constexpr const char* Words(int Axis,float Side)
	{
		return Axis<0 || Axis>=Axes ? "" : Side<0.f ? Known[Axis].Against : Known[Axis].For;
	}

	// ── A person ────────────────────────────────────────────────
	struct FHeart { int First, Second, Not; };
	constexpr FHeart HeartOf(unsigned Name)
	{
		// Some things most people want, and some few do.
		constexpr int Likes[16]={Compassion,Compassion,Compassion,Security,Security,Security,Science,Science,Autonomy,Autonomy,
			Infrastructure,Infrastructure,Infrastructure,Isolation,Extraction,Remnant};
		constexpr int Loathes[16]={Compassion,Security,Science,Autonomy,Isolation,Isolation,Isolation,Isolation,
			Extraction,Extraction,Extraction,Extraction,Remnant,Remnant,Remnant,Remnant};
		FHeart Out{Likes[QRTrait::Mix(Name,31)%16u],0,0};
		for (unsigned Salt=32;; ++Salt) if ((Out.Second=Likes[QRTrait::Mix(Name,Salt)%16u])!=Out.First) break;
		for (unsigned Salt=64;; ++Salt)
			if ((Out.Not=Loathes[QRTrait::Mix(Name,Salt)%16u])!=Out.First && Out.Not!=Out.Second) break;
		return Out;
	}
	// How well a camp suits them, -1..1. Half the way on something they care
	// about is as good as it gets.
	constexpr float Fit(const FHeart& Of,const float (&Camp)[Axes])
	{
		return std::clamp(2.f*Camp[Of.First]+1.4f*Camp[Of.Second]-1.8f*Camp[Of.Not],-1.f,1.f);
	}
	// What they mind most about a camp, and which way: bMore = the camp does too
	// little of what they care about, else too much of what they can't stand.
	struct FQuarrel { int Axis=-1; bool bMore=false; };
	constexpr FQuarrel QuarrelOf(const FHeart& Of,const float (&Camp)[Axes])
	{
		const float By[3]={2.f*Camp[Of.First],1.4f*Camp[Of.Second],-1.8f*Camp[Of.Not]};
		const int Worst=By[0]<=By[1] ? (By[0]<=By[2] ? 0 : 2) : (By[1]<=By[2] ? 1 : 2);
		return By[Worst]>=0.f ? FQuarrel{} : FQuarrel{Worst==0 ? Of.First : Worst==1 ? Of.Second : Of.Not,Worst!=2};
	}
	// How much one deed means to them: the same weights, for one axis.
	constexpr float Cares(const FHeart& Of,int Axis)
	{
		return Axis==Of.First ? 2.f : Axis==Of.Second ? 1.4f : Axis==Of.Not ? -1.8f : 0.f;
	}

	constexpr float Mood(float Fit) { return Fit>=0.f ? 8.f*Fit : 10.f*Fit; }
	constexpr float AtHome=.35f, Against=-.5f;     // says so; and a reason to leave
	constexpr float Stays(float Fit) { return .15f*Fit; }

	// ── The camp ────────────────────────────────────────────────
	// People forget: a deed counts half after a month and a half.
	constexpr float KeptPerDay=.985f;
	constexpr float NamedFrom=.1f;                 // below that nobody would call it a habit
	constexpr float NoticedFrom=.09f;              // a change this big at once is talked about
	constexpr float DeedMorale=2.f;                // for those who care, once

	struct FMove { int Axis; float Points; };      // in steps of QRQuest::CompassStep
	enum class EDeed { TookIn, SentAway, KilledGuest, Traded, RaidBeaten, DroveOut, Claimed, Burned, Researched, WallDone, Count };
	struct FDeed { FMove First, Second; };
	inline constexpr FDeed Deeds[]={
		{{Compassion,2.f},{Isolation,-1.f}},
		{{Compassion,-2.f},{Isolation,1.f}},
		{{Compassion,-4.f},{Security,0.f}},
		{{Isolation,-.5f},{Autonomy,0.f}},
		{{Security,1.f},{Autonomy,0.f}},
		{{Security,1.f},{Autonomy,1.f}},
		{{Remnant,2.f},{Extraction,1.f}},
		{{Remnant,-2.f},{Science,-1.f}},
		{{Science,.5f},{Infrastructure,0.f}},
		{{Infrastructure,.15f},{Security,0.f}}
	};
	static_assert(sizeof(Deeds)/sizeof(Deeds[0])==size_t(EDeed::Count));

	// The one or two things a camp is known for most; -1 = nothing yet.
	struct FNames { int First=-1, Second=-1; };
	constexpr FNames KnownFor(const float (&Camp)[Axes])
	{
		FNames Out;
		const auto Size=[&Camp](int I) { return Camp[I]<0.f ? -Camp[I] : Camp[I]; };
		for (int I=0; I<Axes; ++I)
		{
			if (Size(I)<NamedFrom) continue;
			if (Out.First<0 || Size(I)>Size(Out.First)) { Out.Second=Out.First; Out.First=I; }
			else if (Out.Second<0 || Size(I)>Size(Out.Second)) Out.Second=I;
		}
		return Out;
	}

	// Of several who could come, the one the camp suits best. Those who would
	// hate it there have heard of it as well, and stay away.
	template <typename TNames> int WhoComes(const TNames& Names,int Many,const float (&Camp)[Axes])
	{
		int Best=0;
		for (int I=1; I<Many; ++I) if (Fit(HeartOf(Names[I]),Camp)>Fit(HeartOf(Names[Best]),Camp)+.05f) Best=I;
		return Best;
	}
	constexpr int Candidates=3;
}
