// g++ -std=c++20 -Wall -Wextra -Werror pen_rules.cpp -o /tmp/pen_rules && /tmp/pen_rules
#include "../../Source/QuietRiftEnigma/Public/Wildlife/QRPenRules.h"
#include <cassert>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>
using namespace QRPen;

static std::string Table(const char* Name)
{
	for (const char* Root : {"Content/QuietRift/Data/", "../../Content/QuietRift/Data/"})
	{
		std::ifstream In(std::string(Root) + Name);
		if (!In) continue;
		std::ostringstream All;
		All << In.rdbuf();
		return All.str();
	}
	return "";
}

// Stress after so many hours of the same mood.
static double After(double Stress, const FMood& M, double Hours)
{
	for (double T = 0; T < Hours; T += 0.25) Stress = StepStress(Stress, M, 0.25);
	return Stress;
}

int main()
{
	// Who can be kept, and what they are called.
	assert(BeastOf("ANI_RIDGE_COURSER") == 2 && BeastOf("ANI_RIDGE_COURSER_STORM") == 2);
	assert(BeastOf("ANI_SILT_HOUND") == -1 && BeastOf(nullptr) == -1);
	assert(PlacesOf(4, false) == 5 && PlacesOf(4, true) == 3 && PlacesOf(0, true) == 1 && PlacesOf(-1, false) == 1);
	for (int I = 1; I < BeastCount; ++I)     // bigger animals eat more and grow slower
		assert(Beasts[I].Meals > Beasts[I - 1].Meals && Beasts[I].GrowDays > Beasts[I - 1].GrowDays);

	// Fodder and gear are real things with a row of numbers.
	const std::string Stats = Table("DT_ItemStats.csv");
	assert(!Stats.empty());
	for (const FFodder& F : Fodders) assert(Stats.find(std::string("\n") + F.Id + ",") != std::string::npos);
	for (const FGear& G : Gears) assert(Stats.find(std::string("\n") + G.Id + ",") != std::string::npos);
	assert(FodderOf("MAT_REED_FIBER") == 0 && FodderOf("FOD_GRAIN_SACK") == 5 && FodderOf("MAT_ROCK") == -1);
	bool bPeople = false;                    // what people eat comes last
	for (const FFodder& F : Fodders) { assert(!(bPeople && !F.bPeopleEatIt)); bPeople |= F.bPeopleEatIt; }

	// Needs: empty after a day, dry sooner, full again in a few hours.
	assert(std::fabs(StepNeed(0, 24, 0, EmptyHours) - 1) < 1e-9 && StepNeed(0, 16, 0, DryHours) >= 1 - 1e-9);
	assert(StepNeed(1, 6, 1, EmptyHours) <= 1e-9 && StepNeed(0.2, 1, 1, EmptyHours) < 0.2);
	assert(Want(0.3, 0.1) == 0 && Want(1, 0) == 1 && Want(0, 0.7) > 0.4);

	// Mood. A calm herd stays calm through the night under a lamp.
	FMood Day, Night, Hungry, Hunted;
	Night.bDark = true;
	assert(After(40, Day, 8) < 5 && After(20, Night, 12) > 60);
	FMood Lit = Night; Lit.bDark = false;
	assert(After(40, Lit, 12) < 5);
	FMood Stable = Night; Stable.bRoof = true;
	assert(After(40, Stable, 12) <= 40);      // a roof makes up for the dark
	// Dark and unfed: the gate goes in one night. Dark alone from calm: not.
	Hungry = Night; Hungry.Want = 1;
	assert(After(30, Hungry, 8) >= BreachStress && After(0, Night, 12) < BreachStress);
	// Driven in at dusk: with fodder the gate holds till morning, whatever
	// state the animal is in. Hungry, crowded or with a hunter about it doesn't.
	assert(After(CaughtStress, Night, 12) == CaughtStress && After(80, Night, 12) == 80);
	FMood Cause[4] = {Night, Night, Night, Night};
	Cause[0].Want = 0.5; Cause[1].Crowding = 1.5; Cause[2].bHunters = true; Cause[3].bHurt = true;
	for (const FMood& M : Cause) assert(After(CaughtStress, M, 12) >= BreachStress);
	FMood Minded = Night; Minded.bHandler = true;
	assert(After(CaughtStress, Minded, 12) < CaughtStress);
	// Hunters at a lit pen: some hours. In a stable they never get that far.
	Hunted = Day; Hunted.bHunters = true;
	assert(After(20, Hunted, 6) < BreachStress && After(20, Hunted, 24) >= BreachStress);
	FMood Safe = Hunted; Safe.bRoof = true;
	assert(After(20, Safe, 24) < 30);
	FMood Full = Day; Full.Crowding = 1.5;
	assert(StressPerHour(Full) >= 0 && StressPerHour(Day) < 0);
	assert(Calmness(100) == 0.20 && Calmness(0) == 1);

	// Trust. A courser (5 days) behind a corral fence, freshly caught, fed.
	{
		double Trust = 0, Stress = CaughtStress;
		int Hours = 0;
		while (Trust < 5 && Hours < 24 * 60)
		{
			const bool bDark = Hours % 24 >= 12;
			FMood M; M.bDark = bDark; M.bHandler = !bDark;
			Stress = StepStress(Stress, M, 1);
			FHand H; H.Farming = 2; H.PenQuality = Quality(EPiece::Corral); H.Feed = FeedQuality(true, 1); H.Water = WaterQuality(true, false); H.Stress = Stress;
			Trust += TrustPerDay(H) / 24;
			++Hours;
		}
		std::printf("courser in a corral: tame after %.1f days\n", Hours / 24.0);
		assert(Hours > 24 * 4 && Hours < 24 * 10);
	}
	FHand Poor; Poor.Feed = FeedQuality(false, 1); Poor.Water = WaterQuality(false, false); Poor.Stress = 90;
	FHand Good; Good.PenQuality = 1; Good.Feed = FeedQuality(true, 1.1); Good.Water = WaterQuality(true, true); Good.Farming = 5; Good.Leader = 1.15;
	assert(TrustPerDay(Poor) < 0.1 && TrustPerDay(Good) > 1.8 && TrustPerDay(Good) < 2.3);
	assert(Level(0.99) == 0 && Level(1) == 1 && Level(9) == 3);
	assert(TrainPerDay(10, Good) > 0.1 && TrainPerDay(0, Good) == 0);
	assert(PanicAt(85, 3, true) == 98 && PanicAt(72, 1, false) == 82 && StaminaScale(2) > 1.19);
	assert(CallFails(0, 0, false) == 0.30 && CallFails(3, 5, true) == 0.02 && CallFails(1, 0, true) < CallFails(1, 0, false));

	// Gear: who wears what.
	assert(!Fits(EGear::Saddle, 0) && !Fits(EGear::Harness, 1) && Fits(EGear::Saddle, 2) && Fits(EGear::PackFrame, 4));
	assert(Fits(EGear::Harness, 3) && !Fits(EGear::Saddle, 3) && !Fits(EGear::None, 2) && !Fits(EGear::Saddle, -1));
	assert(RideStressScale(0, EGear::Saddle, true) < RideStressScale(0, EGear::None, false));
	assert(RideStressScale(3, EGear::None, true) < RideStressScale(0, EGear::None, true));
	for (int I = 0; I < GearCount; ++I) assert(GearOf(Gears[I].Id) == I && int(Gears[I].Where) < PlaceCount);

	assert(Fits(EGear::Respirator, 2) && Fits(EGear::Barding, 4) && !Fits(EGear::Barding, 0));
	assert(HurtScale(EGear::Barding) < 1 && HurtScale(EGear::None) == 1);

	// The biggest animal fits through the gate and stands clear of the fence.
	// Its half width is a quarter of its length (FQRFaunaCapsule).
	for (EPiece P : {EPiece::Corral, EPiece::Stable, EPiece::Quarantine})
	{
		const FYard Y = Yard(P);
		assert(GateCm > 250 + 60 && GateCm < 2 * Y.HalfY);
		assert(Y.HalfX - Y.LeashCm >= 125 && Y.HalfY - Y.LeashCm >= 125 && Y.LeashCm > 0);
		assert(Y.AheadCm > Y.HalfX + 150);
	}
	assert(Yard(EPiece::Stable).High > 300 && Yard(EPiece::None).HalfX == 0);

	// Fed for a day it eats a day's worth; behind by a day it eats two.
	assert(std::fabs(Wanted(0, 24, 3, EmptyHours) - 3) < 1e-9 && std::fabs(Wanted(1, 24, 3, EmptyHours) - 6) < 1e-9);
	assert(std::fabs(Wanted(1, 1, 24, EmptyHours) - 5) < 1e-9);
	assert(IsCure("MED_ANTIBIOTIC") && !IsCure("MED_BANDAGE") && !IsCure(nullptr));

	// Dirt: a full pen is foul in four days, eight with a pit.
	assert(std::fabs(FilthPerDay(1, false) * FilthDays - 1) < 1e-9 && FilthPerDay(1, true) == FilthPerDay(1, false) / 2);
	// Sickness: a clean, calm camp a few times a year, a foul one every few days.
	FHygiene Clean_, Foul;
	Clean_.Farming = 3; Clean_.bPit = true; Clean_.Protocol = 2; Clean_.Crowding = 0.5;
	Foul.Filth = 1; Foul.Crowding = 1.4; Foul.Spore = 0.25; Foul.bUnseen = true;
	std::printf("sick every %.1f days in a clean pen, %.1f in a foul one\n", 1 / SickPerDay(Clean_), 1 / SickPerDay(Foul));
	assert(SickPerDay(Clean_) < 0.13 && SickPerDay(Foul) > 0.4 && SickPerDay(Foul) < 1);
	assert(IllHours(true, 0, 0) == 48 && IllHours(true, 5, 2) < 24 && IllHours(false, 5, 5) == 96);
	assert(UnseenRate(EPiece::Quarantine) > UnseenRate(EPiece::Corral));

	// Milk and eggs: about the book's number a day when somebody collects.
	for (int B = 0; B < 2; ++B)
	{
		double Clock = 0; int Got = 0;
		for (int H = 0; H < 24 * 30; ++H) Got += StepProduct(Clock, 0, 1, Beasts[B].PerDay);
		assert(std::fabs(Got / 30.0 - Beasts[B].PerDay) < 0.05);
	}
	{
		double Clock = 0; int Waiting = 0;
		for (int H = 0; H < 24 * 30; ++H) Waiting += StepProduct(Clock, Waiting, 1, 0.9);
		assert(Waiting == MaxWaiting);           // nobody came: it doesn't pile up
		Clock = 0;
		assert(StepProduct(Clock, 0, 24 * 9, 0.9) == MaxWaiting && Clock == 0);   // nor over a long sleep
	}
	assert(Gives(true, false, false, 0.2, 0.2, 20) && !Gives(true, true, false, 0, 0, 0) && !Gives(true, false, false, 0.7, 0, 0));
	assert(Courts(true, false, false, 0.2, 0.2, 20) && !Courts(true, false, false, 0.2, 0.2, 40) && !Courts(false, false, false, 0, 0, 0));

	// Catching.
	assert(FeedingHour(0.0) && FeedingHour(0.98) && FeedingHour(0.5) && !FeedingHour(0.25) && !FeedingHour(0.75));
	assert(CanHobble(true, 1) && CanHobble(false, 0.39) && !CanHobble(false, 0.9));

	// What the list says, worst first.
	assert(WorryOf(0.9, 0.9, 90, true, true) == EWorry::Sick && WorryOf(0.4, 0.6, 0, false, false) == EWorry::Thirsty);
	assert(WorryOf(0.6, 0.4, 0, false, false) == EWorry::Hungry && WorryOf(0, 0, 70, false, true) == EWorry::Upset);
	assert(WorryOf(0, 0, 0, false, true) == EWorry::Unseen && WorryOf(0, 0, 0, false, false) == EWorry::None);
	for (int W = 1; W <= int(EWorry::Broken); ++W) assert(*Said(EWorry(W)));

	assert(Clean(0, 0, true) == 0.6 && Clean(0, 0, false) == 0 && Clean(8, 16, true) == 0.5 && Clean(9, 3, true) == 1);
	std::puts("pen rules: ok");
}
