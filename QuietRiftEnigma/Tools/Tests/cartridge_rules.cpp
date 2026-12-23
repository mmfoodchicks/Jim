// g++ -std=c++20 -Wall -Wextra -Werror Tools/Tests/cartridge_rules.cpp -o /tmp/cartridge_rules && /tmp/cartridge_rules
#include "../../Source/QRItems/Public/QRCartridgeRules.h"
#include "../../Source/QRCombatThreat/Public/QRCombatRules.h"
#include <cstdio>
#include <cstring>
#include <fstream>
#include <map>
#include <string>
#include <vector>

using namespace QRCartridge;

static int Bad = 0;
static void Check(bool bOk, const std::string& What)
{
	if (!bOk) { ++Bad; std::printf("FAIL %s\n", What.c_str()); }
}
static constexpr bool Near(float A, float B) { return (A > B ? A - B : B - A) < 1e-4f; }

// Reads one CSV both from QuietRiftEnigma and from Tools/Tests.
static std::vector<std::vector<std::string>> Csv(const char* Name)
{
	std::vector<std::vector<std::string>> Rows;
	for (const char* Base : { "Content/QuietRift/Data/", "../../Content/QuietRift/Data/" })
	{
		std::ifstream In(std::string(Base) + Name);
		if (!In) continue;
		std::string Line;
		while (std::getline(In, Line))
		{
			std::vector<std::string> Cells(1);
			bool bQuoted = false;
			for (char C : Line)
			{
				if (C == '"') bQuoted = !bQuoted;
				else if (C == ',' && !bQuoted) Cells.emplace_back();
				else if (C != '\r') Cells.back() += C;
			}
			Rows.push_back(Cells);
		}
		break;
	}
	return Rows;
}

int main()
{
	// ── Words ────────────────────────────────────────────────────
	static_assert(LoadOf("LOAD_ROUGH") == ELoad::Rough && LoadOf("LOAD_MATCH") == ELoad::Match);
	static_assert(LoadOf("") == ELoad::Good && LoadOf("ATT_SUPPRESSOR") == ELoad::Good && LoadOf("LOAD_") == ELoad::Good);
	static_assert(IsCartridge("AMO_PISTOL") && IsCartridge("AMO_SUBSONIC_PISTOL") && IsCartridge("AMO_SHOTGUN"));
	static_assert(!IsCartridge("AMO_ARROW_EMP") && !IsCartridge("AMO_BOLT_STANDARD") && !IsCartridge("WPN_SERVICE_PISTOL"));
	static_assert(!IsCartridge("") && !IsCartridge("AMO"));
	for (ELoad L : { ELoad::Good, ELoad::Rough, ELoad::Match })
	{
		const std::string Key = KeyOf("AMO_RIFLE", L);
		Check(LoadOf(WordOf(L)) == L, "word there and back");
		Check(IdOfKey(Key) == "AMO_RIFLE" && LoadOfKey(Key) == L, "key there and back: " + Key);
	}
	Check(KeyOf("AMO_RIFLE", ELoad::Good) == "AMO_RIFLE", "a good round's key is its id");
	static_assert(LoadOfKey("AMO_RIFLE+") == ELoad::Good && LoadOfKey("AMO_RIFLE+x") == ELoad::Good && IdOfKey("") == "");

	// ── Numbers, and the words on the card that name them ────────
	constexpr FLoad Rough = Of(ELoad::Rough), Good = Of(ELoad::Good), Match = Of(ELoad::Match);
	static_assert(Near(Good.Wear, 1) && Near(Good.Jam, 1) && Near(Good.Spread, 1) && Near(Good.Range, 1)
		&& Near(Good.CrewHit, 1) && Good.CrewJam == 0 && Good.AimedDegrees == 0);
	static_assert(Near(Rough.Wear, 5));                                  // merge patch v1.17
	static_assert(Near(Rough.Jam, 3) && Near(Rough.Spread, 1.25f));      // "three times", "a quarter wider"
	static_assert(Near(Match.Jam, .5f) && Near(Match.Range, 1.2f));      // "half the jams", "a fifth farther"
	static_assert(Match.Spread < .68f && Match.Spread > .6f);            // "a third less"
	static_assert(Rough.AimedDegrees > 0 && Match.AimedDegrees == 0);
	static_assert(Rough.CrewHit < 1 && Match.CrewHit > 1 && Rough.CrewJam > 0 && Match.CrewJam == 0);
	static_assert(Rough.Worth < Good.Worth && Good.Worth == 1.0f && Match.Worth > Good.Worth);
	Check(std::strstr(Explain(ELoad::Rough), "five times") && std::strstr(Explain(ELoad::Rough), "three times"), "the card says what rough rounds do");

	// ── In the gun ───────────────────────────────────────────────
	using namespace QRCombatRules;
	// A clean gun: about one stoppage in 110 rough rounds, one in 330 good
	// ones, one in 670 match rounds. A worn-out one never passes the cap.
	static_assert(Near(JamChance(true, 0, Rough.Jam), CleanJamChance * 3) && Near(JamChance(true, 0, Match.Jam), CleanJamChance / 2));
	static_assert(JamChance(true, 1, Rough.Jam) == WorstJamChance && JamChance(true, 1, Rough.Jam) > JamChance(true, 1, Good.Jam));
	static_assert(JamChance(false, 1, Rough.Jam) == 0.0f);
	// Rough rounds foul a gun past the grace band after 60 shots, good ones after 300.
	static_assert(Near(ShotConditionLoss(Rough.Wear, false) * 60, FoulingGrace) && Near(ShotConditionLoss(Good.Wear, false) * 300, FoulingGrace));

	// ── Which kind goes in next ──────────────────────────────────
	static_assert(Order(true, ELoad::Good) < Order(true, ELoad::Rough) && Order(true, ELoad::Rough) < Order(true, ELoad::Match));
	static_assert(Order(true, ELoad::Match) < Order(false, ELoad::Good));

	// ── Recipes ──────────────────────────────────────────────────
	static_assert(LoadOfRecipe("RC_AMO_PISTOL_ROUGH") == ELoad::Rough && LoadOfRecipe("RC_AMO_PISTOL_MATCH") == ELoad::Match);
	static_assert(LoadOfRecipe("REC_018") == ELoad::Match && LoadOfRecipe("REC_017") == ELoad::Good && LoadOfRecipe("_ROUGH") == ELoad::Good);
	const auto Rows = Csv("DT_Recipes.csv");
	Check(Rows.size() > 100, "DT_Recipes.csv found");
	int Loaded = 0;
	for (std::size_t At = 1; At < Rows.size(); ++At)
	{
		if (Rows[At].size() < 5) continue;
		const std::string& Id = Rows[At][0];
		const ELoad L = LoadOfRecipe(Id);
		if (L == ELoad::Good) continue;
		++Loaded;
		Check(Rows[At][1].find("Rounds") != std::string::npos || Rows[At][1].find("AMO_") == 0 || Rows[At][1].find("Shells") != std::string::npos,
			Id + " says how rounds are loaded but does not make rounds: " + Rows[At][1]);
		Check(Rows[At][4].find(L == ELoad::Rough ? "Workbench" : "Armory") != std::string::npos,
			Id + " is made at the wrong bench: " + Rows[At][4]);
	}
	Check(Loaded >= 5, "rough and match recipes are in the table");

	std::printf(Bad ? "cartridge_rules: %d FAILED\n" : "cartridge_rules ok (%d recipes)\n", Bad ? Bad : Loaded);
	return Bad ? 1 : 0;
}
