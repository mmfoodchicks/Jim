// g++ -std=c++20 -Wall -Wextra -Werror -I ../../Source/QuietRiftEnigma/Public story_rules.cpp -o /tmp/story && /tmp/story ../../Content/QuietRift/Data/DT_MissionsMainQuestline.csv
#include "QREscapeRules.h"
#include "QRStoryRules.h"
#include <algorithm>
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
	assert(Chain == Count && Count == SheetRows + 2 && Find("MQ_NOPE") == -1);
	// Acts 0 to 2 are all playable; so is every ending that is offered.
	for (int I = 0; I <= Find("MQ_015"); ++I) assert(Playable(Table[I]));
	for (const char* Id : { "MQ_024", "MQ_025", "MQ_ROOT", "MQ_026", "MQ_027", "MQ_ROOT_HOLD", "MQ_028", "MQ_029" }) assert(Playable(Table[Find(Id)]));
	// the ways are read as they stand, and any world has them; only the sites can be missing
	for (int I = FirstWay; I <= LastWay; ++I) if (Playable(Table[I])) assert(Table[I].Together && (Table[I].Needs == F_None) == (I != RootWay) && IsWay(I));
	assert(AllWays == (Bit(24) | Bit(25) | Bit(26) | Bit(27)) && !IsWay(23) && !IsWay(Council) && RootWay == 26 && RootHold == Council + 1 && LastNight == RootHold + 1);

	// ── a new game ──
	Facts World{};
	World[F_WorldSurvivors] = 8; World[F_WorldCamps] = 2; World[F_WorldTalkers] = 1; World[F_WorldRemnants] = 3; World[F_WorldPosts] = 5; World[F_Day] = 1;
	World[F_WorldLeads] = 8; World[F_WorldMap] = 1;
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
	for (; Current(Finished, Skipped, World) >= 0 && Looks < 200; ++Looks)
	{
		const int Now = Current(Finished, Skipped, World);
		S = Advance(Finished, Skipped, 0, World);
		if (S.Completed < 0) Satisfy(Now, World);     // do what it asks, look again
	}
	assert(Current(Finished, Skipped, World) == -1 && Looks < 80);
	for (int I = 0; I < Count; ++I) if (!IsWay(I) && I != RootHold) assert((Finished & Bit(I)) && !(Skipped & Bit(I)));
	assert(!(Finished & Bit(RootHold)) && (Skipped & Bit(RootHold)));   // nobody chose that
	// with nothing begun the camp itself is the way, and the others are let go
	assert((Finished & AllWays) == Bit(LastWay) && (Skipped & AllWays) == (AllWays & ~Bit(LastWay)));

	// ── three ways to the council ──
	{
		Facts W{};
		W[F_WorldSurvivors] = 8;
		Mask F = Bit(FirstWay) - 1u, K = 0;
		assert(Current(F, K, W) == LastWay);              // nothing begun: the camp
		W[F_FoodDays] = 9; W[F_RackKits] = 2; W[F_LiveGrid] = 1;
		W[F_Beacons] = 1;                                   // somebody put up a beacon: that is what they are at
		assert(Current(F, K, W) == Find("MQ_024"));
		W[F_SignalHours] = 14;
		Step A = Advance(F, K, 0, W);
		assert(A.Completed < 0 && A.Mission == Find("MQ_024") && A.Lines == 0b01);
		assert(Readout(Table[A.Mission].Lines[1], W) == "14 / 24");
		W[F_SignalHours] = 0;                               // it ran back: nothing was remembered
		assert(Advance(F, K, A.Lines, W).Lines == 0b01);
		for (int I = FirstWay; I <= LastWay; ++I) assert(WayOpen(I, A.Mission, F, K, W) == (I != RootWay));   // no sites in this world
		// the camp becomes stable first: the council opens and only settling is offered
		W[F_Morale] = 70; W[F_Recruits] = 6;
		A = Advance(F, K, 0, W);
		assert(A.Completed == LastWay && A.Mission == Council);
		assert(!EndingBlock(Ending::Settlement, F) && EndingBlock(Ending::Rescue, F) && EndingBlock(Ending::Escape, F));
		// the beacon is heard while the council still waits: rescue opens too
		W[F_SignalHours] = 24;
		A = Advance(F, K, 0, W);
		assert(A.Completed == Find("MQ_024") && A.Mission == Council && !EndingBlock(Ending::Rescue, F));
		assert(!WayOpen(Find("MQ_024"), Council, F, K, W));
		// the choice ends the matter
		W[F_Committed] = 1;
		A = Advance(F, K, 0, W);
		assert(A.Completed == Council && A.Mission == Find("MQ_028"));
		assert((K & AllWays) == (AllWays & ~F) && !WayOpen(Find("MQ_025"), A.Mission, F, K, W));
	}
	// a signal alone opens the council, however poor the camp
	{
		Facts W{};
		W[F_Beacons] = 1; W[F_SignalHours] = 24;
		Mask F = Bit(FirstWay) - 1u, K = 0;
		const Step A = Advance(F, K, 0, W);
		assert(A.Completed == FirstWay && A.Mission == Council);
		assert(EndingBlock(Ending::Settlement, F) && !EndingBlock(Ending::Rescue, F));
	}
	// the craft: three parts understood, built, and all three fitted at once
	{
		const int Way = Find("MQ_025");
		Facts W{};
		W[F_ShipParts] = 1;
		Mask F = Bit(FirstWay) - 1u, K = 0;
		assert(Current(F, K, W) == LastWay);              // one part on the bench is not a course yet
		W[F_ShipParts] = QREscape::PartCount;
		assert(Current(F, K, W) == Way);
		W[F_Crafts] = 1; W[F_PartsFitted] = 2;
		Step A = Advance(F, K, 0, W);
		assert(A.Completed < 0 && A.Mission == Way && A.Lines == 0b011 && Readout(Table[Way].Lines[2], W) == "2 / 3");
		assert(EndingBlock(Ending::Escape, F));
		W[F_PartsFitted] = QREscape::PartCount;
		A = Advance(F, K, 0, W);
		assert(A.Completed == Way && A.Mission == Council && !EndingBlock(Ending::Escape, F) && EndingBlock(Ending::Rescue, F));
		// the hint names every part and the wreck it lies in
		for (const QREscape::FPart& Part : QREscape::Parts)
			assert(std::string(Table[Way].Hint).find(Part.Name) != std::string::npos && std::string(Table[Way].Hint).find(Part.From) != std::string::npos);
		assert(std::string(HoldHint(Ending::Escape)).find(std::to_string(int(QREscape::WatchCm / 100.)) + " m") != std::string::npos);
	}
	// the sites: the capital found, one way of answering known, a relay of ours
	{
		Facts W{};
		W[F_WorldRoot] = 1;
		Mask F = Bit(FirstWay) - 1u, K = 0;
		assert(Current(F, K, W) == LastWay);
		W[F_Capital] = 1; W[F_RootKnown] = 2;
		assert(Current(F, K, W) == RootWay && WayOpen(RootWay, RootWay, F, K, W));
		assert(Readout(Table[RootWay].Lines[1], W) == "2 / 4");
		W[F_RootKnown] = QRRoot::Steps; W[F_OwnRelays] = 1;
		W[F_WorldRoot] = 0;                                 // the last site burned out before the council sat
		assert(Current(F, K, W) == LastWay && !WayOpen(RootWay, LastWay, F, K, W) && Advance(F, K, 0, W).Completed < 0);
		W[F_WorldRoot] = 1;
		Step A = Advance(F, K, 0, W);
		assert(A.Completed == RootWay && A.Mission == Council && !EndingBlock(Ending::RootCause, F) && EndingBlock(Ending::Settlement, F));

		// Chosen: the undertaking comes before the dawn, and only then.
		W[F_Committed] = 1; W[F_RootOpen] = 1; W[F_RootNeed] = 2; W[F_RootHours] = 5;
		A = Advance(F, K, 0, W);
		assert(A.Completed == Council && A.Mission == RootHold && !(K & Bit(RootHold)));
		assert(Readout(Table[RootHold].Lines[1], W) == "0 / 2" && Readout(Table[RootHold].Lines[3], W) == "0 / 5");
		W[F_RootWay] = 1; W[F_RootReady] = 2; W[F_RootBegun] = 1; W[F_RootHeld] = 3;
		A = Advance(F, K, 0, W);
		assert(A.Completed < 0 && A.Lines == 0b0111);
		W[F_RootReady] = 1; W[F_RootBegun] = 0; W[F_RootHeld] = 0;   // it went wrong: back to the beginning, not further
		A = Advance(F, K, A.Lines, W);
		assert(A.Completed < 0 && A.Mission == RootHold && A.Lines == 0b0001);
		const Mask F2 = F, K2 = K;
		// Every site gone: the chapter goes too, and the night after is the last.
		W[F_RootOpen] = 0; W[F_WorldRoot] = 0;
		A = Advance(F, K, A.Lines, W);
		assert(A.Mission == LastNight && A.Completed < 0 && (K & Bit(RootHold)));
		W[F_DawnsHeld] = 1; W[F_Reported] = 1;
		assert(Join(F, K, W) == -1);
		// Done: it pays, and the story goes on.
		F = F2; K = K2;
		W[F_RootOpen] = 1; W[F_RootReady] = 2; W[F_RootBegun] = 1; W[F_RootHeld] = 5; W[F_DawnsHeld] = 0;
		A = Advance(F, K, 0, W);
		assert(A.Completed == RootHold && A.Mission == LastNight && Table[RootHold].Morale > 0.f);
		W[F_RootOpen] = 0;                                  // nothing that happens to the sites later reopens it
		assert(Advance(F, K, 0, W).Mission == LastNight);
	}
	// a save that stood at the council before chapters 21 to 23 were written still does
	{
		Facts W{};
		W[F_WorldCamps] = W[F_WorldTalkers] = W[F_WorldPosts] = W[F_WorldLeads] = 3;
		Mask F = (Bit(FirstWay) - 1u) & ~(Bit(Find("MQ_021")) | Bit(Find("MQ_022")) | Bit(Find("MQ_023"))), K = 0;
		assert(Advance(F, K, 0, W).Mission == Find("MQ_021"));   // not there yet: the new chapters come first
		F |= Bit(LastWay);
		K = 0;
		assert(Advance(F, K, 0, W).Mission == Council && !(K & AllWays));
	}
	// a story that is over stays over, whatever chapters were added since
	{
		Facts W{};
		W[F_Committed] = W[F_Reported] = 1; W[F_DawnsHeld] = 1; W[F_WorldCamps] = W[F_WorldTalkers] = W[F_WorldPosts] = 3;
		Mask F = Bit(LastWay) | Bit(Council) | Bit(Find("MQ_028")) | Bit(Find("MQ_029")), K = 0;
		const Step A = Advance(F, K, 0, W);
		assert(A.Completed < 0 && A.Mission == -1);
	}
	// one that waits for its dawn waits for its dawn, and is not sent back
	{
		Facts W{};
		W[F_Committed] = 1; W[F_WorldRoot] = 1;
		Mask F = Bit(LastWay) | Bit(Council), K = 0;
		const Step A = Advance(F, K, 0, W);
		assert(A.Completed < 0 && A.Mission == LastNight && (K & Bit(RootWay)) && (K & Bit(RootHold)));
	}

	// ── many colonies: nothing sticks, jumps back or is told twice ──
	{
		std::uint32_t Dice = 20261223u;
		const auto Roll = [&Dice](int N) { Dice ^= Dice << 13; Dice ^= Dice >> 17; Dice ^= Dice << 5; return int(Dice % unsigned(N)); };
		int Ended[int(Ending::Count)] = {};
		for (int Game = 0; Game < 4000; ++Game)
		{
			Facts W{};
			W[F_WorldSurvivors] = Roll(10); W[F_WorldCamps] = Roll(3); W[F_WorldTalkers] = Roll(3); W[F_WorldPosts] = Roll(4);
			W[F_WorldRemnants] = Roll(5); W[F_WorldHeld] = std::min(1, W[F_WorldRemnants]); W[F_WorldLeads] = Roll(12); W[F_WorldMap] = Roll(2);
			W[F_WorldRoot] = W[F_WorldRemnants] > 0 && Roll(4) > 0;
			Mask F = 0, K = 0;
			Ending Path = Ending::None;
			// An older save: some chapters were finished before the new ones existed.
			const int From = Roll(3) ? 0 : Roll(Count);
			for (int I = 0; I < From; ++I) if (Table[I].State != Status::Added && !(IsWay(I) && I != LastWay)) F |= Bit(I);
			if (F & Bit(Council)) { Path = Ending::Settlement; W[F_Committed] = 1; }
			int Last = -1, Steps = 0;
			unsigned Kept = 0;
			std::set<int> Told;
			for (; Steps < 400; ++Steps)
			{
				const Mask Before = F;
				const Step S1 = Advance(F, K, Kept, W);
				assert((F & Before) == Before && !(F & K));
				if (S1.Completed >= 0) assert(Told.insert(S1.Completed).second && (F & Bit(S1.Completed)));
				if (S1.Mission < 0) break;
				// Forward, or from one way to another; never back.
				assert(S1.Mission >= Last || (IsWay(S1.Mission) && IsWay(Last)));
				assert(!(F & Bit(S1.Mission)) && !Absent(Table[S1.Mission], W));
				if (Path != Ending::None && Path != Ending::RootCause) assert(S1.Mission != RootHold);
				Last = S1.Mission;
				Kept = S1.Lines;
				// The world moves on by itself: a burned site, a dead camp, a lost relay.
				if (Roll(40) == 0) W[F_WorldRoot] = W[F_RootOpen] = 0;
				if (Roll(20) == 0) W[F_OwnRelays] = 0;
				if (S1.Mission == Council && Path == Ending::None)
				{
					// Whatever can be chosen, one of them at random.
					std::vector<Ending> Open;
					for (int E = 1; E < int(Ending::Count); ++E) if (!EndingBlock(Ending(E), F)) Open.push_back(Ending(E));
					assert(!Open.empty());
					Path = Open[std::size_t(Roll(int(Open.size())))];
					W[F_Committed] = 1;
					W[F_RootOpen] = Path == Ending::RootCause && W[F_WorldRoot];
					W[F_RootNeed] = 1 + Roll(3); W[F_RootHours] = 3 + Roll(4);
				}
				// Now and then people do something for one of the ways.
				else if (IsWay(S1.Mission) && Roll(2) && !Absent(Table[RootWay], W)) Satisfy(RootWay, W);
				else if (Roll(3)) Satisfy(S1.Mission, W);
			}
			assert(Steps < 400 && Current(F, K, W) < 0);
			++Ended[int(Path)];
			// Loaded again, whatever the world looks like now: it stays over.
			W[F_WorldRoot] = W[F_RootOpen] = Roll(2);
			assert(Advance(F, K, 0, W).Mission < 0);
		}
		std::cout << "4000 colonies: " << Ended[int(Ending::Settlement)] << " settled, " << Ended[int(Ending::RootCause)] << " went to the root of it\n";
		assert(Ended[0] == 0 && Ended[int(Ending::RootCause)] > 100 && Ended[int(Ending::Settlement)] > 100);
	}

	// ── the capital: any three leads, and never more than the world has ──
	{
		const Row& R = Table[Find("MQ_021")];
		Facts W{};
		W[F_WorldLeads] = LeadsInWorld(0, true, 5, 2, 4);
		W[F_Leads] = 2;
		assert(Target(R.Lines[0], W) == 3 && !LineMet(R.Lines[0], W));
		W[F_Leads] = 3;                                     // of any three kinds (obscura_rules.cpp)
		assert(LineMet(R.Lines[0], W));
		W[F_WorldLeads] = LeadsInWorld(1, false, 0, 0, 0);    // one fragment out of a trade, nothing else out there
		W[F_Leads] = 1;
		assert(Target(R.Lines[0], W) == 1 && LineMet(R.Lines[0], W) && !Absent(R, W));
		assert(LeadsInWorld(0, false, 9, 0, 0) == 3 && LeadsInWorld(0, false, 0, 9, 1) == 3);   // only what counts
		W[F_WorldLeads] = LeadsInWorld(0, false, 0, 0, 0);
		assert(Absent(R, W));                                // no capital, no wrecks: the chapter is left out
	}
	// ── nobody to feed ──
	assert(FoodDays(0., 0, 0) == 0 && FoodDays(0., 0, 3) >= 5 && FoodDays(4.9, 2, 5) == 4 && FoodDays(0., 3, 0) == 0);

	// ── a world without camps or Remnant sites still ends ──
	{
		Facts Bare{};
		Mask F = 0, K = 0;
		for (int I = 0; I < Count; ++I) if (Playable(Table[I])) Satisfy(I, Bare);
		Bare[F_WorldCamps] = 0; Bare[F_WorldTalkers] = 0; Bare[F_WorldRemnants] = 0; Bare[F_WorldPosts] = 0; Bare[F_WorldSurvivors] = 8;
		Bare[F_WorldLeads] = 0; Bare[F_WorldMap] = 0;
		assert(Join(F, K, Bare) == -1);
		assert((K & Bit(Find("MQ_016"))) && (K & Bit(Find("MQ_017"))) && (K & Bit(Find("MQ_018"))) && (K & Bit(Find("MQ_019"))) && (K & Bit(Find("MQ_020"))) && (K & Bit(Find("MQ_022"))) && (K & Bit(Find("MQ_023"))));
		assert((F & Bit(Find("MQ_029"))) && !(F & Bit(Find("MQ_016"))));
		assert((K & Bit(Find("MQ_013"))) && (K & Bit(Find("MQ_021"))));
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
	for (const Ending Path : { Ending::Settlement, Ending::Rescue, Ending::Escape, Ending::RootCause })
	{
		assert(EndingBlock(Path, 0) && EndingBlock(Ending::None, ~Mask(0)));
		assert(DawnCounts(Path, true) && !DawnCounts(Ending::None, true));
		assert(!EndingBlock(Path, ~Mask(0)));
		// a course that can be chosen says what it means, and closes in its own words
		assert(std::string(EndingPromise(Path)).size() > 30 && std::string(EndingDecided(Path)).size() > 20);
		assert(std::string(ReportFooter(Path)).size() > 20);
		// a dawn can only be missed if the player is told so, and what to do about it
		assert(DawnCounts(Path, false) == std::string(DawnMissed(Path)).empty());
		assert(DawnCounts(Path, false) == std::string(HoldHint(Path)).empty());
	}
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
		O.Path = Ending::Rescue;
		const auto Heard = Report(O);
		assert(Heard.size() == 9 && Heard[0] == "Day 41. The colony chose: to signal for rescue." && Heard[1].find("signal was heard") != std::string::npos);
		O.Path = Ending::Escape;
		const auto Lifted = Report(O);
		assert(Lifted.size() == 9 && Lifted[0] == "Day 41. The colony chose: to build a way off." && Lifted[1].find("one sleeper") != std::string::npos);
		// Root Cause closes on a page of its own for each way, and one more for
		// when nothing was left.
		O.Path = Ending::RootCause;
		std::set<std::string> Pages;
		for (int Way = 0; Way < int(QRRoot::EWay::Count); ++Way)
		{
			O.Way = Way; O.Tries = Way;
			const auto Page = Report(O);
			assert(Page[0] == "Day 41. The colony chose: to go to the root of it." && Pages.insert(Page[1]).second);
			assert(int(Page.size()) == (Way == 0 ? 9 : 8 + QRRoot::Sentences + 1));
			assert((std::find(Page.begin(), Page.end(), "It went wrong 2 times before it worked.") != Page.end()) == (Way == 2));
			assert((std::find(Page.begin(), Page.end(), "It went wrong once before it worked.") != Page.end()) == (Way == 1));
		}
		O.Path = Ending::Escape;
		O.CapitalDay = 31; O.Relays = 1; O.SitesBurned = 2;
		const auto Far = Report(O);
		assert(Far.size() == Lifted.size() + 2);
		assert(std::find(Far.begin(), Far.end(), "Your relay runs at 1 Remnant site. 2 Remnant sites are burned out.") != Far.end());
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
		while (Seen < Count && Table[Seen].State == Status::Added) ++Seen;   // another document's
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
	std::cout << "story ok: " << SheetRows << " missions match the sheet, " << Chain << " playable, ending reached in " << Looks << " looks\n";
	return 0;
}
