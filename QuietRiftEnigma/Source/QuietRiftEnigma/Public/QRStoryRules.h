#pragma once

// The main questline (MQ_000 .. MQ_029), engine-free. The thirty rows live
// in code so a guest and a packaged build have the words without an import;
// Tools/Tests/story_rules.cpp checks ids, order, act and title against
// DT_MissionsMainQuestline.csv and plays the chain to the ending. Two more
// rows (MQ_ROOT, MQ_ROOT_HOLD) are the master design's fourth ending, which
// the mission sheet does not have.
//
// How it works: the game side (QRStoryDirector.cpp) reads the world about
// once a second into an array of whole numbers, one per Fact. Everything
// else is decided here: which mission is current, what each objective line
// shows, when a mission is done. A mission whose objective is already true
// completes the moment it is reached, so nothing has to be done twice and
// no order is demanded that the systems do not demand.

#include <algorithm>
#include <array>
#include <cmath>
#include <string>
#include <string_view>
#include <vector>
#include "QRDirectorName.h"
#include "QRObscuraRules.h"
#include "QRRootCauseRules.h"

namespace QRStory
{
	// What the world is asked. Every entry has one branch in
	// UQRStoryDirector::ReadFacts and nowhere else.
	enum Fact : int
	{
		F_None = 0,
		F_OnSurface,        // the wake's jobs are done (kit, wound, daylight), no card is up
		F_Shelter,          // FIELD_SHELTER: stood under own cover
		F_Fire,             // FIELD_FIRE: a lit cookfire
		F_Meal,             // FIELD_MEAL: ate a cooked meal
		F_Water,            // FIELD_WATER: drank safe water
		F_Day,              // day number, 1 on the first day
		F_Recruits,         // living survivors who have joined
		F_SafeCanteen,      // a player carries safe water
		F_DepotLogs, F_DepotStone, F_DepotFood, F_DepotScrap,   // in any depot
		F_Workbench,        // Camp Workbenches standing
		F_BenchCrafts,      // things finished at a Camp Workbench (counted event)
		F_Jobs,             // different jobs held by the crew
		F_Heads,            // departments with a leader in an office
		F_Studied,          // FIELD_FIRST_SPECIES
		F_TechFood,         // TN_FOOD_BASICS
		F_RefJig,           // REF_TOOLMAKING_JIG understood
		F_TechTooling,      // TN_BASIC_TOOLING
		F_Forge, F_Kiln,
		F_Rack,             // weapon racks standing
		F_RackKits,         // militia kits on racks or issued from them
		F_Guards,
		F_Places,           // "Places" pages in the journal
		F_StudyFamilies,    // research fields with a finished micro study
		F_PowerSources,     // generators, solar arrays, wind spires
		F_Batteries,
		F_PoweredBenches,   // benches running on the grid right now
		F_CampsFound,       // other camps written into the journal
		F_CampsMet,         // other camps somebody has talked with
		F_CampDealings,     // trades made with them and gifts they took, in all
		F_CampsWonOver,     // camps you dealt with that are on good terms with you
		F_GroupsCame,       // groups from other camps that reached the colony
		F_GroupsAnswered,   // of those, taken in or sent away
		F_PostsDown,        // posts round the capital put out of action
		F_Beacons,          // beacon arrays standing, or one that was heard before it was taken down
		F_SignalHours,      // hours on the air, of the one that has sent the most
		F_ShipParts,        // of the escape craft's three parts, how many are understood
		F_Crafts,           // escape craft standing, finished or not
		F_PartsFitted,      // parts bolted into the one that is furthest
		F_RemnantsStudied,  // Remnant pages in the journal
		F_HeldSeen,         // Remnant sites somebody came to while a garrison held them
		F_HeldDealt,        // garrisons' papers taken, garrisons driven out, sites burned
		F_Capital,          // somebody has stood before the capital and knows what it is
		F_RefPrinthead,     // REF_REMNANT_PRINTHEAD understood
		F_RefCapsule,       // REF_ENCRYPTED_CORE_CAPSULE understood
		F_Leads,            // what points to the capital (QRObscuraRules.h)
		F_MapBoards,        // Map Boards standing
		F_ReportsPinned,    // reports ever pinned to one
		F_FoodDays,         // whole days of depot food (FoodDays)
		F_Morale,           // colony morale 0..100
		F_LiveGrid,         // power pieces delivering right now
		F_Committed,        // the council's course is chosen
		F_DawnsHeld,        // dawns since that choice
		F_Reported,         // the outcome record is written
		F_WorldSurvivors,   // living survivors in the world, joined or not
		F_WorldCamps,       // other camps that exist in this world
		F_WorldTalkers,     // the ones among them that would talk to you
		F_WorldRemnants,    // Remnant sites that exist in this world
		F_WorldHeld,        // the ones among them a garrison holds, or was seen to hold
		F_WorldPosts,       // posts round the capital that are manned or were put out of action
		F_WorldLeads,       // leads this world can give, those already held among them
		F_WorldMap,         // the ground here can be mapped
		// Root Cause (QRRootCauseRules.h).
		F_RootKnown,        // how well one way of answering the sites is known, in quarters
		F_OwnRelays,        // relays of ours running at Remnant sites
		F_WorldRoot,        // this world has a capital and a site that still answers
		F_RootOpen,         // the council chose it, and there are sites left to do it with
		F_RootWay,          // understand, provoke or quiet: decided
		F_RootReady,        // sites with a relay and the right part in it
		F_RootNeed,         // and how many it takes
		F_RootBegun,        // it runs, or is done
		F_RootHeld,         // whole hours enough sites were held together
		F_RootHours,        // and how many it takes
		F_Count
	};
	using Facts = std::array<int, F_Count>;

	enum class Status : unsigned char
	{
		Works,      // the objective is what the design says
		Mapped,     // the design names something the game lacks; mapped to the closest real thing
		NotYet,     // cannot be played with today's systems; left out of the chain
		Added,      // not on the mission sheet: another design document asks for it
	};

