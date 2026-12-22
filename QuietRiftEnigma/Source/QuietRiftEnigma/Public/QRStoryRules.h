#pragma once

// The main questline (MQ_000 .. MQ_029), engine-free. The thirty rows live
// in code so a guest and a packaged build have the words without an import;
// Tools/Tests/story_rules.cpp checks ids, order, act and title against
// DT_MissionsMainQuestline.csv and plays the chain to the ending.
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

namespace QRStory
{
	// What the world is asked. Every entry has one branch in
	// UQRStoryDirector::ReadFacts and nowhere else.
	enum Fact : int
	{
		F_None = 0,
		F_OnSurface,        // the host stands in the world, the wake card is gone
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
		F_RemnantsStudied,  // Remnant pages in the journal
		F_RefPrinthead,     // REF_REMNANT_PRINTHEAD understood
		F_RefCapsule,       // REF_ENCRYPTED_CORE_CAPSULE understood
		F_Intel,            // Intel Fragments in packs and depots
		F_FoodDays,         // whole days of depot food
		F_Morale,           // colony morale 0..100
		F_LiveGrid,         // power pieces delivering right now
		F_Committed,        // the council's course is chosen
		F_DawnsHeld,        // dawns since that choice
		F_Reported,         // the outcome record is written
		F_WorldSurvivors,   // living survivors in the world, joined or not
		F_WorldCamps,       // other camps that exist in this world
		F_WorldRemnants,    // Remnant sites that exist in this world
		F_Count
	};
	using Facts = std::array<int, F_Count>;

	enum class Status : unsigned char
	{
		Works,      // the objective is what the design says
		Mapped,     // the design names something the game lacks; mapped to the closest real thing
		NotYet,     // cannot be played with today's systems; left out of the chain
	};

	// Where a hint may point. Only places the player would know about.
	enum class Where : unsigned char { Nowhere, Survivor, OwnCamp };

	struct Line
	{
		const char* Text = nullptr;
		Fact What = F_None;
		int Target = 0;
		// The target can never be more than this fact (people who do not
		// exist cannot be recruited). F_None = no cap.
		Fact Cap = F_None;
	};

	struct Row
	{
		const char* Id;
		int Act;                // 0..5, 6 = epilogue
		const char* Title;
		const char* Story;      // why, in the journal
		Line Lines[5];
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

