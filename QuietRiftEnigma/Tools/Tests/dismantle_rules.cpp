// g++ -std=c++20 -Wall -Wextra -Werror -I Source/QRCraftingResearch/Public Tools/Tests/dismantle_rules.cpp -o /tmp/dr && /tmp/dr
// Taking things apart: how much comes out at what condition, loaded rounds,
// and what is refused. The gains are proven in test_dismantle.py.

#include "QRDismantleRules.h"

#include <cstdio>
#include <cstring>

using namespace QRDismantle;

static int Failed = 0;
#define CHECK(Cond) do { if (!(Cond)) { std::printf("FAIL line %d: %s\n", __LINE__, #Cond); ++Failed; } } while (0)

static int Sum(const Row& R, int Units)
{
	int N = 0;
	for (int I = 0; I < PartKinds(R); ++I) N += CountOut(R, I, Units);
	return N;
}

int main()
{
	// Every row: a sound one gives the whole list, a ruined one the sure
	// part, more condition never gives less, and the parts add up.
	for (const Row& R : Table)
	{
		CHECK(Find(R.Id) == &R);
		CHECK(!Refusal(R.Id));
		CHECK(PartKinds(R) >= 1 && R.Sure >= 1 && R.Sure <= UnitsIn(R));
		CHECK(UnitsOut(R, -1.f) == UnitsIn(R));
		CHECK(UnitsOut(R, 1.f) == UnitsIn(R));
		CHECK(UnitsOut(R, 1.4f) == UnitsIn(R));
		CHECK(UnitsOut(R, 0.f) == R.Sure);
		int Last = 0;
		for (int Pct = 0; Pct <= 100; ++Pct)
		{
			const int Units = UnitsOut(R, Pct / 100.f);
			CHECK(Units >= Last && Units >= R.Sure && Units <= UnitsIn(R));
			CHECK(Sum(R, Units) == Units);
			Last = Units;
		}
		for (int I = 0; I < PartKinds(R); ++I) CHECK(CountOut(R, I, UnitsIn(R)) == R.Parts[I].Count);
	}

	// The long rifle: frame, barrel, trigger, bolt, lens. The frame always
	// comes; four more steps at a fifth each.
	const Row& Rifle = *Find("WPN_LONGRANGE_SNIPER");
	CHECK(UnitsOut(Rifle, .19f) == 1 && UnitsOut(Rifle, .2f) == 2 && UnitsOut(Rifle, .4f) == 3);
	CHECK(UnitsOut(Rifle, .6f) == 4 && UnitsOut(Rifle, .8f) == 5 && UnitsOut(Rifle, .79f) == 4);
	CHECK(CountOut(Rifle, 0, 1) == 1 && CountOut(Rifle, 1, 1) == 0);
	CHECK(!std::strcmp(Rifle.Parts[0].Id, "CMP_RECEIVER_FRAME"));

	// Several of one part fill up before the next kind starts.
	const Row& Jacket = *Find("EQP_FIELD_JACKET");
	CHECK(CountOut(Jacket, 0, 3) == 3 && CountOut(Jacket, 1, 3) == 0);
	CHECK(CountOut(Jacket, 0, 5) == 4 && CountOut(Jacket, 1, 5) == 1 && CountOut(Jacket, 2, 5) == 0);

	// Benches.
	CHECK(!std::strcmp(StationTag(Rifle.At), "Station.ArmoryBench"));
	CHECK(!std::strcmp(StationTag(Find("AMO_RIFLE")->At), "Station.Grinder"));
	CHECK(!std::strcmp(StationTag(Find("CMP_CIRCUIT_BOARD")->At), "Station.ElectronicsBench"));
	CHECK(!std::strcmp(StationTag(Jacket.At), "Station.Workbench"));

	// Rounds: never drawn (-1) is a full magazine, as in the hand.
	const Magazine* Carbine = MagazineOf("WPN_CARBINE");
	CHECK(Carbine && !std::strcmp(Carbine->Round, "AMO_RIFLE"));
	CHECK(RoundsIn(*Carbine, -1) == 30 && RoundsIn(*Carbine, 0) == 0 && RoundsIn(*Carbine, 7) == 7);
	CHECK(RoundsIn(*MagazineOf("MAG_RIFLE"), -1) == 0 && RoundsIn(*MagazineOf("MAG_RIFLE"), 12) == 12);
	CHECK(!MagazineOf("WPN_FERRIC_SWORD"));

	// Refused, each with its reason.
	for (const char* No : {"FOD_LATTICE_TUBER", "MED_BANDAGE", "REF_INVERTER_MODULE", "TOL_MED_KEY", "TEC_INTEL_FRAGMENT",
	                       "TEC_REMNANT_POWER_CORE", "REM_ART_DATA_SHARD", "KIT_MILITIA_BASIC", "LDR_PROOF_TOKEN", "PLACE_X", "MAT_SCRAP_METAL",
	                       "RAW_WIRE", "WPN_BONE_KNIFE", "SOMETHING_NEW"})
	{
		const char* Why = Refusal(No);
		CHECK(Why && std::strlen(Why) > 10 && Why[std::strlen(Why) - 1] == '.');
		CHECK(!Find(No));
	}
	CHECK(std::strstr(Refusal("FOD_X"), "food"));
	CHECK(std::strstr(Refusal("TOL_MED_KEY"), "key"));
	CHECK(std::strstr(Refusal("REF_X"), "reference"));
	CHECK(std::strstr(Refusal("TEC_LANGUAGE_FRAGMENT"), "story"));
	CHECK(!Refusal("TEC_DATA_CORE") && !Refusal("MAT_GLASS_BOTTLE") && !Refusal("RAW_FABRIC"));

	if (Failed) { std::printf("%d failed\n", Failed); return 1; }
	std::printf("dismantle rules ok: %d rows\n", RowCount);
	return 0;
}