	// Where a hint may point. Only places the player would know about.
	enum class Where : unsigned char { Nowhere, Survivor, OwnCamp, Newcomers, Post };

	struct Line
	{
		const char* Text = nullptr;
		Fact What = F_None;
		int Target = 0;
		// The target can never be more than this fact (people who do not
		// exist cannot be recruited). F_None = no cap.
		Fact Cap = F_None;
	};

	inline constexpr int MaxLines = 5;
	struct Row
	{
		const char* Id;
		int Act;                // 0..5, 6 = epilogue
		const char* Title;
		const char* Story;      // why, in the journal
		Line Lines[MaxLines];
		const char* Hint;       // how or where, in the tracker
		const char* Changed;    // the toast when it completes, and the journal's closing line
		Status State;
		const char* Mapping;    // for the developer: what was mapped and why. Never shown.
		// Every line must be true at the same moment (a stable colony), not
		// merely reached once.
		bool Together = false;
		// Skipped when the world has none of this (no camp was generated...).
		Fact Needs = F_None;
		Where Place = Where::Nowhere;
		// What completion pays. The design's law: no loot from nowhere.
		float Morale = 0.f;         // whole camp
		int Desk = 0;               // EQRNPCRole value whose team gains DeskMorale
		float DeskMorale = 0.f;
		float Rapport = 0.f;        // trust, for survivors who have not joined yet
		bool Quiet = false;         // no toast (the hand-over from the wake)
	};

	inline constexpr int RoleGuard = 6, RoleEngineer = 11;   // EQRNPCRole, checked in QRStoryDirector.cpp

	inline constexpr const char* ActNames[] = {
		"Impact", "Stabilization", "Industry", "Factions", "Remnant", "Resolution", "Epilogue" };

