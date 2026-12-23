#pragma once
// The 25 side quests of DT_MissionsSideQuests.csv (Mission and Leadership
// Bible 1.4.1, section 4): who asks, what has to be done, which ways there
// are and what each of them costs. No engine types in here; what is measured
// and what happens is done by UQRMissionQuests. Test: Tools/Tests/quest_rules.cpp.
//
// The words of the sheet name the trigger, the goal and the reward of a quest.
// What people say, the numbers of the rewards and all distances are ours.
//
// The law of rewards (bible, section 1) holds for every row: nobody pays with
// goods. A person who was helped works and sleeps better, a camp trusts us
// more, a study gets points, a place goes on the map. Things only change hands
// where they physically lie.
#include <algorithm>
#include <string_view>
#include "QRDirectiveRules.h"

namespace QRQuest
{
	// The five sorts of the sheet. Two of one sort never follow each other.
	enum class Sort : unsigned char { Person, World, Choice, Animal, Site };
	// What brings it up: somebody in the camp, a place somebody walks up to,
	// something that happened.
	enum class From : unsigned char { Person, Place, Event };
	// Who holds the sheet with the choice: the person it is about, somebody
	// of the camp who tells it, the thing itself out there (F on it), or the
	// person at another camp's gate (contracts).
	enum class Voice : unsigned char { Subject, Camp, Thing, Gate };

	// Things out there that are part of a quest (AQRMissionSpot).
	struct Prop
	{
		int Count = 0;
		const char* Verb = "";       // "Take" -> [F] Take the tool case
		const char* Name = "";
		const char* Mesh = "";       // a stand-in where the art list says so
		float RingM = 0.f;           // how far from the place they lie
		const char* Items = "";      // what each of them physically holds, "A*4;B*2;C"
		float SizeM = .3f;           // its longest side; the stand-ins come in every size
	};

	// One answer. Goal and the rest use the clauses of QRDirectiveRules.h.
	struct Way
	{
		const char* Label = "";
		const char* Price = "";      // what it costs, read before choosing
		const char* Goal = "";       // "" = done the moment it is chosen
		const char* Line = "";       // on the list while it is being done
		const char* Cost = "";       // "MED_*=2": taken from the pack or the stores when chosen
		const char* Effects = "";    // see Words
		const char* End = "";        // what somebody says or sees
		int   Chance = 0;            // per cent: it turns out the other way
		const char* AltEffects = "";
		const char* AltEnd = "";
		const char* Only = "";       // level clauses that must hold for this way to be open
		const char* OnlyWhy = "";    // what the sheet says when they do not
		Prop Things = {};
		const char* Bring = "";      // like Cost, but handed over at the end ("Back")
	};

	struct Quest
	{
		const char* Id;
		const char* Name;
		Sort  Of;
		From  By;
		Voice Holder;
		// "" = the game can carry it. Otherwise the one piece that is missing:
		// the row is not offered. To switch it on, empty this string.
		const char* Missing;
		const char* Needs;           // level clauses about the colony, " and "
		const char* Word;            // how it begins
		const char* Goal;            // what comes before the choice, "" = the choice comes first
		const char* Line;
		const char* Ask;             // what the sheet says at the choice, "" = Word
		float Hours;                 // from its start until it is over by itself, 0 = never
		float RestDays;              // before it can come again, 0 = once in a game
		const char* Lapsed;          // what is said when the time runs out
		const char* LapsedEffects;
		const char* Effects;         // for quests without a choice
		const char* End;
		Prop  Things;                // of the first step
		int   WayCount;
		Way   Ways[4];
	};

	// Names in the texts, filled in by UQRMissionQuests:
	//   {Name} the person it is about   {Who} who tells it in the camp
	//   {Place} the place   {Dir} "1.2 km north-east of the camp"
	//   {Camp} another camp   {What} the thing or animal   {N} a number
	inline constexpr std::string_view Names[] = { "Name", "Who", "Place", "Dir", "Camp", "What", "N" };

	namespace Look
	{
		// Stand-ins, all listed in the report.
		inline constexpr const char* Token="/Game/Meshes/Handheld/SM_LDR_PROOF_TOKEN";
		inline constexpr const char* Core="/Game/Meshes/Handheld/SM_TEC_DATA_CORE";
		inline constexpr const char* Crate="/Game/Construction_VOL1/Meshes/SM_Crate_01a";
		inline constexpr const char* Device="/Game/DeepWaterStation/Meshes/SM_Device01";
		inline constexpr const char* Fuse="/Game/Meshes/Handheld/SM_CON_FUSE_LINK";
		inline constexpr const char* Pod="/Game/Meshes/POIProps/SM_POI_CryoPodCluster";
		inline constexpr const char* Egg="/Game/ScifiJungle/Models/Nature/Foliage/Jungle/SM_Jungle_Spore1";
		inline constexpr const char* Track="/Game/ScifiJungle/Models/Nature/Rocks/Debris/SM_Debris_Dry_Rocks1";
		inline constexpr const char* Antenna="/Game/ModularSciFiStation/Environment/Props/Radar/SM_antenna_01";
		inline constexpr const char* Log="/Game/WoodenProps/StaticMeshes/SingleParts/SingleLog1";
	}

