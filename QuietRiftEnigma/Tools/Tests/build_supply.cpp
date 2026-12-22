#include "../../Source/QuietRiftEnigma/Private/QRBuildSupplyRules.h"
#include <cstdio>

using namespace QRBuildSupply;

int main()
{
	// A four-log foundation with one log carried: the pack pays first,
	// the nearest depot next, the far depot only for what is left.
	constexpr int Depots[]={2,5};
	constexpr Split Logs=Plan(4,1,Depots,2);
	static_assert(Logs.Paid() && Logs.FromPack==1 && Logs.FromDepot[0]==2 && Logs.FromDepot[1]==1);
	static_assert(Logs.FromDepots()==3);

	// Enough in the pack: depots are untouched.
	constexpr Split Carried=Plan(4,6,Depots,2);
	static_assert(Carried.Paid() && Carried.FromPack==4 && Carried.FromDepots()==0);

	// Short: reports how many are missing; the caller takes nothing.
	constexpr int Thin[]={1};
	constexpr Split Missing=Plan(4,1,Thin,1);
	static_assert(!Missing.Paid() && Missing.Short==2);

	// No depots, nothing needed, and bad counts.
	static_assert(Plan(3,3,nullptr,0).Paid() && !Plan(3,2,nullptr,0).Paid());
	static_assert(Plan(0,0,nullptr,0).Paid() && Plan(-2,0,nullptr,0).Paid());
	constexpr int Odd[]={-4,3};
	static_assert(Plan(3,-1,Odd,2).Paid() && Plan(3,-1,Odd,2).FromDepot[0]==0 && Plan(3,-1,Odd,2).FromDepot[1]==3);

	// More depots than the plan tracks: the extra ones are not drawn on.
	constexpr int Many[]={1,1,1,1,1,1,1,1,1,1};
	static_assert(Plan(10,0,Many,10).Short==2 && Plan(8,0,Many,10).Paid());

	static_assert(DepotServes(0,2500) && DepotServes(2500,2500) && !DepotServes(2501,2500) && !DepotServes(-1,2500));
	static_assert(EyeTrusted(0) && EyeTrusted(300) && !EyeTrusted(301));
	static_assert(Shown(1,3)==4 && Shown(-1,3)==3 && Shown(0,0)==0);
	std::puts("build_supply ok");
	return 0;
}