	inline constexpr int SheetRows = 30;   // of them on the mission sheet
	inline constexpr std::array<Row, SheetRows + 2> Table{{
		{"MQ_000", 0, "Cryo Wake",
			"You are out of the cradle and under an open sky.",
			{{"Reach daylight", F_OnSurface, 1}},
			"", "", Status::Works,
			"The wake in cradle 614 lists the steps itself (AQRSurfaceWake): release, kit, wound, daylight. This completes with the last of them, or when the player walks off.",
			false, F_None, Where::Nowhere, 0.f, 0, 0.f, 0.f, true},
		{"MQ_001", 0, "The First Safe Pocket",
			"Nights are cold here. Have a roof and a fire before dark.",
			{{"Stand under a shelter you built", F_Shelter, 1}, {"Light a cookfire to mark the camp", F_Fire, 1},
			 {"Eat a cooked meal", F_Meal, 1}},
			"Press B to build. Sticks, stone and fiber lie around the crash clearing.",
			"People can see your fire from a long way off now. Camp morale rose.", Status::Mapped,
			"Windbreak = field shelter or roof (FIELD_SHELTER). Camp marker = cookfire (FIELD_FIRE). Ration cache = first cooked meal (FIELD_MEAL). No BaseClaimToken item exists.",
			false, F_None, Where::Nowhere, 5.f},
		{"MQ_002", 0, "Voices in the Debris",
			"Other people came down with the Meridian. Some of them are close.",
			{{"Bring a survivor into your camp", F_Recruits, 1, F_WorldSurvivors}},
			"Talk to a survivor with F. Help with what they need and they will trust you enough to join.",
			"You are not alone. Press F on anyone in your camp to give them a job.", Status::Works,
			"Recruiting through the talk menu is the escort: a recruit walks back with the player.",
			false, F_None, Where::Survivor},
		{"MQ_003", 0, "Water Before Fire",
			"Thirst comes before hunger. Know which water you can trust.",
			{{"Drink water you know is safe", F_Water, 1}, {"Carry safe water in a canteen", F_SafeCanteen, 1}},
			"Fill a held canteen at a pool, then press F at a fire to boil it. Raw water can make you sick.",
			"The camp knows which water to trust. Camp morale rose.", Status::Mapped,
			"Two sources = one safe drink (FIELD_WATER) plus safe water carried. There is no WaterSafety_Pending state; TN_WATER_SAFETY stays a normal research project.",
			false, F_None, Where::Nowhere, 3.f},
		{"MQ_004", 0, "First Night Protocol",
			"Get everyone through the first dark.",
			{{"Keep a cookfire at camp", F_Fire, 1}, {"See the dawn of day two", F_Day, 2}},
			"At dusk, press F twice at your shelter to sleep until dawn, or keep the fire fed and wait it out.",
			"The first night is behind you. Survivors who were unsure of you saw it.", Status::Works,
			"Assign rest and emergency stores are the First Night tracker's own steps. The daily report and leader requests already run without this mission, so the payoff is trust.",
			false, F_None, Where::Nowhere, 0.f, 0, 0.f, 10.f},
		{"MQ_005", 1, "No Global Stockpile",
			"Benches and builders take what they need from the depots near them. Fill one.",
			{{"Timber in a depot", F_DepotLogs, 4}, {"Stone in a depot", F_DepotStone, 4},
			 {"Food in a depot", F_DepotFood, 2}, {"Scrap metal in a depot", F_DepotScrap, 2}},
			"Press F at a depot to store what you carry. Build more depots with B where the work is.",
			"The crew can see what the camp holds. Camp morale rose.", Status::Mapped,
			"The game has one depot kind, not Log Yard / Stone Pile / Pantry / Scrap Heap. Mapped to the four kinds of stock in any depot. Station pull from depots already works without the mission.",
			false, F_None, Where::Nowhere, 5.f},
		{"MQ_006", 1, "A Place for Work",
			"Some things can't be made sitting on the ground. Build a bench.",
			{{"Have a Camp Workbench", F_Workbench, 1}, {"Make something at it", F_BenchCrafts, 1}},
			"Press F at the workbench and queue a recipe. It takes materials from your pack and from depots in reach.",
			"The camp can make and mend its own gear. Camp morale rose.", Status::Mapped,
			"No repair kit recipe exists at the Camp Workbench (RCP_REPAIR_KIT is named by TN_BASIC_TOOLING but has no row). Mapped to the first item finished at a Camp Workbench.",
			false, F_None, Where::Nowhere, 2.f},
		{"MQ_007", 1, "Names on the Board",
			"People have joined and most of them stand about. Give them work, and put one of them in charge.",
			{{"Give three different jobs", F_Jobs, 3, F_WorldSurvivors}, {"Seat a leader in a Leader Office", F_Heads, 1, F_WorldSurvivors}},
			"Press F on a survivor to choose their job. Build a Leader Office with B, then promote someone there.",
			"The camp has someone to answer to. Leaders now bring you their team's problems.", Status::Works,
			"Unchanged from the old one-off check in QRColonyBoard.cpp, now read from the crew each second.",
			false, F_None, Where::Nowhere, 3.f},
		{"MQ_008", 1, "Safe Known, Unknown, Suspect",
			"Nobody knows what is safe to eat here. Find out before someone guesses.",
			{{"Study a plant or animal in the field", F_Studied, 1}, {"Research Food Edibility Basics", F_TechFood, 1}},
			"Hold V while aiming at wildlife or its remains. Start the research at a Research Bench.",
			"What you learn is kept in the journal (K) for everyone.", Status::Mapped,
			"There is no per-food classify action. Mapped to the first field study plus TN_FOOD_BASICS. The journal and edibility labels already work without the mission.",
			false, F_None},
		{"MQ_009", 1, "The Missing Tool Chain",
			"Stone tools will not build a colony. The ship carried the patterns for better ones.",
			{{"Study a Toolmaking Jig at a Research Bench", F_RefJig, 1}, {"Finish the Basic Tooling research", F_TechTooling, 1}},
			"Your first depot holds a Toolmaking Jig. Keep it within reach of a Research Bench. Locked wreck sections carry another.",
			"Proper tools are within reach: new recipes are open at the benches.", Status::Mapped,
			"A new game stocks REF_TOOLMAKING_JIG in the starter depot, so a wreck run cannot be demanded. Mapped to understanding the jig and finishing TN_BASIC_TOOLING. Micro-research has no queue slots to unlock.",
			false, F_None},
		{"MQ_010", 2, "Smoke, Clay, and Metal",
			"With metal and fired clay the camp can start on real tools.",
			{{"Build an Anvil Forge", F_Forge, 1}, {"Build a Kiln Furnace", F_Kiln, 1}},
			"Both need research first. The Research Bench lists what each project takes, including a part you must find in the wrecks.",
			"The camp works metal and clay now. The builders' morale rose.", Status::Works,
			"Both stations, as designed. The payoff is the Engineering team's morale.",
			false, F_None, Where::Nowhere, 0.f, RoleEngineer, 5.f},
		{"MQ_011", 2, "The First Real Schedule",
			"One leader cannot watch everything. Let each team plan its own day.",
			{{"Four teams each have a leader", F_Heads, 4, F_WorldSurvivors}},
			"One Leader Office seats one leader. At the office, a leader's focus sets what their team does first.",
			"Four teams plan their own days. Camp morale rose.", Status::Mapped,
			"Priority trees and fallback arrays are the leader's focus and the team rules, which already run. Mapped to four departments with a seated leader.",
			false, F_None, Where::Nowhere, 3.f},
		{"MQ_012", 2, "Militia Without Magic Guns",
			"When the alarm sounds, people need to know where the weapons are.",
			{{"Build an Emergency Weapon Rack", F_Rack, 1}, {"Stock it with a militia kit", F_RackKits, 1},
			 {"Give one survivor the Guard job", F_Guards, 1, F_WorldSurvivors}},
			"In a raid, steady survivors run to the rack and arm themselves. The shaken hide or run.",
			"The camp knows where to run when the alarm sounds. The guards' morale rose.", Status::Mapped,
			"There is no drill action. Mapped to a rack, a kit and one Guard. Fight / hide / flee already runs without the mission.",
			false, F_None, Where::Nowhere, 0.f, RoleGuard, 8.f},
		{"MQ_013", 2, "The Cartography Board",
			"Write down where things are, so the camp does not depend on your memory.",
			{{"Build a Map Board", F_MapBoards, 1}, {"Pin three reports to it", F_ReportsPinned, 3}},
			"Research Cartography first. Walk where nobody has been, come back and press F at the board: what you saw becomes a report you can pin. Scouts bring theirs.",
			"The camp has one map for everybody now, and it no longer depends on your memory.", Status::Works,
			"As designed. The player's own walks give reports too (UQRMapDirector), so nobody needs a scout for it.",
			false, F_WorldMap},
		{"MQ_014", 2, "Micro Improvements",
			"Somebody always knows a quicker way to do it. Let them prove it at the bench.",
			{{"Finish studies in three different fields", F_StudyFamilies, 3}},
			"Research Bench, Studies tab. Each study costs materials and makes one thing a little better for the whole camp.",
			"Three small gains now work for the whole camp.", Status::Works,
			"As designed. Stacking and the level cap already show in the Studies tab.",
			false, F_None},
		{"MQ_015", 2, "Grid in the Dark",
			"The wrecks have wire and magnets in them. Build something that makes power.",
			{{"Build a power source", F_PowerSources, 1}, {"Build a Battery Bank", F_Batteries, 1},
			 {"Run a bench on the grid", F_PoweredBenches, 1}},
			"Research Power Engineering first. Power pieces link within 12 m, and a bench plugs into the nearest one.",
			"The camp has power after dark. Camp morale rose.", Status::Works,
			"Generator, solar or wind counts as the source. A bench counts while it is fully powered.",
			false, F_None, Where::Nowhere, 5.f},
		{"MQ_016", 3, "Not Alone",
			"Yours is not the only camp on this moon.",
			{{"Find another camp", F_CampsFound, 1}},
			"Explore further out. Get within sight of another camp and it is written into your journal. Look before you walk in: some talk, some do not.",
			"You know where one of the other camps is. It is in Places in your journal.", Status::Mapped,
			"Mapped to seeing a camp (within 250 m), which records it in the journal. 'Without starting a fight' is not checked.",
			false, F_WorldCamps},
		{"MQ_017", 3, "Terms of Trust",
			"They've seen your smoke. Somebody has to walk up and speak first.",
			{{"Talk with someone at another camp", F_CampsMet, 1}, {"Help a camp or trade with one, two times", F_CampDealings, 2},
			 {"Win one camp's trust", F_CampsWonOver, 1}},
			"A camp that talks keeps someone at its edge. Press F on them. Food, clean water or medicine they are short of wins trust, and trust opens trade.",
			"One camp trusts you now. They trade with you, and they will not raid you.", Status::Mapped,
			"The sheet's shared route and prisoner exchange do not exist. Mapped to its other two: aid and trade at a camp's gate (QRCampTrade.cpp).",
			false, F_WorldTalkers},
		{"MQ_018", 3, "Occupied Signal",
			"Some of what stands on this moon was not built by anyone from the Meridian.",
			{{"Find a Remnant site and study it", F_RemnantsStudied, 1}, {"Come near one that somebody else holds", F_HeldSeen, 1, F_WorldHeld}},
			"A ring of tall slabs with a pale line of light in each, and something standing in the middle. Walk up to the middle and study it. One of the sites has the capital's flags at its way in. A look from the slabs will do.",
			"The sites are in your journal with whoever holds them, and your researchers have something to work from.", Status::Mapped,
			"Both halves are there: a site studied, and one with a garrison seen (AQRRemnantSite). There is no planning board: the journal and the map say who holds what.",
			false, F_WorldRemnants},
		{"MQ_019", 3, "Extraction, Not Victory",
			"Your researchers want a piece of one on the bench.",
			{{"Get at a garrison's papers, or drive the garrison out", F_HeldDealt, 1, F_WorldHeld}, {"Recover a Remnant Printhead", F_RefPrinthead, 1}},
			"The papers lie in a chest beside the middle. Somebody quiet can have them without a shot. A sleeping site gives up nothing but notes, so wake one: go deep into it, make a noise or bring it power. Study it then, with a slab between you and its eye.",
			"You carried a piece of the Remnant home. It opens the deepest research.", Status::Mapped,
			"Clearing, sneaking in and burning all count for the garrison. Nobody can bargain with it. The printhead is the first relic a site gives that is studied while it is awake (AQRRemnantSite::Study).",
			false, F_WorldRemnants},
		{"MQ_020", 4, "Warm Systems",
			"The first piece only raised more questions. Wake a site again.",
			{{"Recover an Encrypted Core Capsule", F_RefCapsule, 1}},
			"A day after the first study, wake a site and study it again. Leave at once if its light turns red.",
			"You have seen what wakes the sites and what they do awake.", Status::Mapped,
			"Mapped to the second relic from an awake site; surviving an overclock is not asked for (AQRRemnantSite).",
			false, F_WorldRemnants},
		{"MQ_021", 4, "Capital Breadcrumbs",
			"Everybody out here knows a little about the capital. Put it together.",
			{{"Gather three leads on the capital", F_Leads, 3, F_WorldLeads}},
			"An Intel Fragment is a lead. So is a site you studied, a garrison's papers, a camp that trusts you, and one of the capital's posts once you have seen it. The journal lists what you have and what would help.",
			"Three leads lie side by side, and a search area is on your map. Every further lead makes it smaller.", Status::Mapped,
			"The sheet wants three fragments or a leader's clue. Any three leads count here (QRObscuraRules.h), and none is ever lost, so a fragment that was sold cannot stop the story. The posts keep one guard more from then on.",
			false, F_WorldLeads},
		{"MQ_022", 4, "The Human Cost",
			"A camp has failed, and some of its people are walking your way.",
			{{"Meet people who left another camp", F_GroupsCame, 1}, {"Take them in or send them away", F_GroupsAnswered, 1}},
			"They come to the edge of your camp and wait there. Press F to hear them out. They do not wait forever.",
			"You decided who may stay.", Status::Mapped,
			"Accept and refuse are real choices (UQRNeighbourDirector). Escorting them elsewhere and trading custody are left out. The story sends a group itself when no camp has lost one.",
			false, F_WorldCamps, Where::Newcomers},
		{"MQ_023", 4, "Capital Approach",
			"The capital keeps rings of posts around it, and its raids start from there.",
			{{"Put two of the capital's posts out of action", F_PostsDown, 2, F_WorldPosts}},
			"They stand in rings around the capital, and the closer in, the harder. Deal with the guards, press F at the post, then stay close until the work is done.",
			"Two posts are silent. The capital's raids are rarer or smaller for it, and every further post counts.", Status::Mapped,
			"Each post keeps one of the sheet's four systems: relay, holding pen, armory, power tap (QROutpostRules.h). There is no way to bypass one without putting it out of action.",
			false, F_WorldPosts, Where::Post},
		{"MQ_024", 5, "The Long Signal",
			"As far as Earth knows, the ship was lost with everybody on it. Tell them otherwise.",
			{{"Build a Beacon Array", F_Beacons, 1}, {"Keep it on the air for 24 hours", F_SignalHours, 24}},
			"Research Communications Tier 3 first. The array takes 8 kW, all of it. When the power fails the hours run back, and hours you sleep through do not count. Raiders hear it too.",
			"Somebody answered. The council can choose rescue now. Camp morale rose.", Status::Mapped,
			"A Remnant site can be claimed now, but there is no power there for an array, so it is built at camp. Its start-up is a full day on the air, and camps that raid wait half as long between raids meanwhile (QRPowerRules.h). Predators do not react to it.",
			true, F_None, Where::Nowhere, 5.f},
		{"MQ_025", 5, "Escape Hardware",
			"The ship came down in pieces. Three of them, put together right, could go up again.",
			{{"Study the three ship parts at a Research Bench", F_ShipParts, 3}, {"Build the Escape Craft", F_Crafts, 1},
			 {"Fit the three parts into it", F_PartsFitted, 3}},
			"Locked rooms hold them: a Launch Drive in the Engineering Core, a Guidance Core in the Command Bridge, a Cryo Cradle in the MedBay. They are heavy, so take a sled, and raiders want them too. Flight Engineering Tier 3 then opens the craft in build mode.",
			"One craft stands ready, with room for one. The council can choose escape now. Camp morale rose.", Status::Mapped,
			"The parts lie in wrecks alone: there is no Remnant Manufacturing Cell. Studying does not use them up, the craft does (AQREscapeCraft). Camps that raid wait half as long between raids while a part lies in camp or the craft stands unfinished (QREscapeRules.h). The parts are bulky, but nothing breaks them.",
			true, F_None, Where::Nowhere, 5.f},
		{"MQ_ROOT", 5, "Root Cause",
			"The sites answer to steps, noise, power and blood. Whatever does the answering is still running, under all of them.",
			{{"Find the capital, Obscura", F_Capital, 1}, {"Learn one way the sites answer", F_RootKnown, QRRoot::Steps},
			 {"A relay of yours at a Remnant site", F_OwnRelays, 1}},
			"Any one of three will do: study sites four times while they are awake, push them until they run away with themselves three times, or calm them four times with words or a stabilizer. What is known of the way to Obscura is in the journal (K), under Story.",
			"The colony knows enough to try. The council can choose to go to the root of it now. Camp morale rose.", Status::Added,
			"The master design's fourth ending: investigate Remnant sites deeply enough to understand, provoke or quiet the moon's system. The counts are ours (QRRootCauseRules.h). A world without a capital, or with every site burned out, does not show it.",
			true, F_WorldRoot, Where::Nowhere, 5.f},
		{"MQ_026", 5, "Permanent Foothold",
			"Nobody is coming soon. Get the camp to where it can look after itself.",
			{{"Five days of food in the depots", F_FoodDays, 5}, {"A power grid that is running", F_LiveGrid, 1},
			 {"A stocked weapon rack", F_RackKits, 1}, {"Camp morale at 60 or better", F_Morale, 60},
			 {"Six survivors in camp", F_Recruits, 6, F_WorldSurvivors}},
			"All five must be true at the same time. Your leaders tell you what is short.",
			"The camp can look after itself. Camp morale rose.", Status::Mapped,
			"Faction treaties are left out: trust with other camps is its own chapter. Food, power, defence, morale and people are read from the colony, all at once.",
			true, F_None, Where::Nowhere, 5.f},
		{"MQ_027", 5, "The Last Council",
			"The camp is standing. Sit down together and settle what happens next.",
			{{"Decide the colony's course", F_Committed, 1}},
			"Open the journal (K), choose Story, then The Last Council. A course the camp has not earned says what is missing, and stays open until you choose.",
			"The colony has chosen its course.", Status::Mapped,
			"There is no debate scene. The choice is made on the journal's council page. Any one of the four chapters before it opens the council; each opens its own course.",
			false, F_None, Where::Nowhere, 5.f},
		{"MQ_ROOT_HOLD", 5, "All at Once",
			"Hold enough sites at the same moment, and all of it has to answer.",
			{{"Decide how to go about it", F_RootWay, 1}, {"Sites with your relay and the right part in it", F_RootReady, QRRoot::MostSites, F_RootNeed},
			 {"Begin it in the middle of one of them", F_RootBegun, 1}, {"Hours held together", F_RootHeld, 24, F_RootHours}},
			"Open the journal (K), choose Story, then All at Once.",
			"All the sites answered, in the same moment. Camp morale rose.", Status::Added,
			"Only after the council chose Root Cause. Three ways to do it, people posted at the relays, the capital's people and a storm at the same time (QRRootCauseRules.h, QRRootCause.cpp). When it goes wrong it can be tried again after a day and a half. When no site is left to do it with, the chapter is left out.",
			true, F_RootOpen, Where::Nowhere, 10.f},
		{"MQ_028", 5, "Hold Until Dawn",
			"It's decided. Now there is a night to get through.",
			{{"Keep the camp alive until the next dawn", F_DawnsHeld, 1}},
			"Stay close to camp tonight. Keep the fire fed and the weapon rack stocked.",
			"Dawn. The camp held.", Status::Mapped,
			"On the first night after the choice a storm comes at dusk and the nearest camp with a reason to raid sends people (QRLastNightRules.h); a colony at peace with everybody has only the storm. The mission is the next dawn after the choice, for rescue one with the beacon on the air, for escape one with somebody at the craft (DawnCounts).",
			false, F_None},
		{"MQ_029", 6, "What We Built",
			"Somebody has been writing it all down.",
			{{"The colony's record is written", F_Reported, 1}},
			"",
			"The record is in your journal (K), under Story. The colony goes on.", Status::Works,
			"Written from the world as it stands. No new-game modifiers exist, so nothing else is granted.",
			false, F_None},
	}};

