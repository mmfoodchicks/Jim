#pragma once

// Engine-free rules for paying a build cost and for a co-op guest's
// placement request. Tested by Tools/Tests/build_supply.cpp.
//
// One reach rule for the colony stockpile: a depot serves a site (a build
// ghost, a crafting bench) that lies inside the depot's own pull radius.
// The builder's pack pays first, then depots, nearest first.
namespace QRBuildSupply
{
	constexpr int MaxDepots=8;

	// A guest's ghost is solved again on the host from the guest's eye and
	// aim. The eye a client sends may differ from the host's copy of that
	// pawn by lag, not by more than this.
	constexpr double EyeSlackCm=300.;

	constexpr bool DepotServes(double DistCm, double PullRadiusCm)
	{
		return DistCm>=0. && DistCm<=PullRadiusCm;
	}

	constexpr bool EyeTrusted(double DistFromPawnEyeCm)
	{
		return DistFromPawnEyeCm>=0. && DistFromPawnEyeCm<=EyeSlackCm;
	}

	struct Split
	{
		int FromPack=0;
		int FromDepot[MaxDepots]{};
		int Short=0;                // > 0: cannot pay, take nothing

		constexpr int FromDepots() const
		{
			int Sum=0;
			for (int Value : FromDepot) Sum+=Value;
			return Sum;
		}
		constexpr bool Paid() const { return Short==0; }
	};

	// How Need units are drawn: Pack first, then Depots[0..Count) in the
	// order given (the caller sorts nearest first). Negative stock counts
	// as none. Depots past MaxDepots are ignored.
	constexpr Split Plan(int Need, int Pack, const int* Depots, int Count)
	{
		Split Out;
		int Left=Need>0 ? Need : 0;
		const int Held=Pack>0 ? Pack : 0;
		Out.FromPack=Held<Left ? Held : Left;
		Left-=Out.FromPack;
		for (int I=0; I<Count && I<MaxDepots && Left>0; ++I)
		{
			const int Stock=Depots[I]>0 ? Depots[I] : 0;
			Out.FromDepot[I]=Stock<Left ? Stock : Left;
			Left-=Out.FromDepot[I];
		}
		Out.Short=Left;
		return Out;
	}

	// What the cost line shows for one material.
	constexpr int Shown(int Pack, int Depots)
	{
		return (Pack>0 ? Pack : 0)+(Depots>0 ? Depots : 0);
	}
}
