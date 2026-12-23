#pragma once

#include <algorithm>

// When the game may save by itself, engine-free (Tools/Tests/autosave_rules.cpp).
//
// Encyclopedia, "Save & Persistence": every 180 seconds, but at least 20 s after
// a fight, 10 s after a blow and 5 s after goods moved. A save that is due and
// must wait is never dropped. After one more interval it is written anyway and
// the calm ones before it keep their files (QRSaveShelf.h). Leaving the game always saves
// and does not ask here.
namespace QRAutosave
{
	constexpr double IntervalSeconds = 180.0;
	constexpr double AfterFight = 20.0;
	constexpr double AfterBlow  = 10.0;
	constexpr double AfterGoods = 5.0;
	// Ours: waiting this long is worth one line on the screen.
	constexpr double SayAfter = 60.0;

	// Seconds since each of these last happened to anybody; 0 = right now.
	struct FQuiet
	{
		double Fight = 1.0e9;   // a shot, an attacker on the way, a raid on the colony
		double Blow  = 1.0e9;
		double Goods = 1.0e9;
		// Something is half done this very moment (a hand in a pack).
		bool bMidMove = false;
	};

	inline bool IsCalm(const FQuiet& Q)
	{
		return Q.Fight >= AfterFight && Q.Blow >= AfterBlow && Q.Goods >= AfterGoods && !Q.bMidMove;
	}

	enum class EStep { Nothing, SayItWaits, Save, SaveInDanger };

	class FKeeper
	{
	public:
		// Any save counts: the next one is due an interval later.
		void Saved(double Now) { Due = Now + Length; bSaid = false; }
		void TryAgain(double Now, double In) { Due = Now + In; }
		void Start(double Now, double Interval) { Length = std::max(Interval, 1.0); Saved(Now); }
		bool IsDue(double Now) const { return Now >= Due; }
		double Waited(double Now) const { return std::max(0.0, Now - Due); }
		bool WasSaid() const { return bSaid; }

		EStep Step(double Now, const FQuiet& Q)
		{
			if (!IsDue(Now)) return EStep::Nothing;
			if (IsCalm(Q)) return EStep::Save;
			if (Waited(Now) >= Length && !Q.bMidMove) return EStep::SaveInDanger;
			if (!bSaid && Waited(Now) >= std::min(SayAfter, Length * 0.5))
			{
				bSaid = true;
				return EStep::SayItWaits;
			}
			return EStep::Nothing;
		}

	private:
		double Due = IntervalSeconds, Length = IntervalSeconds;
		bool bSaid = false;
	};
}