	inline constexpr int Count = int(Table.size());
	using Mask = unsigned long long;      // bit i = Table[i]
	constexpr Mask Bit(int Index) { return Mask(1) << Index; }

	constexpr int Find(std::string_view Id)
	{
		for (int I = 0; I < Count; ++I) if (Id == Table[I].Id) return I;
		return -1;
	}
	// Four ways lead to the council: a signal, a craft, the Remnant sites, or a
	// camp that can last. Any one of them opens it. The others can still be
	// finished until the council has chosen, and none of them has to come first.
	inline constexpr int FirstWay = Find("MQ_024"), LastWay = Find("MQ_026"), Council = Find("MQ_027");
	inline constexpr int RootWay = Find("MQ_ROOT"), RootHold = Find("MQ_ROOT_HOLD"), LastNight = Find("MQ_028");
	inline constexpr int WayCount = LastWay - FirstWay + 1;
	inline constexpr Mask AllWays = Bit(Council) - Bit(FirstWay);
	static_assert(FirstWay >= 0 && LastWay == FirstWay + 3 && Council == LastWay + 1);
	static_assert(RootWay > FirstWay && RootWay < LastWay && RootHold > Council && LastNight > RootHold);
	static_assert(Count < 64);
	constexpr bool IsWay(int Index) { return Index >= FirstWay && Index <= LastWay; }

