#pragma once

namespace QRFirstSteps
{
	enum class Step { Sticks, Stones, Sparkstone, Fiber, Cordage, Pick, Axe, Wood, Done };
	struct Supplies
	{
		int Sticks=0, Stones=0, Fiber=0, Rope=0;
		bool Knapping=false, Cordage=false, PickMade=false, HasAxe=false, WoodCollected=false;
	};
	struct Cost { int Sticks, Stones, Fiber, Rope; };

	// Ingredient rows use the pack right now. The finished pick and first
	// log are milestones, so spending or dropping them never resets a run.
	inline constexpr Step Next(const Supplies& S, const Cost& Need)
	{
		if (S.PickMade && S.WoodCollected) return Step::Done;
		if (S.PickMade && S.HasAxe) return Step::Wood;
		if (S.Sticks<Need.Sticks) return Step::Sticks;
		if (S.Stones<Need.Stones) return Step::Stones;
		if (!S.Knapping) return Step::Sparkstone;
		if (S.Fiber<Need.Fiber && (!S.Cordage || S.Rope<Need.Rope)) return Step::Fiber;
		if (S.Rope<Need.Rope) return Step::Cordage;
		return S.PickMade ? Step::Axe : Step::Pick;
	}
}
