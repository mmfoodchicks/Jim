#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

// How fast somebody walks, agreed between two machines, engine-free
// (Tools/Tests/pace_rules.cpp).
//
// A guest's machine moves its own body at once and the host moves the same body
// a moment later. Both have to use the same speed, or the guest is pulled back.
// But what sets the speed (load, wounds, a net round the legs) reaches the two
// at different times. So the guest says which pace it uses, in step with its
// moves, and the host moves it at that pace. The host only overrules a pace it
// would not allow itself and that has not been put right within Grace, and says
// so, so that both slow down together. Numbers are ours.
namespace QRPace
{
	constexpr double Grace = 1.0;     // seconds; a slow connection needs about a third of this
	constexpr double Hold  = 1.5;     // the guest keeps to the host's word this long
	constexpr float  Slack = 0.02f;

	// The pace travels as a whole number, and both sides use what it says.
	constexpr float Steps = 200.0f;
	inline std::uint8_t Pack(float Share) { return std::uint8_t(std::lround(std::clamp(Share, 0.0f, 1.25f) * Steps)); }
	inline float Unpack(std::uint8_t Step) { return float(Step) / Steps; }

	struct FPace
	{
		bool bRuns = false;
		std::uint8_t Share = std::uint8_t(Steps);   // of the full speed
		bool operator==(const FPace& O) const { return bRuns == O.bRuns && Share == O.Share; }
	};

	// The host's side, one per guest.
	class FJudge
	{
	public:
		void Hear(const FPace& Said) { Claim = Said; bHeard = true; }

		// Own = what the host would let them do; Own.bRuns = they may run.
		// bTell = tell the guest.
		FPace Settle(const FPace& Own, double Now, bool& bTell)
		{
			bTell = false;
			if (!bHeard) return {false, Own.Share};
			const bool bOver = (Claim.bRuns && !Own.bRuns) || Unpack(Claim.Share) > Unpack(Own.Share) + Slack;
			if (!bOver) { Since = -1.0; return Claim; }
			if (Since < 0.0) Since = Now;
			if (Now - Since < Grace) return Claim;
			// Said again now and then, as long as it is not put right.
			bTell = Told < Since || Now - Told >= Grace;
			if (bTell) Told = Now;
			return {Claim.bRuns && Own.bRuns, std::min(Claim.Share, Own.Share)};
		}

	private:
		FPace Claim;
		bool bHeard = false;
		double Since = -1.0, Told = -1.0;
	};

	// The guest's side.
	class FWalker
	{
	public:
		void Overruled(const FPace& By, double Now) { Limit = By; Until = Now + Hold; }

		// What to walk at now, and whether the host has to hear about it.
		FPace Settle(FPace Own, double Now, bool& bSay)
		{
			if (Now < Until)
			{
				Own.bRuns = Own.bRuns && Limit.bRuns;
				Own.Share = std::min(Own.Share, Limit.Share);
			}
			bSay = !bSaid || !(Own == Last);
			bSaid = true;
			Last = Own;
			return Own;
		}
		bool MayRun(double Now) const { return Now >= Until || Limit.bRuns; }

	private:
		FPace Limit, Last;
		double Until = -1.0;
		bool bSaid = false;
	};
}