	constexpr int LineCount(const Row& R)
	{
		int N = 0;
		for (const Line& L : R.Lines) if (L.Text) ++N;
		return N;
	}
	constexpr bool Playable(const Row& R) { return R.State != Status::NotYet; }

	// Whole days of food. With nobody in camp to feed, any food in the depots
	// will do: it cannot be divided by nobody.
	constexpr int FoodDays(double Days, int Mouths, int Food)
	{
		return Mouths > 0 ? int(Days) : Food > 0 ? 99 : 0;
	}
	// How many leads to the capital (QRObscuraRules.h) this world can still give.
	// Every world with wrecks holds three fragments in rooms of its own
	// (QRWreckRules.h).
	constexpr int LeadsInWorld(int Held, bool bWrecks, int Posts, int Talkers, int Sites)
	{
		const auto Most = [](QRObscura::EClue K, int N) { return std::min(N, QRObscura::Clues[int(K)].Most); };
		return std::max(Held, (bWrecks ? 3 : 0) + Most(QRObscura::EClue::Posts, Posts) + Most(QRObscura::EClue::Camps, Talkers)
			+ Most(QRObscura::EClue::Sites, Sites));
	}

	// What a line asks for in this world.
	constexpr int Target(const Line& L, const Facts& World)
	{
		return L.Cap == F_None ? L.Target : std::min(L.Target, std::max(World[L.Cap], 0));
	}
	constexpr bool LineMet(const Line& L, const Facts& World) { return World[L.What] >= Target(L, World); }