	inline constexpr Quest Table[] =
	{
		// ── People ──────────────────────────────────────────
		{ "SQ_SURV_001", "The Person Who Won't Sleep", Sort::Person, From::Person, Voice::Subject, "",
			"Roster >= 1",
			"{Name}: \"I lie there and I hear the hull go. Every night, about the same time. I had {What} in my bunk on the ship. It's stupid. It could be at {Place}, if it's anywhere.\"",
			"", "", "", 96.f, 12.f,
			"{Name} has stopped talking about the nights.", "Mood -6", "", "", {}, 3,
			{
				{ "Look for it at {Place}", "A walk to the wreck, {Dir}.",
					"Peak Used >= 1 and Peak Back >= 1", "Find the keepsake at {Place}, then bring it to {Name}", "",
					"Lift 8; Calm; Mood 6", "{Name}: \"You went out there for this?\" {Name} was still asleep at noon today, and nobody woke them.",
					0, "", "", "", "", { 1, "Pick up", "Keepsake", Look::Token, 14.f, "", .16f } },
				{ "Move their bunk away from the noise", "They need a bunk 15 m or more from every bench and generator.",
					"Level QuietBunk >= 1", "Give {Name} a bunk 15 m or more from benches and generators", "",
					"Lift 6; Calm; Mood 4", "{Name}: \"I didn't know it was the saw. I thought it was me.\"",
					0, "", "", "QuietBunk <= 0", "Their bunk already stands in a quiet corner." },
				{ "Sit with them", "Talk with them after sunset, on three different days.",
					"Peak Evenings >= 3", "Talk with {Name} after sunset on three days", "",
					"Lift 5; Calm; Mood 4", "{Name}: \"You've been here every night this week. Go to bed. I'm all right, I'm nearly all right.\"" },
			} },
		{ "SQ_SURV_002", "Tools From Home", Sort::Person, From::Person, Voice::Subject, "",
			"Roster >= 1",
			"{Name}: \"My tools were in a case at {Place}. Eleven years I've had those. I'm using somebody's spanner here and it's rounding off every nut I put it on.\"",
			"", "", "", 96.f, 0.f,
			"{Name} still has the borrowed spanner, and still swears at it.", "Mood -4", "", "", {}, 2,
			{
				{ "Fetch the case from {Place}", "A walk to the wreck, {Dir}.",
					"Peak Used >= 1 and Peak Back >= 1", "Find the tool case at {Place}, then bring it to {Name}", "",
					"XP 20; Mood 8; Lift 3", "{Name}: \"There's a ten missing. There was always a ten missing. Right, what's broken?\"",
					0, "", "", "", "", { 1, "Pick up", "Tool case", Look::Crate, 16.f, "", .55f } },
				{ "Give them a tool of ours", "One sound hand tool from your pack or the stores.",
					"", "", "TOL_WRENCH,TOL_SCREWDRIVER_SET,EQP_MULTI_TOOL,TOL_SOLDERING_IRON,TOL_KNIFE=1",
					"XP 10; Mood 6", "{Name}: \"I'll put some tape on the handle. No, it's good. It's a good one.\"" },
			} },
		{ "SQ_SURV_003", "The Last Message", Sort::Person, From::Person, Voice::Subject, "",
			"Roster >= 1",
			"{Name}: \"I knew the people in the pod next to ours. There was a recorder at {Place}. Would it still play? If you find it, would you bring it to me first?\"",
			"Peak Used >= 1", "Find the recorder at {Place}",
			"Four voices are on the recording, and one of them says {Name}'s name. What do you do with it?",
			120.f, 0.f,
			"{Name} has not asked about the recorder again.", "Mood -6", "", "",
			{ 1, "Take", "Flight recorder", Look::Core, 15.f, "", .4f }, 3,
			{
				{ "Play it for {Name} alone", "Nobody else will learn what is on it.",
					"", "", "", "Lift 6; Calm; Compass Autonomy 1",
					"{Name} listened to it twice and went back to work. \"They were singing, at the end. Did you hear that? I'd told them that song was rubbish.\"" },
				{ "Play it for everybody", "{Name} has to hear it in front of the whole camp.",
					"", "", "", "Morale 4; Mood -6; Leader 10; Compass Compassion 1",
					"{Name} left before the end. The others stayed. That crew had tried to steer away from us, and it's all on there, four minutes of it." },
				{ "Say that it was blank", "If it comes out, {Name} will not forget it.",
					"Level Hours >= 48", "{Name} does not ask about the recorder any more", "", "Leader 2",
					"{Name} never asked again.", 50,
					"Mood -18; Morale -2", "Somebody found the recording and played it. {Name} has moved to the other end of the table." },
			} },
		{ "SQ_SURV_004", "Not Going Back Out There", Sort::Person, From::Event, Voice::Subject, "",
			"Roster >= 2",
			"{Name}: \"I was there when it happened. I've told them it's my back. Could you put me on something else? If anybody asks, it's my back.\"",
			"", "", "", 72.f, 6.f,
			"{Name} goes out with the others again. They're sick behind the gate first, most mornings.", "Mood -8", "", "", {}, 2,
			{
				{ "\"Walk a little way with me\"", "You take them 150 m out and bring them home. The risk is yours.",
					"Peak Out >= 150 and Level Home:60 >= 1", "Ask {Name} to follow you, go 150 m out of the camp and come home together", "",
					"Calm; Lift 5; Mood 6", "{Name}: \"It's all grass. I kept thinking it was closer than this.\"" },
				{ "\"There is work inside the fence\"", "Their old post stays empty until somebody takes it.",
					"Level CampWork >= 1", "Give {Name} work that stays in the camp", "",
					"Calm; Mood 8", "{Name}: \"My back's much better, thanks.\"",
					0, "", "", "CampWork <= 0", "Their work is in the camp already." },
			} },
		{ "SQ_SURV_005", "A Better Job", Sort::Person, From::Person, Voice::Subject, "",
			"Roster >= 2",
			"{Name}: \"I'm {What} by trade. Did you know that? Nobody asked, when I came. I've broken two of everything since.\"",
			"", "", "", 96.f, 5.f,
			"{Name} has stopped asking for other work.", "Mood -6", "", "", {}, 2,
			{
				{ "\"Do the work you know\"", "Give them their trade. Their post here falls free.",
					"Level Fits >= 1", "Give {Name} work as {What}", "",
					"XP 10; Mood 10", "{Name}: \"Oh, that's better. Who had this before me? It's all in the wrong order.\"" },
				{ "\"Stay. You'll learn it\"", "It takes twelve finished tasks, and they give up their old trade for this one.",
					"Gain Learned >= 12", "{Name} is learning the work: twelve tasks", "",
					"Retrain; Lift 3; Mood 8", "{Name}: \"I got through all of yesterday without having to ask anybody.\"" },
			} },

		// ── The country ─────────────────────────────────────
		{ "SQ_WORLD_001", "The Wreck That Moved", Sort::World, From::Person, Voice::Camp, "",
			"Roster >= 1",
			"{Who}: \"There's a wreck {Dir} that isn't on the map. I've turned the map round twice. Could you go and see what it is before I send a crew to it?\"",
			"Peak Near:70 >= 1", "Find the wreck {Dir}",
			"You found {Place}. What should the others know about it? You read the lock plates on the way round.",
			0.f, 3.f, "", "", "", "", {}, 2,
			{
				{ "Worth a crew: mark it for salvage", "People will walk in there on your word.",
					"", "", "", "Mark Wreck; XP 10; Leader 10; Compass Extraction 1",
					"{Place} is on every map. {Who}: \"Good, steel. I'll tell the crew to bring gloves.\"", 0,
					"Mark Wreck; Morale -2", "{Place} is on every map. {Who} went through your notes: \"{What} behind those locks, and you wrote salvage? I've changed that to danger.\"" },
				{ "Dangerous: tell people to keep off", "Nobody will fetch anything from it for a while.",
					"", "", "", "Mark Danger; XP 10; Leader 10; Mood 4; Compass Security 1",
					"{Place} is on every map, with a warning. {Who}: \"{What}, behind those locks? I'd have sent four people in there tomorrow.\"", 0,
					"Mark Danger; XP 4", "{Place} is on every map. {Who}: \"I've read your notes and I can't see what's dangerous about it. I'll leave it as you wrote it.\"" },
			} },
		{ "SQ_WORLD_002", "Lights Across the Shelf", Sort::World, From::Event, Voice::Camp, "",
			"Roster >= 1",
			"{Who}: \"Come here. {Dir}, low down. That light's been there three nights and it doesn't flicker. Who's got power out there?\"",
			"Peak Quiet:250 >= 30", "Watch the light from 250 m or nearer for half a minute, unheard",
			"The light belongs to {Place}. People with rifles, a mast and a power line. What do we do with that?",
			72.f, 8.f, "The light is still there at night. Somebody has hung a blanket on that side of the hut.", "", "", "", {}, 3,
			{
				{ "Mark it for everybody", "The camp will sleep worse with neighbours like that.",
					"", "", "", "Mark Danger; Morale -2; Leader 10; Compass Security 1",
					"{Place} is on every map. {Who}: \"So that's them. All right. Nobody goes that way for wood.\"" },
				{ "Tell {Camp}", "They will know that you watch the capital, and they talk to other people.",
					"", "", "", "Mark Danger; Trust 8; Compass Autonomy 1",
					"{Camp} thanks you for the word and keeps its people away from {Place}.",
					0, "", "", "Arrived:0 >= 1", "We are not on speaking terms with another camp." },
				{ "Say it was a star", "Somebody may walk right into it.",
					"", "", "", "Leader 2; Compass Isolation 1",
					"{Who}: \"A star. It had a mast on it, this star?\"" },
			} },
		{ "SQ_WORLD_003", "The Hollow Under The Ridge", Sort::World, From::Person, Voice::Camp, "",
			"Roster >= 1",
			"{Who}: \"There's a hole in the hill {Dir}. There's a draught coming out of it, and the draught stinks. Go and see if it's worth digging, and don't wake whatever that is.\"",
			"Peak Quiet:25 >= 45", "Survey the mouth at {Place}: 45 seconds within 25 m, without noise", "",
			0.f, 6.f, "", "",
			"Mark Cave; XP 10; Leader 10; Points Materials 10",
			"The mouth at {Place} is on every map. {Who}: \"It goes back a long way, then. I'll want two people with a lamp each. And something that shoots.\"", {}, 0, {} },
		{ "SQ_WORLD_004", "Steam Song", Sort::World, From::Place, Voice::Camp, "",
			"Roster >= 1",
			"The steam here comes at regular intervals, and you can feel it in the ground before you see it. Somebody at the camp could use the numbers.",
			"Peak Used >= 3", "Take three readings around the vents",
			"{Who}: \"I've got paper for one set of sums. Turbine, kitchen, or how close you can stand without it killing you. Pick.\"",
			0.f, 0.f, "", "", "", "",
			{ 3, "Take a reading at", "Steam vent", Look::Device, 13.f, "", .7f }, 3,
			{
				{ "How to get power out of it", "The cook and the medic get nothing from it.",
					"", "", "", "Mark Landmark; Points Electronics 25; XP 6; Compass Infrastructure 1",
					"{Who} ran out of paper and has gone on to the wall. \"It's the same every time. Every time! You could run a turbine off that.\"" },
				{ "How to cook and dry with it", "The engineers and the medic get nothing from it.",
					"", "", "", "Mark Landmark; Points Food 25; XP 6; Compass Compassion 1",
					"{Who}: \"You could hang a pot in it. Tubers in a basket, nine minutes. They'd taste of eggs, but still.\"" },
				{ "How it kills", "The engineers and the cook get nothing from it.",
					"", "", "", "Mark Danger; Points Medicine 25; XP 6; Compass Security 1",
					"{Who}: \"It pools in the low ground, and after a minute you stop smelling it. I've written the distance on the map, big.\"" },
			} },
		{ "SQ_WORLD_005", "The Glass Drift", Sort::World, From::Event, Voice::Camp, "",
			"",
			"The storm has moved a dune {Dir}. Crates stick out of it, packed for the flight. The next storm will cover them again.",
			"Peak Used >= 3", "Lift the crates out of the sand before the next storm", "",
			30.f, 6.f, "The drift has closed over the crates.", "",
			"Leader 10; Points Materials 5", "The crates are out of the sand and the seals had held. What was in them is in your pack.",
			{ 5, "Open", "Packed crate", Look::Crate, 9.f, "CMP_GLASS_VIAL*6;CMP_OPTIC_LENS*2;CMP_GLASS_SEAL*4;CMP_LENS_BLANK*3;MAT_GLASS_TUBE*4", .8f }, 0, {} },

		// ── Choices with a price either way ─────────────────
		{ "SQ_MORAL_001", "The Other Camp's Sick", Sort::Choice, From::Event, Voice::Camp, "",
			"Roster >= 2",
			"{Who}: \"{Camp} sent somebody. They've got fever in the huts and they've run out of everything. The messenger wouldn't come in, in case it's catching.\"",
			"", "", "", 48.f, 8.f,
			"{Camp} has stopped sending word.", "Trust -6; Morale -2", "", "", {}, 3,
			{
				{ "Send medicine", "Four doses from your pack or the stores. We may need them ourselves.",
					"", "", "MED_ANTIBIOTIC,MED_ANTITOXIN,MED_PAINKILLERS,MED_NULLMINT,MED_ANTIPARASITIC,MED_BANDAGE=4",
					"Aid Medicine 40; Trust 12; Morale 2; Leader 15; Compass Compassion 2",
					"{Camp} writes that nobody has died this week. They want to know where to send the empty bottles." },
				{ "Send {What} for two days", "Nobody here looks after wounds until {What} is back.",
					"Level Hours >= 48", "{What} is with {Camp}", "",
					"Return; Aid Medicine 25; Trust 16; Morale 1; Leader 15; Compass Compassion 2",
					"{What} is back from {Camp} and slept for fourteen hours. The fever is down.",
					0, "", "", "Roster:Medic >= 1", "We have no medic who could go." },
				{ "\"We can't help\"", "Some of ours will want to know why.",
					"", "", "", "Trust -10; Morale -3; Compass Isolation 2",
					"{Camp} has stopped sending word. {Who} was the one who had to tell the messenger." },
			} },
		{ "SQ_MORAL_002", "Food For Names", Sort::Choice, From::Event, Voice::Subject, "",
			"FoodDays >= 1",
			"{Name}: \"Three days we've had nothing. Listen, there's a place, I know a place, you'd want to hear about it. Could we eat first? Could we eat and then I tell you?\"",
			"", "", "", 20.f, 5.f,
			"The stranger at the fence is gone. Nobody saw them leave.", "Morale -3; Part", "", "", {}, 4,
			{
				{ "Feed them, then listen", "Six meals, and only their word that they know anything.",
					"", "", "FOD_*=6", "Intel; Morale 2; Leader 10; Part; Compass Compassion 1",
					"{Name} eats, wipes the bowl and points: \"{Place}. {Dir}.\" It is on every map now.", 30,
					"Morale 2; Part; Compass Compassion 1", "{Name} eats, and then cries. \"I don't know any place. I'm sorry. We were hungry.\"" },
				{ "The name first, then food", "Three meals. They go on half hungry.",
					"", "", "FOD_*=3", "Intel; Morale -1; Part; Compass Security 1",
					"\"{Place}. {Dir}.\" {Name} takes the food without another word.", 30,
					"Morale -1; Part", "{Name} describes a place that has been on our map for days. They take the food and go." },
				{ "Take them to {Camp}", "You walk them there. {Camp} gets another mouth, on our word.",
					"Peak Arrived:80 >= 1", "Bring {Name} to {Camp}", "", "Trust 6; Morale 3; Leader 15; Part; Compass Compassion 2",
					"{Camp} has taken {Name} in. \"You walked them all this way?\" says the one at the gate, and goes to find a bowl.",
					0, "", "", "Arrived:0 >= 1", "We know of no camp that would take them." },
				{ "\"We have nothing to give\"", "They go away hungry, and people at the fence will see it.",
					"", "", "", "Morale -4; Part; Compass Isolation 1",
					"{Name} asks which way the next camp is, and goes. Somebody at supper wants to know what we had left over." },
			} },
		{ "SQ_MORAL_003", "The Saboteur", Sort::Choice, From::Event, Voice::Camp, "",
			"Roster >= 4 and Downcast >= 1",
			"{Who}: \"Somebody's cut our {What}. Come and look at the edge. That's a knife. And I had the watch last night, so it was one of us.\"",
			"Peak Used >= 1 and Peak Asked >= 2", "Look at the damage, and ask two people what they saw",
			"It was {Name}. They don't deny it. \"I asked for a different post four times. Four! I was going to mend it before anybody saw.\" What happens to {Name}?",
			72.f, 10.f, "Nobody found out who it was. Three people have been asked to their faces.", "Morale -4", "", "",
			{ 1, "Look at", "Clean cut", Look::Fuse, 1.4f, "", .3f }, 3,
			{
				{ "Punish {Name} in front of everybody", "Nobody will try it again. Nobody will speak up again either.",
					"", "", "", "Mood -20; Morale -2; Leader 10; Compass Security 2",
					"{Name} carried stones until dark, back and forth, the same pile. Two people went indoors so as not to watch." },
				{ "Let {Name} put it right", "If they do it again, that is on you.",
					"", "", "", "Mend; Mood 10; Morale 1; Leader 10; Compass Compassion 2",
					"{Name} worked on it all night. {Who} says the join is better than it was before.", 25,
					"Mood -4; Morale -3; Leave", "In the morning {Name} was gone, and the damage was as it was." },
				{ "Send {Name} away", "One pair of hands less, for good.",
					"", "", "", "Leave; Morale -2; Leader 5; Compass Security 1; Compass Isolation 1",
					"{Name} took a blanket and a knife and went. Two people have asked whether it will be them next time." },
			} },
		{ "SQ_MORAL_004", "Burn The Field", Sort::Choice, From::Event, Voice::Camp, "",
			"Beds:Mutated >= 1 and Roster >= 1",
			"{Who}: \"One of the beds has turned. It's up to my knee since yesterday and I'm sneezing blue. I'd love to know what it's doing. I'd also understand if you burned it.\"",
			"", "", "", 72.f, 8.f,
			"{Who} has burned the turned bed without asking again.", "Burn; Morale -2", "", "", {}, 3,
			{
				{ "Burn it", "The crop is lost, and so is what it could teach us.",
					"Level Beds:Mutated <= 0", "Burn every bed that has turned", "",
					"Morale 1; Leader 10; Compass Security 1", "The other beds are clean. The smoke has left a blue film on everything downwind, including the washing." },
				{ "Study it", "It stays in the ground for two days, and its spores reach the beds beside it.",
					"Held Days >= 2 and Level Beds:Mutated >= 1", "Leave the turned bed in the ground for two days", "",
					"Points Agriculture 30; XP 8; Leader 10; Compass Science 2",
					"{Who} has a page full of drawings. \"It turned its leaves to my lamp. In four minutes! I've seen enough, burn it before I get fond of it.\"" },
				{ "Wall it in", "Four walls or fences, all within 8 m of the bed.",
					"Level Walls:8 >= 4", "Build four walls or fences around the turned bed", "",
					"Points Agriculture 12; Morale 1; Leader 10; Compass Infrastructure 1",
					"{Who} locks the gate to it every evening and wears the key." },
			} },
		{ "SQ_MORAL_005", "One More Mouth", Sort::Choice, From::Event, Voice::Subject, "",
			"FoodDays < 4 and Roster >= 2",
			"{Name}: \"I've been sitting over there since this morning, working out how to ask. I can't walk any further. I don't eat a lot.\"",
			"", "", "", 16.f, 8.f,
			"There is nobody at the fence any more. Nobody asked where {Name} went.", "Morale -6; Part; Compass Isolation 1", "", "", {}, 3,
			{
				{ "\"Come in\"", "One more to feed, with {N} days of food in the stores, and {Name} can't work yet.",
					"", "", "", "Join; Morale 3; Leader 10; Compass Compassion 2",
					"{Name} sleeps by the fire, under somebody's second blanket." },
				{ "Take them to {Camp}", "You walk them there, slowly. {Camp} will want to know why we did not keep them.",
					"Peak Arrived:80 >= 1", "Bring {Name} to {Camp}", "", "Trust 4; Morale 2; Leader 15; Part; Compass Compassion 1",
					"{Camp} has a bed for {Name}. \"You could have sent some food along,\" they say, and hold the gate open.",
					0, "", "", "Arrived:0 >= 1", "We know of no camp that would take them." },
				{ "\"No\"", "The whole camp will know what was decided here.",
					"", "", "", "Morale -6; Part; Compass Isolation 2",
					"In the morning there was nobody at the fence. The grass was still flat where {Name} had been sitting." },
			} },

		// ── Animals ─────────────────────────────────────────
		{ "SQ_FAUNA_001", "Pen Break", Sort::Animal, From::Event, Voice::Camp,
			"",   // begins when the pens report a breach: UQRMissionQuests::NoteBreakout
			"Mounts:Tame >= 1 and Roster >= 1",
			"{Who}: \"{What} is out. It went straight through the rope, I couldn't hold it. {Dir}, and fast. It's never been out there by itself.\"",
			"", "", "", 24.f, 4.f,
			"{What} did not come back.", "Morale -3; Free", "", "", {}, 3,
			{
				{ "Bring it home", "Find it before something else does, and lead or ride it back.",
					"Level Home:60 >= 1", "Find {What} and bring it home", "", "Soothe; Morale 2; XP 8; Leader 10",
					"{What} is back and eats as if nothing had happened. {Who} checks the pen twice now." },
				{ "Let it go", "You lose the animal.",
					"", "", "", "Free; Morale 1; Compass Autonomy 1", "{Who}: \"I've left the gate open, in case.\"" },
				{ "Put it down", "Meat and hide. The camp was fond of it.",
					"Level Dead >= 1", "Find {What} and end it", "", "Morale -3; Compass Extraction 1",
					"It is done. {Who} cleaned out the pen and gave the bucket to somebody else." },
			} },
		{ "SQ_FAUNA_002", "Eggs In The Vents", Sort::Animal, From::Person, Voice::Camp, "",
			"Roster >= 2",
			"{Who}: \"I can't get anybody to walk past {Place}. There are eggs in the warm ground {Dir}, big ones, and the mother's about. She's had a go at two of us.\"",
			"", "", "", 96.f, 8.f,
			"The eggs have hatched. People take the long way now.", "Mark Danger; Morale -2", "", "", {}, 4,
			{
				{ "Watch the nest and learn", "Forty seconds within 20 m, unheard. The way past it stays shut until then.",
					"Peak Quiet:20 >= 40", "Watch the nest at {Place} from 20 m for 40 seconds, without noise", "",
					"Points Ecology 25; XP 8; Leader 10; Compass Science 1",
					"{Who}: \"So she only goes for you if you get between her and the warm bit. Well, that's easy. Go left of the rock.\"",
					0, "", "", "", "", { 1, "Look at", "Nest", Look::Egg, 3.f, "", 1.5f } },
				{ "Carry the eggs off the path", "You will carry their smell home, and hunters follow a smell.",
					"Peak Used >= 3", "Move the three eggs at {Place}", "",
					"Smell; Morale 2; Leader 10; Compass Compassion 1", "The path past {Place} is free. The mother found the eggs in their new place before you were out of sight.",
					0, "", "", "", "", { 3, "Move", "Egg", Look::Egg, 5.f, "", .45f } },
				{ "Burn the nest", "You need a lighter for it, and every hunter for kilometres will smell it.",
					"Peak Used >= 1", "Burn the nest at {Place}", "?TOL_LIGHTER=1",
					"Smell; Smell; Morale 1; Compass Extraction 1", "The path past {Place} is free. She was still walking round the ashes when you left.",
					0, "", "", "", "", { 1, "Set fire to", "Nest", Look::Egg, 3.f, "", 1.5f } },
				{ "Go round it", "The short way stays closed.",
					"", "", "", "Mark Danger; Leader 2; Compass Isolation 1", "{Place} is marked, and we go the long way. {Who} has timed it: twenty minutes more." },
			} },
		{ "SQ_FAUNA_003", "Too Quiet", Sort::Animal, From::Event, Voice::Camp, "",
			"Roster >= 1",
			"{Who}: \"I've had the snares out since yesterday and there isn't a print on the whole hillside. Nothing calling last night either. The last tracks I saw were {Dir}. Which way were they going?\"",
			"Peak Used >= 2", "Read the last tracks {Dir}", "",
			14.f, 5.f, "It is still quiet out there. Nobody knows why.", "Morale -1",
			"Leader 15; XP 10; Points Ecology 8", "{What}",
			{ 3, "Read", "Old tracks", Look::Track, 22.f, "", .8f }, 0, {} },
		{ "SQ_FAUNA_004", "Waste Draws Teeth", Sort::Animal, From::Event, Voice::Camp, "",
			"Roster >= 1 and SpoiledFood >= 3",
			"{Who}: \"Something was at the stores last night, it's had the lid off. I'm not surprised. There are {N} rotten rations in there and half a carcass behind the hut. On the ship somebody came round and did this for us. Nobody's coming round.\"",
			"Level SpoiledFood <= 0 and Level Pressure <= 35", "Throw out spoiled food, clear away carcasses, keep noise and lamps down", "",
			96.f, 6.f, "{Who} has cleared out the stores alone and mentions it at every meal.", "Morale -3",
			"Morale 3; XP 6; Leader 10", "{Who}: \"There were tracks again this morning, but they kept to the other side of the stream.\"", {}, 0, {} },
		{ "SQ_FAUNA_005", "The Injured Dray", Sort::Animal, From::Event, Voice::Camp, "",
			"Roster >= 1",
			"{Who}: \"There's a Dray down {Dir}. It's got a cable round its leg and it's cut right in. It let me come quite close. I didn't have anything with me.\"",
			"", "", "", 18.f, 6.f,
			"The Dray is dead. Something found it in the night.", "Morale -2; Perish", "", "", {}, 3,
			{
				{ "Treat it", "Two doses of medicine, and somebody has to stand next to it.",
					"Peak Near:5 >= 1", "Go to the Dray {Dir}, close enough to touch it", "MED_BANDAGE,MED_ANTIBIOTIC,MED_ANTITOXIN,MED_NULLMINT=2",
					"Heal; Morale 2; XP 6; Leader 10; Compass Compassion 1",
					"It got up on the third try and stood there leaning on you. Feed it over the next days and it may stay." },
				{ "End it and take the meat", "Meat for days. Some of ours will not eat it.",
					"Level Dead >= 1", "Find the Dray {Dir} and end it", "", "Morale -2; Compass Extraction 1",
					"It was over quickly. {Who} has asked not to have any of it." },
				{ "Leave it", "Something will find it tonight.",
					"", "", "", "Perish; Morale -1; Compass Isolation 1", "You could hear it from the camp until about midnight." },
			} },

		// ── Wrecks and sites ────────────────────────────────
		{ "SQ_POI_001", "Sealed Locker", Sort::Site, From::Place, Voice::Camp, "",
			"",
			"This lock needs {What}, and nobody here has one with them. Come back with it.",
			"Level Opened >= 1", "Open {Place} with {What}", "",
			0.f, 4.f, "", "", "Leader 15; Points Materials 8",
			"{Place} is open and empty. Whatever it held is yours or on the floor.", {}, 0, {} },
		{ "SQ_POI_002", "Bad Air Room", Sort::Site, From::Place, Voice::Camp, "",
			"",
			"The gauge on this door is red. Nobody goes in there without a mask, or without somebody outside counting the minutes.",
			"Peak Mask >= 1 and Level Opened >= 1", "Bring a respirator to {Place} and clear the room out", "",
			0.f, 4.f, "", "", "Points Medicine 12; Leader 15",
			"{Place} is cleared out and everybody walked out of it. The medic has written up how long the filters lasted.", {}, 0, {} },
		{ "SQ_POI_003", "The Cryo Count", Sort::Site, From::Place, Voice::Thing, "",
			"Roster >= 1",
			"Cryo pods in the grass. One light is green, one is yellow, the others are out. The cable between them is almost dead.",
			"", "", "", 24.f, 14.f,
			"The last light on the pods at {Place} has gone out.", "Morale -4", "", "",
			{ 1, "Look at", "Cryo pods", Look::Pod, 24.f, "", 4.2f }, 3,
			{
				{ "Open the green one", "The yellow one gives up its power for it.",
					"", "", "", "Wake 1; Morale 1; Leader 10; Compass Security 1",
					"{Name} coughs, sits up and looks along the row. \"Where's the one next to me?\"" },
				{ "Feed both", "Two power cells, now, from your pack.",
					"", "", "RAW_POWER_CELL,CON_BATTERY_CELL,RAW_BATTERY=2", "Wake 2; Morale 4; Leader 15; Compass Compassion 2",
					"Two people stand in the grass, shaking and holding each other up. {Name} wants to know why there's grass." },
				{ "Strip the pods", "Whoever is in there will not wake up.",
					"", "", "", "Yield RAW_CIRCUIT_BOARD 3; Yield RAW_WIRE 4; Yield RAW_REGULATOR 1; Morale -6; Compass Extraction 2",
					"The green light went out first and the yellow one a minute later. The parts are good." },
			} },
		{ "SQ_POI_004", "Picked Clean", Sort::Site, From::Place, Voice::Camp, "",
			"Roster >= 1",
			"Somebody was at {Place} before you. The cuts are fresh, the racks are empty, and a sled track leads away.",
			"Peak Used >= 3", "Follow the sled track away from {Place}",
			"The track leads to {Camp}. They were faster than we were. What do we do about it?",
			48.f, 6.f, "Wind has taken the sled track.", "", "", "",
			{ 3, "Read", "Sled track", Look::Track, 90.f, "", 1.1f }, 3,
			{
				{ "Watch their road from now on", "They will notice that somebody does.",
					"", "", "", "MarkCamp; Trust -4; Leader 15; Compass Security 1",
					"{Camp} is on every map, and their road with it. {Who}: \"They leave at first light and come back by the stream. I've been up there two mornings.\"" },
				{ "Let them have it", "The next wreck may be empty too.",
					"", "", "", "MarkCamp; Trust 6; Leader 5; Compass Autonomy 1",
					"Somebody tells {Camp} there are no hard feelings. They send back a jar of something with a label nobody can read." },
				{ "Tell the camp that we were too slow", "It will sting.",
					"", "", "", "MarkCamp; Morale -2; XP 10; Leader 10; Compass Extraction 1",
					"{Who} is already planning the next trip, with a sled and an early start." },
			} },
		{ "SQ_POI_005", "Claim, Strip, or Burn", Sort::Site, From::Event, Voice::Camp, "",
			"Roster >= 1",
			"{Who}: \"There's nobody at {Place} now. There will be by the end of the week, if we leave it standing. Do we want it, do we want what's in it, or do we want it gone?\"",
			"", "", "", 96.f, 3.f,
			"There is smoke at {Place} again, and it isn't ours.", "Morale -2", "", "", {}, 3,
			{
				{ "Claim it", "A store of ours has to stand within 40 m of it.",
					"Level StoresNear:40 >= 1", "Build a store within 40 m of {Place}", "",
					"Mark Home; Morale 3; Leader 20; Compass Infrastructure 2",
					"{Place} is ours. {Who} painted the sign and ran out of room for the last letter." },
				{ "Strip it", "Four loads to cut out, and nobody can live in it afterwards.",
					"Peak Used >= 4", "Take the fittings of {Place} apart", "", "Leader 10; Compass Extraction 1",
					"{Place} is a floor and four posts. The rest is in our yard, in the way.",
					0, "", "", "", "", { 4, "Take apart", "Fittings", Look::Antenna, 11.f, "RAW_METAL_SCRAP*12;RAW_WIRE*8;CMP_PLATE_PANEL*4;RAW_CIRCUIT_BOARD*3", 1.4f } },
				{ "Burn it", "Two jars of pitch or resin. Whoever built it will see the smoke.",
					"Peak Used >= 1", "Set {Place} on fire", "MAT_PITCH_JAR,MAT_RESIN_BLOCK,MAT_RESIN_NODULE,MAT_SMOKEBARK_RESIN,CMP_RESIN_POUCH=2",
					"Morale 1; Smell; Leader 10; Compass Security 1; Compass Autonomy 1", "{Place} burned for a day. The people who had held it will have seen that from wherever they are.",
					0, "", "", "", "", { 1, "Set fire to", "The post", Look::Log, 9.f, "", 2.2f } },
			} },
	};
	inline constexpr int Count=int(std::size(Table));

