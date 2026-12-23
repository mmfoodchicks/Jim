// g++ -std=c++17 -Wall -Wextra -Wshadow -ISource/QuietRiftEnigma/Public -ISource/QRItems/Public Tools/Tests/food_store.cpp -o /tmp/food_store && /tmp/food_store
// The numbers of the drying rack, the sealed crate and the cold store
// (QRFoodStoreRules.h), against the spoil hours of the real item table.
#include "QRFoodStoreRules.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>

using namespace QRStore;

static std::map<std::string,std::map<std::string,float>> Stats()
{
	std::ifstream In("Content/QuietRift/Data/DT_ItemStats.csv");
	if (!In.good()) In.open("../../Content/QuietRift/Data/DT_ItemStats.csv");   // from Tools/Tests
	assert(In.good() && "run from the project folder or Tools/Tests");
	const auto Cells=[](const std::string& Line)
	{
		std::vector<std::string> Out;
		std::stringstream S(Line);
		for (std::string Cell; std::getline(S,Cell,',');) Out.push_back(Cell);
		return Out;
	};
	std::string Line;
	std::getline(In,Line);
	const std::vector<std::string> Head=Cells(Line);
	std::map<std::string,std::map<std::string,float>> Out;
	while (std::getline(In,Line))
	{
		const std::vector<std::string> Row=Cells(Line);
		if (Row.empty() || Row[0].rfind("FOD_",0)!=0) continue;
		for (std::size_t I=1; I<Row.size() && I<Head.size(); ++I)
			if (!Row[I].empty()) Out[Row[0]][Head[I]]=float(std::atof(Row[I].c_str()));
	}
	return Out;
}