	// Lines met now are added to the ones remembered. A mission whose lines
	// must hold together remembers nothing.
	constexpr unsigned Latch(const Row& R, const Facts& World, unsigned Remembered)
	{
		unsigned Bits = R.Together ? 0u : Remembered;
		for (int I = 0; I < LineCount(R); ++I)
			if (LineMet(R.Lines[I], World)) Bits |= 1u << I;
		return Bits;
	}
	constexpr bool Done(const Row& R, unsigned Bits) { return Bits == (1u << LineCount(R)) - 1u; }

	// The world has nothing for this mission to be about.
	constexpr bool Absent(const Row& R, const Facts& World) { return R.Needs != F_None && World[R.Needs] <= 0; }

	// Which of the ways to show: the furthest of those somebody has begun. The
	// camp itself is always under way, so it is the last answer.
	constexpr int WayToShow(Mask Skipped, const Facts& World)
	{
		int Best = LastWay, BestMet = 0, BestOf = 1;
		for (int I = FirstWay; I < LastWay; ++I)
		{
			if (!Playable(Table[I]) || (Skipped & Bit(I)) || Absent(Table[I], World)) continue;
			const int All = LineCount(Table[I]);
			int Met = 0;
			for (int L = 0; L < All; ++L) if (LineMet(Table[I].Lines[L], World)) ++Met;
			if (Met * BestOf > BestMet * All) { Best = I; BestMet = Met; BestOf = All; }
		}
		return Best;
	}

	// The mission to show: the first playable one neither finished nor
	// skipped. -1 when the story is over.
	constexpr int Current(Mask Finished, Mask Skipped, const Facts& World)
	{
		for (int I = 0; I < Count; ++I)
		{
			if (!Playable(Table[I]) || ((Finished | Skipped) & Bit(I))) continue;
			if (!IsWay(I)) return I;
			if (!(Finished & AllWays)) return WayToShow(Skipped, World);
		}
		return -1;
	}

	// A way that can be worked on: the story has come this far, the world has
	// what it is about, and the council has not chosen.
	constexpr bool WayOpen(int Way, int Shown, Mask Finished, Mask Skipped, const Facts& World)
	{
		return IsWay(Way) && (IsWay(Shown) || Shown == Council) && Playable(Table[Way]) && !((Finished | Skipped) & Bit(Way))
			&& !Absent(Table[Way], World);
	}

	struct Step
	{
		int Mission = -1;       // current after this step
		int Completed = -1;     // finished by this step
		unsigned Lines = 0;     // remembered lines of Mission
	};

	// The mission to show, with those left out that this world has nothing for.
	constexpr int Next(Mask Finished, Mask& Skipped, const Facts& World)
	{
		int Now = Current(Finished, Skipped, World);
		while (Now >= 0 && Absent(Table[Now], World))
		{
			Skipped |= Bit(Now);
			Now = Current(Finished, Skipped, World);
		}
		return Now;
	}

	// One look at the world. At most one mission completes per look, so
	// each gets its own toast; missions the world cannot offer are skipped
	// without one.
	constexpr Step Advance(Mask& Finished, Mask& Skipped, unsigned Remembered, const Facts& World)
	{
		Step Out;
		// Once the course is chosen nothing before the council opens again:
		// neither the ways not taken, nor chapters an older save never had.
		if (World[F_Committed]) Skipped |= ~Finished & (Bit(Council) - 1u);
		// Who has gone one of the ways to its end stands at the council. A
		// chapter added before it since does not call them back.
		if (Finished & AllWays) Skipped |= ~Finished & (Bit(FirstWay) - 1u);
		const int Was = Current(Finished, Skipped, World), Now = Next(Finished, Skipped, World);
		if (Now != Was) Remembered = 0;
		if (Now < 0) return Out;
		// The ways are looked at together, whichever of them is shown.
		int Ready = -1;
		for (int I = FirstWay; I <= LastWay && Ready < 0; ++I)
			if (WayOpen(I, Now, Finished, Skipped, World) && Done(Table[I], Latch(Table[I], World, 0u))) Ready = I;
		const unsigned Bits = Latch(Table[Now], World, Remembered);
		if (Ready < 0 && Done(Table[Now], Bits)) Ready = Now;
		if (Ready >= 0)
		{
			Finished |= Bit(Ready);
			Out.Completed = Ready;
			Out.Mission = Next(Finished, Skipped, World);
			return Out;
		}
		Out.Mission = Now;
		Out.Lines = Bits;
		return Out;
	}

