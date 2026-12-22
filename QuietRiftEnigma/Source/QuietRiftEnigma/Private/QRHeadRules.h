#pragma once
#include <algorithm>

// Engine-free: what a head of department does between two requests. Somebody
// who stands idle is given work that is short, one person at a time. Whoever a
// player has placed is left alone. The design asks that nobody stands idle and
// that the camp hears why; the numbers are ours.
// Tested by Tools/Tests/head_rules.cpp.
namespace QRHead
{
	inline constexpr float IdleHours=1.5f;      // stood about this long, in working hours
	inline constexpr float StayHours=12.f;      // a head leaves them at it for this long
	inline constexpr float PauseHours=2.f;      // between two moves, for the whole camp
	inline constexpr float LookHours=.2f;       // between two looks at the camp
	inline constexpr float BarrenHours=24.f;    // nobody is sent where somebody just stood idle
	inline constexpr float Urgent=2.f;          // need that calls people back to their own trade at once
	inline constexpr float WorthMoving=1.f;

	// Hours stood idle. A moment's work between two pauses does not wipe it out.
	constexpr float Idle(float Before,float Hours,bool bIdle)
	{
		return bIdle ? Before+Hours : std::max(0.f,Before-2.f*Hours);
	}

	// Need of a job, 0 = nothing to do there, 3 = badly short.
	// Stock comes as the shortage of QRDepotRules.h, 1 = as it should be. Down to
	// two thirds or so the people who bring it anyway will do.
	inline constexpr float ShortFrom=1.4f;
	constexpr float Stock(float Deficit) { return Deficit<ShortFrom ? 0.f : Deficit; }
	// The rest is counted: benches, beds, walls, wounds.
	constexpr float Waiting(int Things,float Step) { return Things<1 ? 0.f : std::min(3.f,1.25f+Step*float(Things-1)); }

	// Gatherers and miners bring no more than this on their own
	// (UQRHaulerComponent::PlanRoute): logs, fiber, stone, scrap.
	inline constexpr int Logs=16, Fiber=24, Stone=16, Scrap=8;

	// What one more pair of hands is worth there. Hands already at it share the
	// need, so three go to a job that is badly short and one to a job that is a
	// little short. People do better in their own trade.
	constexpr float Worth(float Need,int Hands,bool bOwnTrade)
	{
		return Need*(bOwnTrade ? 1.25f : 1.f)/float(1+std::max(0,Hands));
	}

	// A head speaks for their own people and for those who have no head.
	constexpr bool MaySend(bool bOwnPeople,bool bHasHead) { return bOwnPeople || !bHasHead; }

	// Somebody a head has placed goes home to their own trade when it needs them.
	constexpr bool GoesHome(float NeedAtHome,int HandsAtHome,double HoursAway)
	{
		return Worth(NeedAtHome,HandsAtHome,true)>=WorthMoving && (HoursAway>=StayHours || NeedAtHome>=Urgent);
	}
}
