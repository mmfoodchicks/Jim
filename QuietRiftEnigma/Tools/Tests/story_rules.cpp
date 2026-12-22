// g++ -std=c++20 -Wall -Wextra -Werror -I ../../Source/QuietRiftEnigma/Public story_rules.cpp -o /tmp/story && /tmp/story ../../Content/QuietRift/Data/DT_MissionsMainQuestline.csv
#include "QRStoryRules.h"
#include <cassert>
#include <fstream>
#include <iostream>
#include <set>

namespace StoryTest
{
	std::vector<std::string> Split(const std::string& Text)
	{
		std::vector<std::string> Out;
		std::string Cell;
		bool Quoted = false;
		for (char C : Text)
		{
			if (C == '"') Quoted = !Quoted;
			else if (C == ',' && !Quoted) { Out.push_back(Cell); Cell.clear(); }
			else if (C != '\r') Cell += C;
		}
		Out.push_back(Cell);
		return Out;
	}

	// The world after the player has done everything mission Index asks.
	void Satisfy(int Index, QRStory::Facts& World)
	{
		const QRStory::Row& R = QRStory::Table[Index];
		for (int I = 0; I < QRStory::LineCount(R); ++I)
			World[R.Lines[I].What] = std::max(World[R.Lines[I].What], R.Lines[I].Target);
	}
}