	// A save from before the story, or a world whose story record was lost:
	// walk the chain without toasts or rewards to where the world already is.
	constexpr int Join(Mask& Finished, Mask& Skipped, const Facts& World)
	{
		for (int Guard = 0; Guard < Count; ++Guard)
			if (Advance(Finished, Skipped, 0, World).Completed < 0) break;
		return Current(Finished, Skipped, World);
	}

	// "2 / 4", or empty for a yes-or-no line.
	inline std::string Readout(const Line& L, const Facts& World)
	{
		const int Want = Target(L, World);
		if (Want <= 1) return std::string();
		return std::to_string(std::clamp(World[L.What], 0, Want)) + " / " + std::to_string(Want);
	}

	// The player has no compass, so a direction is given from where they
	// are facing. Degrees clockwise from straight ahead.
	constexpr const char* Side(double Degrees)
	{
		while (Degrees < 0.) Degrees += 360.;
		while (Degrees >= 360.) Degrees -= 360.;
		const int Slice = int((Degrees + 22.5) / 45.) % 8;
		constexpr const char* Words[] = { "ahead of you", "ahead and to your right", "to your right",
			"behind you and to your right", "behind you", "behind you and to your left", "to your left",
			"ahead and to your left" };
		return Words[Slice];
	}
	// Rounded the way a person would say it.
	constexpr int RoundMetres(double Metres)
	{
		const int Unit = Metres < 100. ? 10 : Metres < 1000. ? 50 : 100;
		return std::max(Unit, int((Metres + Unit / 2.) / Unit) * Unit);
	}
	// Dx, Dy to the place; FacingX, FacingY the way the player looks. Unreal
	// axes: with X forward, +Y is to the right.
	inline std::string Direction(double Dx, double Dy, double FacingX, double FacingY)
	{
		const double Metres = std::sqrt(Dx * Dx + Dy * Dy) / 100.;
		if (Metres < 15.) return "right here";
		const double Turn = (std::atan2(Dy, Dx) - std::atan2(FacingY, FacingX)) * 180. / 3.14159265358979323846;
		return std::string(Side(Turn)) + ", about " + std::to_string(RoundMetres(Metres)) + " m";
	}

	// ── The ending ───────────────────────────────────────────────
	enum class Ending : unsigned char { None, Rescue, Escape, Settlement, RootCause, Count };

	// Whether the council may choose it, and if not, why, in words. Each
	// course is earned by its own chapter.
	constexpr const char* EndingBlock(Ending Path, Mask Finished)
	{
		if (Path == Ending::Settlement) return Finished & Bit(Find("MQ_026")) ? nullptr :
			"Not yet. The camp can't look after itself. Permanent Foothold, under Story, says what is short.";
		if (Path == Ending::Rescue) return Finished & Bit(Find("MQ_024")) ? nullptr :
			"Not yet. Nobody beyond this moon has heard you. A Beacon Array on the air for a full day would change that.";
		if (Path == Ending::Escape) return Finished & Bit(Find("MQ_025")) ? nullptr :
			"Not yet. Nothing in the yard could leave this moon. Escape Hardware, under Story, says what it takes.";
		if (Path == Ending::RootCause) return Finished & Bit(RootWay) ? nullptr :
			"Not yet. Nobody here knows enough about the Remnant sites to dare it. Root Cause, under Story, says what is missing.";
		return "Not a course.";
	}
	constexpr const char* EndingName(Ending Path)
	{
		return Path == Ending::Settlement ? "Stay and settle" : Path == Ending::Rescue ? "Signal for rescue" :
			Path == Ending::Escape ? "Build a way off" : Path == Ending::RootCause ? "Go to the root of it" : "Undecided";
	}
	// On the council's card: what the choice means, said before it is made.
	constexpr const char* EndingPromise(Ending Path)
	{
		return Path == Ending::Settlement ? "Make this moon home. The camp you built is the colony." :
			Path == Ending::Rescue ? "Keep the beacon on the air through the coming night so they can find you, and hold the camp until they come." :
			Path == Ending::Escape ? "The craft has room for one, asleep, and for the record of this camp. It is fuelled in the coming night. Everyone else stays, and the camp goes on." :
			Path == Ending::RootCause ? "Take hold of the Remnant sites, several at once, and understand, provoke or quiet what is behind them. How is decided afterwards. It takes people, parts and some bad hours, and it can go wrong and be tried again." : "";
	}
	// The council's answer when it has chosen.
	constexpr const char* EndingDecided(Ending Path)
	{
		return Path == Ending::Settlement ? "It is decided. The colony stays." :
			Path == Ending::Rescue ? "It is decided. The colony holds on until they come." :
			Path == Ending::Escape ? "It is decided. One will go, and carry word of everyone who stays." :
			Path == Ending::RootCause ? "It is decided. The colony goes to the root of it. How is up to you: All at Once, under Story." : "It is decided.";
	}

	// The night after the choice (MQ_028). Settling asks only for a dawn, and so
	// does Root Cause, once its undertaking is done; the others also for the
	// thing they hang on (the beacon on the air, somebody at the craft while it
	// is fuelled), or the next dawn is tried.
	constexpr bool DawnCounts(Ending Path, bool bTended)
	{
		return Path == Ending::Rescue || Path == Ending::Escape ? bTended : Path != Ending::None;
	}
	constexpr const char* DawnMissed(Ending Path)
	{
		return Path == Ending::Rescue ? "Dawn came and the beacon was silent. Keep it on the air through the next night." :
			Path == Ending::Escape ? "Dawn came and nobody was at the Escape Craft. Fuelling takes another night: be near it when the sun comes up." : "";
	}
	// Added to that chapter's hint.
	constexpr const char* HoldHint(Ending Path)
	{
		return Path == Ending::Rescue ? "The Beacon Array has to be on the air when the sun comes up. Solar panels will not carry it through the night." :
			Path == Ending::Escape ? "The Escape Craft is fuelled tonight. Somebody has to be within 60 m of it when the sun comes up, and raiders see the lights." : "";
	}

