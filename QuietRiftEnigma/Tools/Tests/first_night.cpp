#include "../../Source/QuietRiftEnigma/Private/QRFirstNight.h"
#include "../../Source/QRItems/Public/QRCampFood.h"
#include <cassert>
#include <set>
#include <string>

int main()
{
	using namespace QRFirstNight;
	// Every ordering of milestones, including a dawn before a camp.
	for (int bits=0;bits<32;++bits)
	{
		const Progress p{bool(bits&1),bool(bits&2),bool(bits&4),bool(bits&8),bool(bits&16)};
		const Task tasks[]{Task::Fire,Task::Meal,Task::Water,Task::Shelter,Task::Dawn,Task::Done};
		int i=0;
		while (i<5 && (bits&(1<<i))) ++i;
		assert(Next(p)==tasks[i]);
	}
	assert(SleepHours(0)==2 && SleepHours(.5)==12 && SleepHours(.75)==6 && SleepHours(1)==0);
	for (int minute=0;minute<1440;++minute)
	{
		const double phase=minute/1440.;
		const double hours=SleepHours(phase);
		assert(hours>0);
		if (minute<720) assert(hours<=2 && hours+phase*24<=12.000001);
		else assert(std::abs(hours+phase*24-24)<1e-6);
	}
	const auto night=Cost(12,1200,.01,.015);
	assert(night.Seconds==600 && night.Food==6 && night.Water==9);
	assert(Cost(6,2400,.01,.015).Water==night.Water);
	assert(Cost(-1,1200,.01,.015).Food==0);
	const auto cold=Target(true,0,false,false);
	assert(Adapt(37,cold,600)<35 && Adapt(37,cold,20)>36);
	assert(Target(true,0,false,true)==37 && Target(true,-3,true,false)>35);
	assert(Target(false,4,false,false)>39 && Target(false,4,true,false)<39);
	assert(Adapt(34,37,0)==34 && Adapt(34,37,120)>36);
	assert(std::abs(Adapt(Adapt(37,cold,30),cold,30)-Adapt(37,cold,60))<1e-8);
	std::set<std::string> food;
	for (const auto& input : QRCampFood::Ingredients)
	{
		assert(input.Dish[0] && food.insert(input.Id).second);
	}
	// A roast remembers what went on the fire (QRFoodRules.h), so a mushroom may.
	assert(food.count("FOD_LATTICE_TUBER") && food.count("FOD_LANTERN_BERRY_RIPE") && food.count("FOD_RUSTCAP_CAP"));
	assert(QRCampFood::Usable(.749f) && !QRCampFood::Usable(.75f) && !QRCampFood::Usable(1.f));
}