	constexpr int Find(std::string_view Id)
	{
		for (int I=0; I<Count; ++I) if (Id==Table[I].Id) return I;
		return -1;
	}
	constexpr bool Ready(const Quest& Q) { return !Q.Missing[0]; }

	// Things people carry with them, for the first quest.
	inline constexpr const char* Keepsakes[] = { "my sister's watch", "a tin harmonica", "my daughter's drawing",
		"a photograph of my parents", "a brass compass", "my grandfather's knife handle", "a letter I never opened" };

	// ── Effects ─────────────────────────────────────────────
	// "Word [Param] [Number]; ..." What each one does: UQRMissionQuests::Do.
	struct Rule { const char* Word; bool bParam; bool bNumber; };
	inline constexpr Rule Words[] =
	{
		{ "Morale", false, true },     // the whole camp
		{ "Mood", false, true },       // the person's own, drifts back over days
		{ "Lift", false, true },       // the person's resting mood, for good
		{ "Calm", false, false },      // no longer shaken, and bolder than before
		{ "XP", false, true },         // practice in their trade
		{ "Retrain", false, false },   // the job they have becomes their trade
		{ "Leader", false, true },     // experience of the colony's leader
		{ "Trust", false, true },      // of the camp it is about
		{ "Aid", true, true },         // days for so many people, into that camp's store
		{ "Compass", true, true },     // what we stand for, and who likes it
		{ "Points", true, true },      // research, by family
		{ "Mark", true, false },       // the place, on every player's map
		{ "MarkCamp", false, false },  // that camp, on every player's map
		{ "Intel", false, false },     // a true place nobody has on the map yet
		{ "Smell", false, false },     // hunters notice
		{ "Yield", true, true },       // what was physically taken apart
		{ "Wake", false, true },       // people out of the pods, weak, and one of us
		{ "Join", false, false },      // the stranger belongs to the camp
		{ "Part", false, false },      // the stranger goes their way
		{ "Leave", false, false },     // one of ours walks out for good
		{ "Return", false, false },    // the one we sent is back
		{ "Mend", false, false },      // the damage is repaired
		{ "Burn", false, false },      // the turned beds at the place are burned
		{ "Free", false, false },      // the animal is nobody's again
		{ "Soothe", false, false },    // the animal is calm
		{ "Heal", false, false },      // the animal is well and remembers it
		{ "Perish", false, false },    // the animal does not live through the night
		{ "Road", false, false },      // the way past the place is kept: people walk it faster
		{ "Ease", false, false },      // what weighed on the leader is off their mind
		// Contracts (QRContractRules.h). "The raiders" are the camp the row
		// is about, or the one that asks when it is raiders who ask.
		{ "Pay", true, true },         // off that camp's shelf, as much of it as lies there
		{ "Arms", false, true },       // rounds, out of the stock of a camp that keeps no shelf
		{ "Folk", false, true },       // that camp gains or loses people
		{ "Raid", false, false },      // that camp sets out for us
		{ "Pact", true, false },       // Treaty, Bell, Border or Broken
		{ "Heard", true, true },       // what the other camps of a kind think of it
		{ "Heat", false, true },       // how much the raiders want to come, in hundredths
		{ "Hush", false, true },       // hours they stay at home
		{ "Feed", false, true },       // days for so many people, into the raiders' store
		{ "Blunt", false, true },      // so many of them fewer carry a gun; negative: more
		{ "March", false, false },     // the raiders set out for us
		{ "Headless", false, false },  // the raiders lose their leader
		{ "MarkFoe", false, false },   // where the raiders live, on every player's map
		{ "Drill", false, true },      // practice for every guard
		{ "Service", false, false },   // their bench mends what the player carries
		{ "Stir", false, true },       // the Remnant site near the place wakes a little
		{ "Settle", false, false },    // it calms by one step
		{ "Arrive", false, true },     // people who come to us and stay
		{ "Haul", false, true },       // so many in a hundred of what lies loose at the wreck, onto their shelf
		{ "Crew", false, true },       // the same into our stores, and the rest onto their shelf
	};
	struct Effect
	{
		int Word = -1;                 // into Words, -1 = not understood
		char Param[32] = {};
		int Value = 0;
	};
	constexpr Effect ReadEffect(std::string_view Text)
	{
		Effect E;
		Text=QRDirective::Trim(Text);
		std::string_view Part[3];
		int Parts=0;
		while (!Text.empty())
		{
			const size_t Cut=Text.find(' ');
			if (Parts==3) return E;
			Part[Parts++]=Text.substr(0,Cut);
			if (Cut==std::string_view::npos) break;
			Text=QRDirective::Trim(Text.substr(Cut));
		}
		if (!Parts) return E;
		int Which=-1;
		for (int I=0; I<int(std::size(Words)); ++I) if (Part[0]==Words[I].Word) Which=I;
		if (Which<0 || Parts!=1+int(Words[Which].bParam)+int(Words[Which].bNumber)) return E;
		if (Words[Which].bParam && !QRDirective::Copy(E.Param,sizeof(E.Param),Part[1])) return E;
		if (Words[Which].bNumber)
		{
			std::string_view Number=Part[Parts-1];
			const bool bMinus=!Number.empty() && Number.front()=='-';
			if (bMinus) Number.remove_prefix(1);
			if (Number.empty() || Number.size()>3) return E;
			int Sum=0;
			for (const char Digit : Number)
			{
				if (Digit<'0' || Digit>'9') return E;
				Sum=Sum*10+(Digit-'0');
			}
			E.Value=bMinus ? -Sum : Sum;
		}
		E.Word=Which;
		return E;
	}
	// Calls Do(Effect) for each one; false when one is not understood.
	template <typename Fn>
	constexpr bool EachEffect(std::string_view Text, Fn&& Do)
	{
		bool bAll=true;
		Text=QRDirective::Trim(Text);
		while (!Text.empty())
		{
			const size_t Cut=Text.find(';');
			const Effect One=ReadEffect(Text.substr(0,Cut));
			if (One.Word<0) bAll=false;
			else Do(One);
			if (Cut==std::string_view::npos) break;
			Text=QRDirective::Trim(Text.substr(Cut+1));
		}
		return bAll;
	}
	constexpr std::string_view WordOf(const Effect& E) { return E.Word<0 ? std::string_view() : std::string_view(Words[E.Word].Word); }

