// g++ -std=c++17 -Wall -Wextra -Wshadow Tools/Tests/medic_rules.cpp -o /tmp/medic && /tmp/medic
#include "../../Source/QuietRiftEnigma/Private/QRMedicRules.h"
#include <cassert>
#include <cstdio>
#include <fstream>
#include <set>
#include <string>
using namespace QRMedic;

int main()
{
	std::ifstream In("Content/QuietRift/Data/DT_ItemStats.csv");
	if (!In) In.open("../../Content/QuietRift/Data/DT_ItemStats.csv");
	assert(In && "run from QuietRiftEnigma or from Tools/Tests");
	std::set<std::string> Items;
	for (std::string Line; std::getline(In,Line);) Items.insert(Line.substr(0,Line.find(',')));

	// Every medicine named here is an item, and care alone always ends some day.
	for (int I=1; I<int(Ill::Count); ++I)
		for (const bool bSevere : {false,true})
		{
			const FTreat T=For(Ill(I),bSevere);
			assert(T.ByHand>0.f && T.ByHand<=24.f);
			for (const char* Id : {T.Best,T.Second}) if (Id) assert(Items.count(Id));
			assert(T.Best || !T.Second);
			// Slower without: a tick of treatment is a tenth of a game hour.
			if (T.Best) assert(T.ByHand>=.5f);
		}
	static_assert(std::string_view(For(Ill::Bleeding,true).Best)=="MED_SUTURE_KIT" && std::string_view(For(Ill::Bleeding,false).Best)=="MED_BANDAGE");
	static_assert(std::string_view(For(Ill::Fracture,false).Best)=="MED_SPLINT");
	static_assert(!For(Ill::Exhaustion,true).Best && !For(Ill::Marked,false).Best);
	static_assert(IsIllness(Ill::Parasites) && !IsIllness(Ill::Fracture));

	for (const float Share : {.1f,.5f,.9f})
		if (const char* Id=ForHealth(Share)) assert(Items.count(Id) && HealthFrom(Id)>0.f);
	static_assert(!ForHealth(.7f) && Mends(8.f,false)<Mends(8.f,true));

	// The one who bleeds goes before the one who is only worse off.
	static_assert(Urgency(.9f,true,true)>Urgency(.2f,false,true) && Urgency(.2f,false,false)>Urgency(.6f,false,true));
	static_assert(Urgency(1.f,false,true)>0.f);

	for (const char* Id : Along) assert(Items.count(Id) && IsDressing(Id));
	static_assert(!IsDressing("MED_SPLINT") && WoundLeft(20.f,true)==10.f && WoundLeft(20.f,false)==20.f);
	std::puts("medic rules: ok");
}
