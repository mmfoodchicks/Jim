#pragma once
#include <algorithm>

// What weighs on somebody: a head of department after a death, a lost raid or
// too many requests nobody answered, and anybody who lost a friend. Every one of
// them has a cause, an effect and a way out a player can take at once; left
// alone it passes by itself. No engine types: Tools/Tests/strain_rules.cpp.
//
// Names, causes and ways out are the design's (DT_LeaderConditions.csv); its
// numbers are kept where the game has the thing they change, the hours are ours.
// "Authority Gap" is the line "Inexperienced" a new head has had all along, and
// "Ideological Friction" is what people believe in (QRCreedRules.h).
namespace QRStrain
{
	enum class EKind : unsigned char { None, Shaken, Hesitant, Overprotective, Overwhelmed, TunnelVision, Panic, Burnout, Vengeful, Grief, Count };
	// What helps. Bits, because most of them have more than one way out.
	enum EHelp : unsigned
	{
		Answered=1u,      // a request of theirs was met
		RaidBeaten=2u,
		DrillDone=4u,     // a drill that went well
		Service=8u,       // held at the memorial
		Rested=16u,
		Flowing=32u,      // nothing stops their team any more
		Healed=64u        // their own wounds
	};

	struct FRow
	{
		const char* Name;
		const char* Does;         // for the head's card
		const char* Helps;
		unsigned Cures;
		float Hours;              // until it passes by itself
		float Pace=1.f;           // of the whole team; of nobody but them when they lead none
		float Travel=1.f;
		float Reach=1.f;          // how far from the camp the team looks for work
		bool bStays=false;        // no hunting and scouting trips
		float Nerve=0.f;          // points of courage of the team when raiders come
		float Mood=0.f;           // points of their own
	};
	inline constexpr FRow Rows[]={
		{"","","",0u,0.f},
		{"Shaken","the team works 10% slower","an answered request or a beaten raid",Answered|RaidBeaten|Service,24.f,.90f},
		{"Hesitant","the team works 8% slower and scares easily","getting well again",Healed,36.f,.92f,1.f,1.f,false,-6.f},
		{"Overprotective","sends nobody far from the camp","a service, or a good drill",Service|DrillDone|RaidBeaten,48.f,1.f,1.f,.75f,true},
		{"Overwhelmed","the team works 10% slower","answering one of the requests",Answered,24.f,.90f},
		{"Tunnel vision","the team walks 15% slower","clearing what stops the work",Flowing|Answered,36.f,1.f,.85f},
		{"Panicky","the team runs early when raiders come","a good drill or a beaten raid",DrillDone|RaidBeaten|Service,36.f,1.f,1.f,1.f,false,-12.f},
		{"Burnt out","the team works 12% slower","a night off in a bed",Rested,48.f,.88f},
		{"Vengeful","the team fights on, and works 6% slower","a beaten raid or a service",RaidBeaten|Service,48.f,.94f,1.f,1.f,false,8.f},
		{"Grieving","works 12% slower and is low","a service at the memorial",Service,72.f,.88f,1.f,1.f,false,-4.f,-8.f}
	};
	static_assert(sizeof(Rows)/sizeof(Rows[0])==size_t(EKind::Count));
	constexpr const FRow& Of(unsigned char Kind) { return Rows[Kind<static_cast<unsigned char>(EKind::Count) ? Kind : 1]; }
	constexpr const FRow& Of(EKind Kind) { return Of(static_cast<unsigned char>(Kind)); }
	constexpr bool Helps(EKind Kind,unsigned With) { return (Of(Kind).Cures&With)!=0u; }

	// Hours it lasts for somebody with so much aptitude (0..10). Whoever came
	// through one with help gets over the next in two thirds of the time.
	constexpr float Hours(EKind Kind,float Aptitude,bool bProven)
	{
		return Of(Kind).Hours*std::max(.5f,.9f-.05f*Aptitude)*(bProven ? .67f : 1.f);
	}
	// A new worry takes the place of one that is nearly over, never of a heavier one.
	constexpr bool Replaces(float NewHours,float HoursLeft) { return NewHours>HoursLeft; }

	// Chance that a death in the department stays with its head.
	constexpr float Chance(float Composure,float Aptitude) { return std::clamp(.55f-.03f*Composure-.02f*Aptitude,.05f,.55f); }
	constexpr EKind AfterDeath(bool bByRaiders,float Composure)
	{
		return Composure<4.5f ? EKind::Grief : bByRaiders ? EKind::Vengeful : EKind::Overprotective;
	}
	constexpr int Mourners=2;            // of the others, when somebody dies
	constexpr float BlockedHours=14.f;   // of one and the same thing missing, until a head sees nothing else
	constexpr float HurtBelow=.45f, WellAbove=.85f;
	constexpr float RestedBelow=15.f;    // tiredness
	constexpr float PerUnanswered=.15f;  // the most that requests given up on take from a team

	// ── The service ─────────────────────────────────────────────
	constexpr double ServiceHours=.7;    // 35 real seconds
	constexpr double ServiceCm=6000.0;   // from so far they come
	constexpr double ThereCm=900.0;      // and stand this near
	// Morale of the whole camp, once for the dead it was held for.
	constexpr float ServiceMorale(int Came,int Crew) { return Crew<=0 ? 0.f : 2.f+4.f*float(std::min(Came,Crew))/float(Crew); }
}
