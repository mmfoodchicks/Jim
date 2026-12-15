#pragma once

namespace QRCarrion
{
	// Normalized to the default eight game hours (20-minute days). A one-portion drop survives until rot.
	constexpr int Rot = 240;
	constexpr int Gone = 400;
	inline constexpr int AgeAt(double elapsed,double lifetime)
	{
		if (elapsed<=0.) return 0;
		if (elapsed>=lifetime) return Gone;
		return int(Gone*elapsed/lifetime);
	}
	constexpr int Cluster = 3;
	constexpr double Nearby = 4500.;
	inline constexpr int Stage(int age)
	{
		return age<60 ? 0 : age<120 ? 1 : age<180 ? 2 : age<Rot ? 3 : 4;
	}

	// Apply only the change in the natural yield. Do not replenish meat
	// removed by a player or eaten by an animal between decay checks.
	inline constexpr int Yield(int initial,int age)
	{
		return (initial*(4-Stage(age))+3)/4;
	}

	inline constexpr int Remaining(int initial,int current,int previous,int age)
	{
		const int loss = Yield(initial,previous)-Yield(initial,age);
		return loss<=0 ? current : current>loss ? current-loss : 0;
	}

	inline constexpr int ScentRange(bool predator,int bodies,int age)
	{
		if (age>=Rot || age<(predator ? 35 : 10)) return 0;
		return predator ? (bodies>=Cluster ? 11000 : 4200) : (bodies>=Cluster ? 8500 : 5500);
	}
}