	// "MED_*=2": what a way takes when it is chosen. "?TOL_LIGHTER=1": it has to
	// be at hand and is kept.
	struct Price { std::string_view Ids; int Count = 0; bool bKept = false; };
	constexpr Price ReadCost(std::string_view Text)
	{
		Price P;
		if (!Text.empty() && Text.front()=='?') { P.bKept=true; Text.remove_prefix(1); }
		const size_t At=Text.rfind('=');
		if (At==std::string_view::npos) return P;
		int Sum=0;
		for (const char Digit : Text.substr(At+1))
		{
			if (Digit<'0' || Digit>'9') return P;
			Sum=Sum*10+(Digit-'0');
		}
		P.Ids=Text.substr(0,At);
		P.Count=Sum;
		return P;
	}

	// A place that has had its quest: this number is saved, the row's own
	// number is not used so that new rows can go anywhere in the table.
	constexpr unsigned PlaceKey(std::string_view Id, int X20m, int Y20m)
	{
		unsigned H=2166136261u;
		for (const char C : Id) H=(H^unsigned(static_cast<unsigned char>(C)))*16777619u;
		H=(H^unsigned(X20m))*16777619u;
		H=(H^unsigned(Y20m))*16777619u;
		return H;
	}
	// Cryo pods came down with one wreck in three, the same ones every time.
	constexpr bool HasPods(unsigned Key) { return Key%3u==0u; }
	// Does a text of the row name this? Mentions(Q.Word,"{Camp}").
	constexpr bool Mentions(const char* Text, std::string_view What)
	{
		return Text && std::string_view(Text).find(What)!=std::string_view::npos;
	}