	inline constexpr std::array<Row, 30> Table{{
		{"MQ_000", 0, "Cryo Wake",
			"You are out of the cradle and under an open sky.",
			{{"Reach daylight", F_OnSurface, 1}},
			"", "", Status::Works,
			"The wake beside cradle 614 plays first; this completes when its card is gone and the player can move.",
			false, F_None, Where::Nowhere, 0.f, 0, 0.f, 0.f, true},
		{"MQ_001", 0, "The First Safe Pocket",
			"Nights are cold here. Make one place that is yours before dark.",
			{{"Stand under a shelter you built", F_Shelter, 1}, {"Light a cookfire to mark the camp", F_Fire, 1},
			 {"Eat a cooked meal", F_Meal, 1}},
			"Press B to build. Sticks, stone and fiber lie around the crash clearing.",
			"The camp is a place people can find. Camp morale rose.", Status::Mapped,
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
			"Nothing in this camp comes from nowhere. Benches and builders draw from the depots near them.",
			{{"Timber in a depot", F_DepotLogs, 4}, {"Stone in a depot", F_DepotStone, 4},
			 {"Food in a depot", F_DepotFood, 2}, {"Scrap metal in a depot", F_DepotScrap, 2}},
			"Press F at a depot to store what you carry. Build more depots with B where the work is.",
			"The crew can see what the camp holds. Camp morale rose.", Status::Mapped,
			"The game has one depot kind, not Log Yard / Stone Pile / Pantry / Scrap Heap. Mapped to the four kinds of stock in any depot. Station pull from depots already works without the mission.",
			false, F_None, Where::Nowhere, 5.f},
		{"MQ_006", 1, "A Place for Work",
			"Hands can only make so much. The camp needs a bench.",
			{{"Have a Camp Workbench", F_Workbench, 1}, {"Make something at it", F_BenchCrafts, 1}},
			"Press F at the workbench and queue a recipe. It takes materials from your pack and from depots in reach.",
			"The camp can make and mend its own gear. Camp morale rose.", Status::Mapped,
			"No repair kit recipe exists at the Camp Workbench (RCP_REPAIR_KIT is named by TN_BASIC_TOOLING but has no row). Mapped to the first item finished at a Camp Workbench.",
			false, F_None, Where::Nowhere, 2.f},
		{"MQ_007", 1, "Names on the Board",
			"A crowd is not a crew. Give people work, and give one of them the say.",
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
			"Metal and fired clay are the difference between a camp and a workshop.",
			{{"Build an Anvil Forge", F_Forge, 1}, {"Build a Kiln Furnace", F_Kiln, 1}},
			"Both need research first. The Research Bench lists what each project wants, including a part you must find in the wrecks.",
			"The camp works metal and clay now. The builders stand taller.", Status::Works,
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
			"The camp knows where to run when the alarm sounds. The guards stand taller.", Status::Mapped,
			"There is no drill action. Mapped to a rack, a kit and one Guard. Fight / hide / flee already runs without the mission.",
			false, F_None, Where::Nowhere, 0.f, RoleGuard, 8.f},
		{"MQ_013", 2, "The Cartography Board",
			"Write down where things are, so the camp does not depend on your memory.",
			{{"Record three places in your journal", F_Places, 3}},
			"Walk up to wrecks, ruins and other landmarks. Each one you reach is written into Places in the journal (K).",
			"Your journal holds a map in words. Places lists what you found.", Status::Mapped,
			"There is no cartography board to build. The journal's Places section was empty; the story director now fills it when a player reaches a wreck, landmark, Remnant site or camp, and that is the board.",
			false, F_None},
		{"MQ_014", 2, "Micro Improvements",
			"Small gains, kept, add up.",
			{{"Finish studies in three different fields", F_StudyFamilies, 3}},
			"Research Bench, Studies tab. Each study costs materials and makes one thing a little better for the whole camp.",
			"Three small gains now work for the whole camp.", Status::Works,
			"As designed. Stacking and the level cap already show in the Studies tab.",
			false, F_None},
		{"MQ_015", 2, "Grid in the Dark",
			"Nobody is going to hand you a generator. Build one.",
			{{"Build a power source", F_PowerSources, 1}, {"Build a Battery Bank", F_Batteries, 1},
			 {"Run a bench on the grid", F_PoweredBenches, 1}},
			"Research Power Engineering first. Power pieces link within 12 m, and a bench plugs into the nearest one.",
			"The camp has power after dark. Camp morale rose.", Status::Works,
			"Generator, solar or wind counts as the source. A bench counts while it is fully powered.",
			false, F_None, Where::Nowhere, 5.f},
		{"MQ_016", 3, "Not Alone",
			"Yours is not the only camp on this moon.",
			{{"Find another camp", F_CampsFound, 1}},
			"Explore further out. Get within sight of another camp and it is written into your journal. Keep your distance: you do not know them yet.",
			"You know where one of the other camps is. It is in Places in your journal.", Status::Mapped,
			"There is no diplomacy screen and every camp raids. Mapped to seeing a camp (within 250 m), which records it in the journal. 'Without starting a fight' is not checked.",
			false, F_WorldCamps},
		{"MQ_017", 3, "Terms of Trust",
			"", {}, "", "", Status::NotYet,
			"Nothing in the game changes a camp's trust: UQRFactionComponent::ModifyTrust has no caller, and there is no trade, prisoner or aid action."},
		{"MQ_018", 3, "Occupied Signal",
			"Some of what stands on this moon was not built by anyone from the Meridian.",
			{{"Find a Remnant site and study it", F_RemnantsStudied, 1}},
			"Remnant structures look like nothing from the ship. Walk up to one and study it.",
			"The site is in your journal, and your researchers have something to work from.", Status::Mapped,
			"Remnant sites have no garrison and no ControlState. Mapped to the first study of any Remnant site.",
			false, F_WorldRemnants},
		{"MQ_019", 3, "Extraction, Not Victory",
			"Knowing a site is there is not enough. Bring a piece of it home.",
			{{"Recover a Remnant Printhead", F_RefPrinthead, 1}},
			"A sleeping site gives up nothing. Remnant research at the bench wakes the sites. Study one while it is awake.",
			"You carried a piece of the Remnant home. It opens the deepest research.", Status::Mapped,
			"Sites cannot be cleared, bargained for or sabotaged. Mapped to the first relic an Active site yields (AQRRemnantSite::TryStudy), which needs TN_REMNANT_INTERFACE_T2.",
			false, F_WorldRemnants},
		{"MQ_020", 4, "Warm Systems",
			"The sites are awake because of what you learned. Find out what that means.",
			{{"Recover an Encrypted Core Capsule", F_RefCapsule, 1}},
			"Go back to an awake site once it has settled and study it again. Leave at once if its light turns red.",
			"You have seen what wakes the sites and what they do awake.", Status::Mapped,
			"Sites wake from research (QRWorldGenSpawner), not from power or noise, and there is no escalation event to survive. Mapped to the second relic from an awake site.",
			false, F_WorldRemnants},
		{"MQ_021", 4, "Capital Breadcrumbs",
			"Scraps of other people's records are scattered through the wrecks. Together they may say something.",
			{{"Hold three Intel Fragments", F_Intel, 3}},
			"Fragments turn up in wreck sections. Keep them in your pack or in a depot.",
			"Three fragments lie side by side for the first time.", Status::Mapped,
			"Intel Fragments exist as loot but nothing reads them, and there is no map to show a search region on. Mapped to holding three. No region is revealed.",
			false, F_None},
		{"MQ_022", 4, "The Human Cost",
			"", {}, "", "", Status::NotYet,
			"No refugee group, custody or camp collapse exists."},
		{"MQ_023", 4, "Capital Approach",
			"", {}, "", "", Status::NotYet,
			"AQRSatelliteOutpost is never spawned by worldgen and SetDestroyed has no caller."},
		{"MQ_024", 5, "The Long Signal",
			"", {}, "", "", Status::NotYet,
			"No beacon piece and no startup event. TN_COMMS_T3 unlocks nothing that can be built."},
		{"MQ_025", 5, "Escape Hardware",
			"", {}, "", "", Status::NotYet,
			"No launch, guidance or cryopod reference component exists in DT_ReferenceComponents."},
		{"MQ_026", 5, "Permanent Foothold",
			"No one is coming soon. Make this a place that lasts.",
			{{"Five days of food in the depots", F_FoodDays, 5}, {"A power grid that is running", F_LiveGrid, 1},
			 {"A stocked weapon rack", F_RackKits, 1}, {"Camp morale at 60 or better", F_Morale, 60},
			 {"Six survivors in camp", F_Recruits, 6, F_WorldSurvivors}},
			"All five must be true at the same time. Your leaders tell you what is short.",
			"The camp can carry itself. Camp morale rose.", Status::Mapped,
			"Faction treaties do not exist and are left out. Food, power, defence, morale and people are read from the colony, all at once.",
			true, F_None, Where::Nowhere, 5.f},
		{"MQ_027", 5, "The Last Council",
			"The camp can last. Now it has to decide what it is for.",
			{{"Decide the colony's course", F_Committed, 1}},
			"Open the journal (K), choose Story, then The Last Council. Only a course the camp can really follow is offered.",
			"The colony has chosen to stay.", Status::Mapped,
			"There is no debate scene. The choice is made on the journal's council page. Only settlement can be chosen today; rescue and escape say what is missing.",
			false, F_None, Where::Nowhere, 5.f},
		{"MQ_028", 5, "Hold Until Dawn",
			"A choice only counts if you are still here in the morning.",
			{{"Keep the camp alive until the next dawn", F_DawnsHeld, 1}},
			"Stay close to camp tonight. Keep the fire fed and the weapon rack stocked.",
			"Dawn. The camp held.", Status::Mapped,
			"No final event is scripted and none was added. Camps raid on their own clock; the mission is the next dawn after the choice.",
			false, F_None},
		{"MQ_029", 6, "What We Built",
			"This is the record of what the colony became.",
			{{"The colony's record is written", F_Reported, 1}},
			"",
			"The record is in your journal (K), under Story. The colony goes on.", Status::Works,
			"Written from the world as it stands. No new-game modifiers exist, so nothing else is granted.",
			false, F_None},
	}};