	// Everything the record is written from. Filled from the live world.
	struct Outcome
	{
		Ending Path = Ending::None;
		int Day = 1;
		std::vector<std::string> Living, Lost, Leaders;    // names; a leader as "Name, Team"
		int CampsFound = 0, CampsLeaderless = 0, CampsInWorld = 0;
		int Species = 0, Places = 0, Remnants = 0, Projects = 0, Parts = 0;
		int MissionsDone = 0, Chapters = SheetRows;
		int Way = 0, Tries = 0;             // Root Cause: QRRoot::EWay (0 = no site was left) and how often it went wrong first
		int CapitalDay = 0;                 // the day Obscura was found, 0 = never
		int Imrie = 0, ImrieDay = 0;          // QRCampHome::Fate: 1 dead, 2 held, 3 on terms
		int Relays = 0, SitesBurned = 0;    // Remnant sites, as they are now
	};

	inline std::string Names(const std::vector<std::string>& List, size_t Most = 8)
	{
		std::string Out;
		for (size_t I = 0; I < List.size() && I < Most; ++I) Out += (I ? ", " : "") + List[I];
		if (List.size() > Most) Out += " and " + std::to_string(List.size() - Most) + " more";
		return Out;
	}
	inline std::string Plural(int N, const char* One, const char* Many)
	{
		return std::to_string(N) + " " + (N == 1 ? One : Many);
	}

	// Plain sentences, one per line. Nothing here is invented: a line whose
	// numbers are all zero says so or is left out.
	inline std::vector<std::string> Report(const Outcome& O)
	{
		std::vector<std::string> Out;
		Out.push_back("Day " + std::to_string(std::max(O.Day, 1)) + ". The colony chose: " +
			(O.Path == Ending::Settlement ? "to stay and settle." : O.Path == Ending::Rescue ? "to signal for rescue." :
			 O.Path == Ending::Escape ? "to build a way off." : O.Path == Ending::RootCause ? "to go to the root of it." : "nothing yet."));
		if (O.Path == Ending::Rescue)
			Out.push_back("The signal was heard. A ship has the camp's position and will come when this moon can next be reached. There will not be room for everyone.");
		if (O.Path == Ending::Escape)
			Out.push_back("The Escape Craft stands fuelled in the yard. It lifts when the way home opens, with one sleeper and the record of this camp. Everyone else stays, and nobody here will learn whether it arrived.");
		if (O.Path == Ending::RootCause)
		{
			for (const char* Seen : QRRoot::Closing[O.Way > 0 && O.Way < int(QRRoot::EWay::Count) ? O.Way : 0])
				if (*Seen) Out.push_back(Seen);
			if (O.Way > 0 && O.Tries > 0) Out.push_back("It went wrong " + (O.Tries == 1 ? std::string("once") : std::to_string(O.Tries) + " times") + " before it worked.");
		}
		Out.push_back(O.Living.empty() ? std::string("Nobody else lives in the camp. You held it alone.")
			: Plural(int(O.Living.size()), "survivor lives", "survivors live") + " in the camp: " + Names(O.Living) + ".");
		Out.push_back(O.Lost.empty() ? std::string("Nobody who joined the camp was lost.")
			: Plural(int(O.Lost.size()), "was lost", "were lost") + ": " + Names(O.Lost) + ".");
		Out.push_back(O.Leaders.empty() ? std::string("No one holds an office. The camp answers to you.")
			: "The camp is led by " + Names(O.Leaders) + ".");
		if (O.CampsInWorld > 0)
		{
			std::string Camps = O.CampsFound <= 0 ? std::string("You never found another camp.")
				: "You found " + Plural(O.CampsFound, "other camp", "other camps") + ".";
			if (O.CampsLeaderless > 0) Camps += " " + Plural(O.CampsLeaderless, "camp has", "camps have") + " lost their leader.";
			Out.push_back(Camps);
		}
		if (O.CapitalDay > 0) Out.push_back("On day " + std::to_string(O.CapitalDay) + " you stood before Obscura, where the raids come from.");
		if (O.Imrie > 0 && O.ImrieDay > 0)
		{
			const std::string Day = std::to_string(O.ImrieDay);
			Out.push_back(O.Imrie == 1 ? "On day " + Day + " " QR_DIRECTOR " was killed." :
				O.Imrie == 2 ? QR_DIRECTOR " has been a prisoner in your camp since day " + Day + "." :
				"On day " + Day + " " QR_DIRECTOR " agreed to leave the colony alone, and he has.");
		}
		if (O.Relays > 0 || O.SitesBurned > 0)
			Out.push_back((O.Relays > 0 ? "Your relay runs at " + Plural(O.Relays, "Remnant site", "Remnant sites") + "." : std::string())
				+ (O.Relays > 0 && O.SitesBurned > 0 ? " " : "")
				+ (O.SitesBurned > 0 ? Plural(O.SitesBurned, "Remnant site is", "Remnant sites are") + " burned out." : std::string()));
		Out.push_back("In the journal: " + Plural(O.Species, "living thing", "living things") + " studied, " +
			Plural(O.Places, "place", "places") + " recorded, " + Plural(O.Remnants, "Remnant record", "Remnant records") + ".");
		Out.push_back("At the benches: " + Plural(O.Projects, "research project", "research projects") + " finished, " +
			Plural(O.Parts, "recovered part", "recovered parts") + " understood.");
		Out.push_back("The story so far: " + std::to_string(O.MissionsDone) + " of " + std::to_string(O.Chapters) + " chapters.");
		return Out;
	}
	// Under the record, in the journal.
	constexpr const char* ReportFooter(Ending Path)
	{
		return Path == Ending::Rescue ? "Written on the morning the beacon had carried through the night. The colony goes on." :
			Path == Ending::Escape ? "Written on the morning the Escape Craft was fuelled and ready. The colony goes on." :
			"Written on the morning the camp held. The colony goes on.";
	}
}