	// What the thing of this number holds. An empty Id = nothing to carry off.
	struct Load { std::string_view Id; int Count = 0; };
	constexpr Load LoadOf(const Prop& P, int Number)
	{
		std::string_view Left=P.Items;
		for (int I=0; !Left.empty(); ++I)
		{
			const size_t Cut=Left.find(';');
			std::string_view Mine=Left.substr(0,Cut);
			if (I==Number)
			{
				const size_t Star=Mine.find('*');
				Load L{ Mine.substr(0,Star), Star==std::string_view::npos ? 1 : 0 };
				if (Star!=std::string_view::npos)
					for (const char Digit : Mine.substr(Star+1)) L.Count=Digit>='0' && Digit<='9' ? L.Count*10+(Digit-'0') : 0;
				return L;
			}
			if (Cut==std::string_view::npos) break;
			Left.remove_prefix(Cut+1);
		}
		return {};
	}

	// Somebody from outside stands at the fence for this one.
	constexpr bool HasStranger(const Quest& Q) { return Q.Of==Sort::Choice && Q.Holder==Voice::Subject; }
	// It lies on its side until somebody has put it up.
	constexpr bool Rises(const Prop& P) { const std::string_view Verb=P.Verb; return Verb=="Put up" || Verb=="Set up"; }
	// Once seen to, is the thing gone from where it lay?
	constexpr bool Goes(const Prop& P)
	{
		const std::string_view Verb=P.Verb;
		return Verb=="Pick up" || Verb=="Take" || Verb=="Move" || Verb=="Take apart" || Verb=="Clear";
	}
	constexpr bool Burns(const Prop& P) { return std::string_view(P.Verb)=="Set fire to"; }