int main(int Argc, char** Argv)
{
	using namespace QRStory;
	using namespace StoryTest;

	// ── the table is sound ──
	std::set<std::string> Ids;
	int Chain = 0;
	for (int I = 0; I < Count; ++I)
	{
		const Row& R = Table[I];
		assert(Ids.insert(R.Id).second && Find(R.Id) == I);
		assert(R.Act >= 0 && R.Act <= 6 && (I == 0 || R.Act >= Table[I - 1].Act));
		assert(std::string(R.Mapping).size() > 20);          // every row says what it is today
		if (!Playable(R)) { assert(LineCount(R) == 0); continue; }
		++Chain;
		assert(LineCount(R) >= 1 && std::string(R.Story).size() > 10);
		assert(R.Quiet || std::string(R.Changed).size() > 10);
		for (int L = 0; L < LineCount(R); ++L)
		{
			assert(R.Lines[L].What > F_None && R.Lines[L].What < F_Count && R.Lines[L].Target >= 1);
			assert(std::string(R.Lines[L].Text).find("MQ_") == std::string::npos);
		}
		// no ids or designer words reach the player
		for (const char* Text : { R.Title, R.Story, R.Hint, R.Changed })
			for (const char* Bad : { "MQ_", "TN_", "REF_", "FIELD_", "ST_", "BLD_", "placeholder", "TODO" })
				assert(std::string(Text).find(Bad) == std::string::npos);
	}
	assert(Chain == 25 && Find("MQ_NOPE") == -1);
	// Acts 0 to 2 are all playable; so is one whole ending.
	for (int I = 0; I <= Find("MQ_015"); ++I) assert(Playable(Table[I]));
	for (const char* Id : { "MQ_026", "MQ_027", "MQ_028", "MQ_029" }) assert(Playable(Table[Find(Id)]));

	// ── a new game ──
	Facts World{};
	World[F_WorldSurvivors] = 8; World[F_WorldCamps] = 2; World[F_WorldRemnants] = 3; World[F_Day] = 1;
	Mask Finished = 0, Skipped = 0;
	Step S = Advance(Finished, Skipped, 0, World);
	assert(S.Mission == 0 && S.Completed == -1 && S.Lines == 0);
	World[F_OnSurface] = 1;
	S = Advance(Finished, Skipped, S.Lines, World);
	assert(S.Completed == 0 && S.Mission == 1 && Table[0].Quiet);

	// lines are remembered one by one
	World[F_Fire] = 1;
	S = Advance(Finished, Skipped, 0, World);
	assert(S.Mission == 1 && S.Lines == 0b010);
	World[F_Fire] = 0; World[F_Shelter] = 1;        // the fire went out: still counted
	S = Advance(Finished, Skipped, S.Lines, World);
	assert(S.Mission == 1 && S.Lines == 0b011);
	World[F_Meal] = 1;
	S = Advance(Finished, Skipped, S.Lines, World);
	assert(S.Completed == 1 && S.Mission == 2);

	// done early: one mission per look, each with its own toast
	World[F_Recruits] = 3; World[F_Water] = 1; World[F_SafeCanteen] = 1; World[F_Fire] = 1; World[F_Day] = 2;
	for (int Want = 2; Want <= 4; ++Want)
	{
		S = Advance(Finished, Skipped, 0, World);
		assert(S.Completed == Want);
	}
	S = Advance(Finished, Skipped, 0, World);
	assert(S.Mission == Find("MQ_005") && S.Completed == -1);
	assert(Readout(Table[S.Mission].Lines[0], World) == "0 / 4");
	World[F_DepotLogs] = 9;
	assert(Readout(Table[S.Mission].Lines[0], World) == "4 / 4");
	assert(Readout(Table[1].Lines[0], World).empty());

	// ── the whole chain reaches the ending ──
	int Looks = 0;
	for (; Current(Finished, Skipped) >= 0 && Looks < 200; ++Looks)
	{
		const int Now = Current(Finished, Skipped);
		S = Advance(Finished, Skipped, 0, World);
		if (S.Completed < 0) Satisfy(Now, World);     // do what it asks, look again
	}
	assert(Current(Finished, Skipped) == -1 && Skipped == 0 && Looks < 80);
	for (int I = 0; I < Count; ++I) assert(bool(Finished & Bit(I)) == Playable(Table[I]));

	// ── a world without camps or Remnant sites still ends ──
	{
		Facts Bare{};
		Mask F = 0, K = 0;
		for (int I = 0; I < Count; ++I) if (Playable(Table[I])) Satisfy(I, Bare);
		Bare[F_WorldCamps] = 0; Bare[F_WorldRemnants] = 0; Bare[F_WorldSurvivors] = 8;
		assert(Join(F, K, Bare) == -1);
		assert((K & Bit(Find("MQ_016"))) && (K & Bit(Find("MQ_018"))) && (K & Bit(Find("MQ_019"))) && (K & Bit(Find("MQ_020"))));
		assert((F & Bit(Find("MQ_029"))) && !(F & Bit(Find("MQ_016"))));
	}

	// ── nobody left alive: people are never demanded ──
	{
		Facts Alone{};
		Alone[F_OnSurface] = Alone[F_Shelter] = Alone[F_Fire] = Alone[F_Meal] = 1;
		Mask F = 0, K = 0;
		assert(Join(F, K, Alone) == Find("MQ_003"));      // MQ_002 asked for 0 of 0 survivors
		const Row& Jobs = Table[Find("MQ_007")];
		assert(Target(Jobs.Lines[0], Alone) == 0 && LineMet(Jobs.Lines[0], Alone));
		Alone[F_WorldSurvivors] = 2;
		assert(Target(Jobs.Lines[0], Alone) == 2 && !LineMet(Jobs.Lines[0], Alone));
		assert(Target(Table[Find("MQ_026")].Lines[4], Alone) == 2);
	}

	// ── an old save joins where its world already is, silently ──
	{
		Facts Old{};
		Old[F_OnSurface] = Old[F_Shelter] = Old[F_Fire] = Old[F_Meal] = Old[F_Water] = Old[F_SafeCanteen] = 1;
		Old[F_Day] = 12; Old[F_Recruits] = 5; Old[F_WorldSurvivors] = 8;
		Old[F_DepotLogs] = 20; Old[F_DepotStone] = 20; Old[F_DepotFood] = 6; Old[F_DepotScrap] = 3;
		Old[F_Workbench] = 1;
		Mask F = 0, K = 0;
		assert(Join(F, K, Old) == Find("MQ_006"));        // a bench stands; nothing was made at it since
		// MQ_007 was completed by the old one-off check
		F |= Bit(Find("MQ_007"));
		Old[F_BenchCrafts] = 1;
		assert(Join(F, K, Old) == Find("MQ_008"));
	}

	// ── a stable colony must be stable all at once ──
	{
		const Row& Hold = Table[Find("MQ_026")];
		Facts Now{};
		Now[F_WorldSurvivors] = 8; Now[F_FoodDays] = 5; Now[F_LiveGrid] = 1; Now[F_RackKits] = 1;
		unsigned Bits = Latch(Hold, Now, 0);
		assert(Bits == 0b00111 && !Done(Hold, Bits));
		Now[F_FoodDays] = 1; Now[F_Morale] = 70; Now[F_Recruits] = 6;
		Bits = Latch(Hold, Now, Bits);
		assert(Bits == 0b11110 && !Done(Hold, Bits));     // the food ran down meanwhile
		Now[F_FoodDays] = 5;
		assert(Done(Hold, Latch(Hold, Now, Bits)));
	}

	// ── directions without a compass ──
	assert(Direction(1000., 0., 1., 0.) == "right here");
	assert(Direction(12000., 0., 1., 0.) == "ahead of you, about 100 m");
	assert(Direction(0., 12000., 1., 0.) == "to your right, about 100 m");
	assert(Direction(0., -31000., 1., 0.) == "to your left, about 300 m");
	assert(Direction(-250000., 0., 1., 0.) == "behind you, about 2500 m");
	assert(Direction(5000., 5000., 0., 1.) == "ahead and to your left, about 70 m");
	assert(RoundMetres(4.) == 10 && RoundMetres(149.) == 150 && RoundMetres(1260.) == 1300);
	assert(std::string(Side(-45.)) == "ahead and to your left" && std::string(Side(725.)) == "ahead of you");

	// ── the ending ──
	assert(EndingBlock(Ending::Settlement) == nullptr && EndingBlock(Ending::Rescue) && EndingBlock(Ending::Escape));
	{
		Outcome O;
		O.Path = Ending::Settlement; O.Day = 41;
		O.Living = { "Ana", "Bram" }; O.Lost = { "Cole" }; O.Leaders = { "Ana, Engineer" };
		O.CampsInWorld = 3; O.CampsFound = 2; O.CampsLeaderless = 1;
		O.Species = 1; O.Places = 5; O.Remnants = 0; O.Projects = 9; O.Parts = 4; O.MissionsDone = 25;
		const auto Text = Report(O);
		assert(Text.size() == 8);
		assert(Text[0] == "Day 41. The colony chose: to stay and settle.");
		assert(Text[1] == "2 survivors live in the camp: Ana, Bram.");
		assert(Text[2] == "1 was lost: Cole.");
		assert(Text[3] == "The camp is led by Ana, Engineer.");
		assert(Text[4] == "You found 2 other camps. 1 camp has lost their leader.");
		assert(Text[5] == "In the journal: 1 living thing studied, 5 places recorded, 0 Remnant records.");
		assert(Text[7] == "The story so far: 25 of 30 chapters.");
		Outcome Empty;
		const auto Bare = Report(Empty);
		assert(Bare.size() == 7 && Bare[1] == "Nobody else lives in the camp. You held it alone." &&
			Bare[2] == "Nobody who joined the camp was lost.");
		std::vector<std::string> Many(11, "X");
		assert(Names(Many).ends_with("and 3 more"));
	}

	// ── the table is the design sheet ──
	// Run from Tools/Tests, or give the table's path.
	const char* Path = Argc > 1 ? Argv[1] : "../../Content/QuietRift/Data/DT_MissionsMainQuestline.csv";
	std::ifstream File(Path);
	if (!File) { std::cerr << "cannot read " << Path << "\n"; return 2; }
	std::string Text;
	int Seen = 0;
	while (std::getline(File, Text))
	{
		const auto C = Split(Text);
		if (C.size() < 3 || C[0].rfind("MQ_", 0) != 0) continue;
		assert(Seen < Count);
		const Row& R = Table[Seen++];
		const std::string Act = R.Act == 6 ? std::string("Epilogue")
			: "Act " + std::to_string(R.Act) + " - " + ActNames[R.Act];
		if (C[0] != R.Id || C[1] != Act || C[2] != R.Title)
		{
			std::cerr << "row " << C[0] << " differs from QRStoryRules.h (" << R.Id << " / " << Act << " / " << R.Title << ")\n";
			return 1;
		}
	}
	assert(Seen == Count);
	std::cout << "story ok: " << Seen << " missions match the sheet, " << Chain << " playable, ending reached in " << Looks << " looks\n";
	return 0;
}
