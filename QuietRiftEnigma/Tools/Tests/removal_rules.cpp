#include "../../Source/QuietRiftEnigma/Private/QRRemovalRules.h"
#include <cstdio>
#include <initializer_list>

using namespace QRRemoval;

int main()
{
	constexpr State Empty{};
	static_assert(Blocker(Kind::None,Empty)!=nullptr);
	for (Kind K : {Kind::Depot,Kind::Bench,Kind::Plot,Kind::Rack,Kind::Board,Kind::Defence,Kind::Pen}) if (Blocker(K,Empty)) return 1;
	// Stock blocks a depot only: bench storage is set on the ground instead.
	constexpr State Stocked{.StoredUnits=3};
	static_assert(Blocker(Kind::Depot,Stocked) && !Blocker(Kind::Bench,Stocked) && !Blocker(Kind::Plot,Stocked));
	constexpr State Running{.bCrafting=true};
	constexpr State Waiting{.Queued=2};
	constexpr State Study{.bResearching=true};
	static_assert(Blocker(Kind::Bench,Running) && Blocker(Kind::Bench,Waiting) && Blocker(Kind::Bench,Study));
	static_assert(!Blocker(Kind::Depot,Running) && !Blocker(Kind::Rack,Running));
	constexpr State Out{.KitsOut=1};
	static_assert(Blocker(Kind::Rack,Out) && !Blocker(Kind::Depot,Out));
	constexpr State Sheltering{.PeopleIn=2};
	static_assert(Blocker(Kind::Defence,Sheltering) && !Blocker(Kind::Rack,Sheltering));
	static_assert(Refund(0)==0 && Refund(1)==0 && Refund(2)==1 && Refund(7)==3);
	std::puts("removal_rules ok");
	return 0;
}