	inline constexpr int Count = int(Table.size());
	using Mask = unsigned int;            // bit i = Table[i]
	constexpr Mask Bit(int Index) { return Mask(1) << Index; }

	constexpr int Find(std::string_view Id)
	{
		for (int I = 0; I < Count; ++I) if (Id == Table[I].Id) return I;
		return -1;
	}
	constexpr int LineCount(const Row& R)
	{
		int N = 0;
		for (const Line& L : R.Lines) if (L.Text) ++N;
		return N;
	}
	constexpr bool Playable(const Row& R) { return R.State != Status::NotYet; }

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

	// The mission to show: the first playable one neither finished nor
	// skipped. -1 when the story is over.
	constexpr int Current(Mask Finished, Mask Skipped)
	{
		for (int I = 0; I < Count; ++I)
			if (Playable(Table[I]) && !((Finished | Skipped) & Bit(I))) return I;
		return -1;
	}

	struct Step
	{
		int Mission = -1;       // current after this step
		int Completed = -1;     // finished by this step
		unsigned Lines = 0;     // remembered lines of Mission
	};

	// One look at the world. At most one mission completes per look, so
	// each gets its own toast; missions the world cannot offer are skipped
	// without one.
	constexpr Step Advance(Mask& Finished, Mask& Skipped, unsigned Remembered, const Facts& World)
	{
		Step Out;
		int Now = Current(Finished, Skipped);
		while (Now >= 0 && Absent(Table[Now], World))
		{
			Skipped |= Bit(Now);
			Remembered = 0;
			Now = Current(Finished, Skipped);
		}
		if (Now < 0) return Out;
		const unsigned Bits = Latch(Table[Now], World, Remembered);
		if (Done(Table[Now], Bits))
		{
			Finished |= Bit(Now);
			Out.Completed = Now;
			Out.Mission = Current(Finished, Skipped);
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
		return Current(Finished, Skipped);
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
	enum class Ending : unsigned char { None, Rescue, Escape, Settlement };

	// Whether the council may choose it today, and if not, why, in words.
	constexpr const char* EndingBlock(Ending Path)
	{
		return Path == Ending::Settlement ? nullptr :
			Path == Ending::Rescue ? "Not within reach. The camp has no beacon that could carry that far." :
			Path == Ending::Escape ? "Not within reach. Nothing recovered so far could lift a craft off this moon." :
			"Not a course.";
	}
	constexpr const char* EndingName(Ending Path)
	{
		return Path == Ending::Settlement ? "Stay and settle" : Path == Ending::Rescue ? "Signal for rescue" :
			Path == Ending::Escape ? "Build a way off" : "Undecided";
	}

	// Everything the record is written from. Filled from the live world.
	struct Outcome
	{
		Ending Path = Ending::None;
		int Day = 1;
		std::vector<std::string> Living, Lost, Leaders;    // names; a leader as "Name, Team"
		int CampsFound = 0, CampsLeaderless = 0, CampsInWorld = 0;
		int Species = 0, Places = 0, Remnants = 0, Projects = 0, Parts = 0;
		int MissionsDone = 0;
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
			 O.Path == Ending::Escape ? "to build a way off." : "nothing yet."));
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
		Out.push_back("In the journal: " + Plural(O.Species, "living thing", "living things") + " studied, " +
			Plural(O.Places, "place", "places") + " recorded, " + Plural(O.Remnants, "Remnant record", "Remnant records") + ".");
		Out.push_back("At the benches: " + Plural(O.Projects, "research project", "research projects") + " finished, " +
			Plural(O.Parts, "recovered part", "recovered parts") + " understood.");
		Out.push_back("The story so far: " + std::to_string(O.MissionsDone) + " of " + std::to_string(Count) + " chapters.");
		return Out;
	}
}