	// ── What we stand for (bible, "Moral Compass Alignment") ────────
	// Order of EQRMoralCompassAxis.
	enum class Axis : unsigned char { Compassion, Security, Science, Autonomy, Infrastructure, Isolation, Extraction, Remnant };
	inline constexpr std::string_view Axes[] = { "Compassion", "Security", "Science", "Autonomy", "Infrastructure", "Isolation", "Extraction", "Remnant" };
	// Order of QRCamp::Kind.
	enum class Folk : unsigned char { Commonwealth, Science, Engineers, Scavengers, Splinter, Concordat };
	constexpr int AxisOf(std::string_view Name)
	{
		for (int I=0; I<int(std::size(Axes)); ++I) if (Axes[I]==Name) return I;
		return -1;
	}
	// Who likes a deed (+1) and who holds it against us (-1). The table of the
	// bible, for the camps there are: the Security Junta is the Concordat, and
	// nobody in the game is the Isolationists.
	constexpr int Pull(Axis What, Folk Who)
	{
		switch (What)
		{
		case Axis::Compassion:     return Who==Folk::Commonwealth ? 1 : Who==Folk::Concordat || Who==Folk::Splinter ? -1 : 0;
		case Axis::Security:       return Who==Folk::Concordat ? 1 : Who==Folk::Scavengers || Who==Folk::Commonwealth ? -1 : 0;
		case Axis::Science:        return Who==Folk::Science ? 1 : 0;
		case Axis::Autonomy:       return Who==Folk::Scavengers ? 1 : Who==Folk::Concordat ? -1 : 0;
		case Axis::Infrastructure: return Who==Folk::Engineers ? 1 : Who==Folk::Splinter ? -1 : 0;
		case Axis::Isolation:      return Who==Folk::Commonwealth ? -1 : 0;
		case Axis::Extraction:     return Who==Folk::Splinter ? 1 : Who==Folk::Commonwealth || Who==Folk::Science ? -1 : 0;
		case Axis::Remnant:        return Who==Folk::Science ? 1 : Who==Folk::Concordat ? -1 : 0;
		}
		return 0;
	}
	inline constexpr float CompassStep=.05f;     // of a vector that runs from -1 to 1
	inline constexpr float TrustPerPoint=1.5f;   // so a deed of 2 moves a camp that cares by 3 of 100