int main()
{
	auto Items=Stats();

	// The stores: known, different, and each better than the last.
	std::set<std::string_view> Ids;
	for (const FStore& S : Stores) { assert(Ids.insert(S.Id).second && Find(S.Id)==&S && S.Wide*S.High>0); }
	assert(!Find("BLD_STORAGE_DEPOT"));
	static_assert(CrateSpoil<.5f && ColdSpoil(FullColdHours)<CrateSpoil && RackSpoil(0.f)<.5f);
	// Seed in the vault outlives everything else, and there is room to start
	// every crop of the vault request again.
	static_assert(VaultSpoil<ColdSpoil(FullColdHours) && Find("PL_SEED_VAULT_T1")->Kind==EKind::Vault);
	assert(Items["FOD_POTATO_EARTH"]["SpoilHours"]/VaultSpoil>=24.f*100.f && Items["FOD_LATTICE_TUBER"]["SpoilHours"]/VaultSpoil>=24.f*60.f);
	assert(Items["FOD_POTATO_EARTH"]["MassKg"]*float(8*VaultStart)<=Find("PL_SEED_VAULT_T1")->MaxKg);

	// Every meat, mushroom and tuber dries; nothing else does.
	int Dries=0;
	for (const QRFood::FSource& S : QRFood::Sources)
	{
		const FDrying D=DryingOf(S.Food);
		const bool bShould=S.bCooks && (S.Body!=QRFood::EBody::Plant || S.Food.find("TUBER")!=std::string_view::npos || S.Food.find("POTATO")!=std::string_view::npos)
			&& S.Food!="FOD_HERDLING_MILK" && S.Food!="FOD_DRIFTER_EGG";
		if (D.Dried.empty()==bShould) std::printf("%s\n",std::string(S.Food).c_str());
		assert(!D.Dried.empty()==bShould);
		assert(TakesFood(EKind::Rack,S.Food)==bShould && TakesFood(EKind::Crate,S.Food) && TakesFood(EKind::Cold,S.Food));
		if (D.Dried.empty()) continue;
		++Dries;
		assert(QRFood::OriginOf(D.Dried)==QRFood::EOrigin::Dried && D.Hours>=8.f && D.Hours<=16.f);
		// One dried piece is one serving, so the poison of its raw food stays the same.
		assert(std::fabs(S.Servings*float(D.Count)/float(D.Makes)-1.f)<.01f);

		auto& Raw=Items[std::string(S.Food)];
		auto& Dry=Items[std::string(D.Dried)];
		assert(Raw["SpoilHours"]>0.f && Dry["SpoilHours"]>=3.f*Raw["SpoilHours"]);
		assert(Dry["MassKg"]*float(D.Makes)<Raw["MassKg"]*float(D.Count));
		// Dry weather, started in the evening: done long before it spoils. A
		// steady downpour without a roof: lost.
		const auto Hang=[&](float Wet, bool bFire)
		{
			float Done=0.f, Rot=0.f;
			for (int H=12; H<12+24*20 && Done<D.Hours; ++H)
			{
				Done+=DryRate((H%24)>=12,Wet,0.f,bFire);
				Rot+=RackSpoil(Wet)/Raw["SpoilHours"];
			}
			return Rot;
		};
		assert(Hang(0.f,false)<.45f && Hang(0.f,true)<Hang(0.f,false));
		if (S.Body==QRFood::EBody::Animal) assert(!QRCampFood::Usable(Hang(1.f,false)));
		assert(QRCampFood::Usable(Hang(.3f,true)));   // light rain and a fire: saved
	}
	assert(Dries==19);

	// What the porters hang up by themselves.
	static_assert(SpoilsAt==.75f);
	int Up=0;
	for (auto& [Id,Raw] : Items)
	{
		if (DryingOf(Id).Dried.empty() || Raw["SpoilHours"]<=0.f) continue;
		const float Rate=1.f/Raw["SpoilHours"];
		const int Set=DryingOf(Id).Count;
		assert(HangsUp(Id,.1f,Rate,1.f,0.f,12,50,5)==0);           // still fresh: the cook may want it
		assert(HangsUp(Id,.74f,Rate,1.f,0.f,12,50,5)==0);          // too late for a rack
		const int N=HangsUp(Id,.35f,Rate,1.f,0.f,13,50,5);
		assert(N%Set==0 && N<=HangAtOnce);
		Up+=N>0;
		if (!N) continue;
		assert(HangsUp(Id,.35f,Rate,1.f,1.f,12,50,5)==0);          // rain
		assert(HangsUp(Id,.35f,Rate,ColdSpoilRate,0.f,12,50,5)==0);   // the cold store keeps it
		assert(HangsUp(Id,.35f,Rate,CrateSpoil,0.f,12,50,5)>0);
		assert(HangsUp(Id,.35f,Rate,1.f,0.f,12,2,5)==0);           // the last meal stays down
		assert(HangsUp(Id,.35f,Rate,1.f,0.f,Set-1,50,5)==0);
	}
	assert(Up>=12);
	assert(HangsUp("FOD_MRE",.5f,.01f,1.f,0.f,12,50,5)==0);
	assert(!DryingOf("FOD_POTATO_EARTH").Dried.empty() && DryingOf("FOD_MRE").Dried.empty() && DryingOf("MAT_BRANCH").Dried.empty());
	assert(TakesFood(EKind::Rack,"FOD_JERKY_STRIP") && !TakesFood(EKind::Rack,"FOD_MRE") && !TakesFood(EKind::Rack,"FOD_REED_GRAIN"));

	// Weather and time of day.
	static_assert(DryRate(false,0.f,0.f,false)==1.f && DryRate(true,0.f,0.f,false)<1.f);
	static_assert(DryRate(false,1.f,0.f,false)<.15f && DryRate(false,1.f,0.f,true)>.5f);
	static_assert(DryRate(false,0.f,1.f,false)>1.f && DryRate(false,9.f,-3.f,false)>0.f);

	// Batches: adding holds back, taking away does not.
	static_assert(BatchHours(10.f,4,4)==10.f && BatchHours(10.f,4,2)==10.f && BatchHours(10.f,4,8)==5.f);
	static_assert(BatchHours(10.f,0,3)==0.f && BatchHours(10.f,3,0)==0.f);
	static_assert(DriedSpoil(.5f)==.25f && QRCampFood::Usable(DriedSpoil(1.f)));

	// The cold store: cold in two hours, cold for six more, one night without
	// power costs less than half a day of freshness.
	assert(ColdAfter(0.f,true,2.f)==FullColdHours && ColdAfter(FullColdHours,true,50.f)==FullColdHours);
	assert(ColdAfter(FullColdHours,false,6.f)==0.f && ColdAfter(0.f,false,9.f)==0.f);
	assert(ColdSpoil(0.f)==1.f && ColdSpoil(2.f)==ColdSpoilRate && ColdSpoil(1.f)<1.f && ColdSpoil(1.f)>ColdSpoilRate);
	float Cold=FullColdHours, Aged=0.f;
	for (int I=0; I<120; ++I) { Cold=ColdAfter(Cold,false,.1f); Aged+=ColdSpoil(Cold)*.1f; }
	assert(Aged>6.f && Aged<9.f);   // twelve hours without power
	std::puts("food_store ok");
}
