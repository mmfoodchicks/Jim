// g++ -std=c++20 -Wall -Wextra -Wshadow Tools/Tests/strain_rules.cpp -o /tmp/strain && /tmp/strain
#include <cstddef>
#include "../../Source/QuietRiftEnigma/Private/QRStrainRules.h"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <set>
#include <string>
using namespace QRStrain;

int main()
{
	std::set<std::string> Names;
	for (int K=1; K<int(EKind::Count); ++K)
	{
		const FRow& Row=Of(EKind(K));
		assert(*Row.Name && *Row.Does && *Row.Helps && Row.Cures!=0u && Names.insert(Row.Name).second);
		// One of them never costs a camp more than an eighth of a team, or lasts longer than three days.
		assert(Row.Pace>=.875f && Row.Pace<=1.f && Row.Travel>=.8f && Row.Reach>=.7f && Row.Hours>=24.f && Row.Hours<=72.f);
		// And every one of them does something.
		assert(Row.Pace<1.f || Row.Travel<1.f || Row.Reach<1.f || Row.bStays || Row.Nerve<0.f);
		for (const char* Text : {Row.Name,Row.Does,Row.Helps}) assert(!std::strstr(Text,"\u2014") && std::strlen(Text)<56);
		assert(Hours(EKind(K),5.f,true)<Hours(EKind(K),5.f,false) && Hours(EKind(K),10.f,false)<Hours(EKind(K),0.f,false));
	}
	// What no save can hold is read as the plain kind.
	static_assert(&Of((unsigned char)99)==&Rows[1] && !Helps(EKind::None,~0u));
	static_assert(Helps(EKind::Grief,Service) && Helps(EKind::Overwhelmed,Answered) && Helps(EKind::Burnout,Rested) &&
		Helps(EKind::Hesitant,Healed) && Helps(EKind::TunnelVision,Flowing) && Helps(EKind::Panic,DrillDone) && !Helps(EKind::Grief,Answered));
	static_assert(Replaces(20.f,3.f) && !Replaces(20.f,40.f));
	static_assert(Chance(0,0)==.55f && Chance(10,10)<.06f);
	static_assert(AfterDeath(true,3)==EKind::Grief && AfterDeath(true,8)==EKind::Vengeful && AfterDeath(false,8)==EKind::Overprotective);
	static_assert(ServiceMorale(0,8)==2.f && ServiceMorale(8,8)==6.f && ServiceMorale(20,8)==6.f && ServiceMorale(3,0)==0.f);
	std::puts("strain_rules: ok");
}