	// ── When one comes ──────────────────────────────────────
	inline constexpr int   MaxOpen=3;
	inline constexpr float FirstAfterHours=20.f;  // the first day belongs to staying alive
	inline constexpr float GapHours=7.f;          // from one new quest to the next
	constexpr bool MayBegin(int Open, float HoursSinceLast) { return Open<MaxOpen && HoursSinceLast>=GapHours; }
	// What somebody in the camp has on their mind can wait. The last place on
	// the list, and the first hours after another quest, are kept for what
	// happens and for what somebody walks up to.
	constexpr bool Presses(From By, int Open, float HoursSinceLast)
	{
		return By!=From::Person || (Open<MaxOpen-1 && HoursSinceLast>=2.f*GapHours);
	}
	// A quest without a clock of its own is let go after this long, so that
	// three that nobody cares about do not keep every other one away.
	inline constexpr float StaleHours=240.f;
	constexpr float LimitOf(const Quest& Q) { return Q.Hours>0.f ? Q.Hours : StaleHours; }
	constexpr bool Allowed(const Quest& Q, int LastSort) { return Ready(Q) && int(Q.Of)!=LastSort; }
	// Rested after its last time. TimesBefore = how often it ran.
	constexpr bool Rested(const Quest& Q, int TimesBefore, float HoursSinceEnd)
	{
		return TimesBefore==0 || (Q.RestDays>0.f && HoursSinceEnd>=Q.RestDays*24.f);
	}
	// What has just happened or stands in front of somebody goes before what
	// can wait; something new before something known.
	constexpr int Rank(const Quest& Q, int TimesBefore, unsigned Roll)
	{
		return (Q.By==From::Place ? 60 : Q.By==From::Event ? 40 : 20)-15*std::min(TimesBefore,3)+int(Roll%30u);
	}
	// Whether a way turns out the other way. Roll 0..99, thrown when the quest
	// begins and saved, so choosing again after a load changes nothing.
	constexpr bool Turns(const Way& W, unsigned Roll) { return W.Chance>0 && int(Roll%100u)<W.Chance; }

	constexpr bool IsEvening(float DayProgress) { return DayProgress>=.5f && DayProgress<.8f; }   // sunset .. 01:00
	inline constexpr float QuietBunkM=15.f;       // from benches and generators
	inline constexpr float SpeakM=6.f;            // how near one has to be to speak
	inline constexpr float BesideM=30.f;          // a player "with" the person
	inline constexpr float LowMood=65.f;          // below this somebody may lie awake
	inline constexpr float LiftCap=15.f;          // no person climbs higher than this
	inline constexpr float BolderBy=5.f;          // Calm
	inline constexpr float LooseHours=10.f;       // an animal that broke out is news for this long
	inline constexpr float RunsHours=1.f;         // and runs for this long: until then it is not home
	inline constexpr float CarrionPressure=35.f;  // from here on waste is worth talking about
	inline constexpr float SmellCm=30000.f;       // one Smell counts like noise heard this far
}
