#pragma once
// The 12 repeatable missions of DT_ProceduralMissionTemplates.csv (Mission and
// Leadership Bible, section 4): what the camp asks for when it lacks
// something. A task is a row like a side quest (QRMissionQuestRules.h) and is
// run by the same hands (UQRMissionQuests), so its clauses, effects, things
// and answers mean the same. No engine types in here. Which row fits the camp
// right now, and with which names: UQRMissionQuests::Lacks (QRMissionTasks.cpp).
// Test: Tools/Tests/task_rules.cpp.
//
// The sheet gives each kind its reason, its parameters and what comes of it.
// One kind has several rows here, because "build what is missing" is another
// sentence for a bunk than for a watch post. Words and numbers are ours.
//
// The law of rewards (bible, section 1) holds as for the side quests: what was
// built, learned or carried home is the reward itself. On top come practice,
// the mood of whoever asked, and what the camp thinks of its leader.
#include "QRContractRules.h"
#include "QRMissionQuestRules.h"

namespace QRTask
{
	using QRQuest::Sort;
	using QRQuest::From;
	using QRQuest::Voice;

	// For a task From says: Event = everybody hears it at once, Person =
	// somebody would like a word first, Place = it lies somewhere, and only a
	// player's map knows where exactly.
	struct Case
	{
		QRQuest::Quest Rule;
		const char* Role;      // EQRNPCRole: whose work it is, who speaks of it
		int Weight;            // 0..100, what it is worth when the lack is at its worst
	};

	// Names in the texts besides those of the side quests:
	//   {For}  what it is for: the bench, the research, the store
	// and in a goal: {Item} the id it is about, {N} the number.
	inline constexpr std::string_view Names[] = { "Name", "Who", "Place", "Dir", "Camp", "What", "N", "For" };

	// The kinds of the sheet. The same kind never comes twice in a row.
	inline constexpr std::string_view Kinds[] = { "PT_COLLECT_RESEARCH", "PT_COLLECT_ENGINEER", "PT_ROUTE_SAFE", "PT_BUILD_INFRA",
		"PT_CLASSIFY", "PT_RESCUE", "PT_DEFEND", "PT_NEGOTIATE", "PT_SITE_EXTRACTION", "PT_DEBUFF_RECOVERY", "PT_STOCKPILE", "PT_MICRO_RESEARCH" };
	inline constexpr int KindCount = int(std::size(Kinds));
	// "PT_BUILD_INFRA_RACK" -> 3. -1 = none of them.
	constexpr int KindOf(std::string_view Id)
	{
		for (int I=0; I<KindCount; ++I)
			if (Id.substr(0,Kinds[I].size())==Kinds[I] && (Id.size()==Kinds[I].size() || Id[Kinds[I].size()]=='_')) return I;
		return -1;
	}

	inline constexpr Case Table[] =
	{
		// ── Research Collect ────────────────────────────────
		{ { "PT_COLLECT_RESEARCH_PART", "A Part To Copy", Sort::World, From::Place, Voice::Camp, "",
			"Pieces:Lab >= 1 and Roster >= 1",
			"{Who}: \"I can't get any further with {For}. If I had {What} to take apart, maybe. There should be one at {Place}, {Dir}.\"",
			"Level PartsMissing:{Item} <= 0", "Bring {What} from {Place} to the Research Bench", "", 120.f, 2.f,
			"{Who} works on something else for now. {For} has to wait.", "Mood -3",
			"XP 12; Mood 5; Leader 8; Morale 1", "{Who}: \"Oh, it's a press fit. I've been trying to weld it. Give me a day.\"", {}, 0, {} }, "Researcher", 70 },
		{ { "PT_COLLECT_RESEARCH_SAMPLE", "Show Me One", Sort::World, From::Event, Voice::Camp, "",
			"Roster >= 1",
			"{Who}: \"I've been drawing {What} from memory for {For} and I don't think I've got it right. Can you bring me one? Any one, I don't mind.\"",
			"Peak Seen >= 1", "Find and pick up {What}", "", 120.f, 3.f,
			"{Who} has started on another job. {For} will have to wait.", "",
			"XP 10; Mood 4; Leader 5", "{Who}: \"I had it upside down. All right, {For}, from the top.\"", {}, 0, {} }, "Researcher", 50 },

		// ── Engineer Collect ────────────────────────────────
		{ { "PT_COLLECT_ENGINEER_BENCH", "Held Up", Sort::Site, From::Event, Voice::Camp, "",
			"Roster >= 1",
			"{Who}: \"{For} is stopped. It takes {What} and we're {N} short. I've looked in every depot, twice.\"",
			"Level Supplied >= 1", "Bring {For} what it needs: {N} {What}", "", 48.f, .5f,
			"{For} is still stopped. {Who} has gone to do something else.", "Mood -4",
			"XP 8; Mood 5; Leader 4", "{Who}: \"It's running. I'll be here all night now, thanks for that.\"", {}, 0, {} }, "Engineer", 70 },
		{ { "PT_COLLECT_ENGINEER_REPAIR", "Wind Through The Walls", Sort::Site, From::Event, Voice::Camp, "",
			"WallsWorn >= 3 and Roster >= 1",
			"{Who}: \"There are {N} bits of wall and roof I can put my thumb through. Bring {What}, mostly. And somebody to hold the ladder.\"",
			"Level WallsWorn <= 0", "Repair every worn wall, roof and gate. Most of them need {What}", "", 72.f, 2.f,
			"Nobody mended the walls. {Who} has moved their bunk away from the outside one.", "Morale -1",
			"XP 12; Morale 1; Leader 5", "{Who}: \"That's all of it. My arms are finished.\"", {}, 0, {} }, "Builder", 60 },

		// ── Route Safety ────────────────────────────────────
		{ { "PT_ROUTE_SAFE_HALFWAY", "A Light Half Way", Sort::World, From::Event, Voice::Camp, "",
			"Roster >= 2",
			"{Who}: \"It's {N} metres to {Place} and there's nothing on the way. I came back from there after dark last week and I walked into a tree. Put a lamp and a bunk about half way, {Dir}.\"",
			"Level LampsNear:40 >= 1 and Level RestNear:40 >= 1", "Put a cabin lamp and a crew bunk half way to {Place}, {Dir}", "", 120.f, 3.f,
			"Nobody has put up a lamp on the way to {Place}. People go by day or they don't go.", "",
			"Road; XP 10; Mood 4; Leader 6", "{Who}: \"I walked it last night to check. No trees.\"", {}, 0, {} }, "Scout", 40 },
		{ { "PT_ROUTE_SAFE_HUNTER", "Something On The Way", Sort::Animal, From::Event, Voice::Camp, "",
			"Roster >= 1",
			"{Who}: \"There's {What} on the way to {Place}, {Dir}. I'm supposed to send people past it tomorrow. Can you get rid of it before I have to tell them?\"",
			"Level Near:150 >= 1 and Level Stalked:200 <= 0", "Go there and kill or drive off everything that hunts within 200 m", "", 36.f, 2.f,
			"{Who}: \"We go round now. It's an extra hour each way.\"", "Morale -1",
			"XP 8; Morale 1; Leader 5", "The way to {Place} is clear. {Who} still wants people to go in pairs.", {}, 0, {} }, "Hunter", 50 },

		// ── Build Infrastructure ────────────────────────────
		{ { "PT_BUILD_INFRA_LARDER", "Food That Keeps", Sort::Site, From::Event, Voice::Camp, "",
			"Pieces:Larder <= 0 and Roster >= 2",
			"{Who}: \"I threw out a whole sack this morning. It was fine on Tuesday. We need a drying rack, or a crate that shuts.\"",
			"Level Pieces:Larder >= 1 and Level FoodDays >= 2", "Build a drying rack, a sealed crate or a cold store, and have two days of food in the stores", "", 96.f, 2.f,
			"{Who} is still throwing food out every evening.", "Mood -3",
			"Morale 2; XP 10; Leader 6", "{Who}: \"Come and smell this. No, come on. It doesn't smell of anything.\"", {}, 0, {} }, "Cook", 60 },
		{ { "PT_BUILD_INFRA_WATCH", "Eyes In The Dark", Sort::Site, From::Event, Voice::Camp, "",
			"Posts:WatchPost <= 0 and Roster:Guard >= 1",
			"{Who}: \"I'm on watch and I can see one bush. I know that bush very well by now. Build me something to stand on.\"",
			"Level Posts:WatchPost >= 1", "Build a watch post", "", 96.f, 2.f,
			"{Who} still stands on a box.", "Mood -3",
			"Morale 2; XP 10; Leader 6", "{Who}: \"You can see right down to the water from up there. Bring a coat if you come up, it's windy.\"", {}, 0, {} }, "Guard", 60 },
		{ { "PT_BUILD_INFRA_SHELTER", "Somewhere To Run To", Sort::Site, From::Event, Voice::Camp, "",
			"Posts:SafeRoom <= 0 and Roster >= 3",
			"{Who}: \"Last time the alarm went I got under a table. There were four of us under it. Can we have a room with a proper door? And put some food in it.\"",
			"Level Posts:SafeRoom >= 1 and Level Posts:Supplied >= 1", "Build a safe room and put food, drink or medicine in it", "", 120.f, 2.f,
			"There is no safe room. Everybody has picked a table.", "Morale -1",
			"Morale 3; XP 10; Leader 8", "{Who} made everybody walk to the safe room and back, twice, and timed it.", {}, 0, {} }, "Medic", 55 },
		{ { "PT_BUILD_INFRA_RACK", "Something To Fight With", Sort::Site, From::Event, Voice::Camp, "",
			"Kits <= 1 and Roster >= 2",
			"{Who}: \"If they come tonight, what do I pick up? I'm asking. Put a rack where we can all get at it, {N} kits.\"",
			"Level Pieces:Rack >= 1 and Level Kits >= {N}", "Build an emergency weapon rack and put {N} kits in it", "", 120.f, 2.f,
			"There's no rack. {Who} has put a pile of stones by the door.", "Mood -3",
			"Morale 3; XP 10; Leader 8", "{Who} has written names on the hooks of the rack. Two people have already swapped.", {}, 0, {} }, "Guard", 60 },
		{ { "PT_BUILD_INFRA_BUNKS", "A Bunk Each", Sort::Person, From::Event, Voice::Camp, "",
			"Unhoused >= 1",
			"{Who}: \"I've been on the ground for a week. There aren't enough bunks. I don't mind whose turn it is, but it isn't mine again.\"",
			"Level Unhoused <= 0", "Give everybody a crew bunk of their own", "", 96.f, 2.f,
			"There still aren't enough bunks. {Who} has stopped asking.", "Morale -2",
			"Morale 3; Leader 8", "{Who}: \"I slept through breakfast. Nobody saved me any.\"", {}, 0, {} }, "Builder", 65 },
		{ { "PT_BUILD_INFRA_LAMPS", "Light In The Yard", Sort::Site, From::Event, Voice::Camp, "",
			"Pieces:Lamp <= 1 and Roster >= 2",
			"{Who}: \"I said good evening to a post last night. Could we have {N} lamps, where people walk? Hunters will see them, I know that.\"",
			"Level Pieces:Lamp >= {N}", "Have {N} cabin lamps burning in the camp", "", 96.f, 3.f,
			"{Who} has walked into the same post again.", "",
			"Morale 2; XP 6; Leader 4", "{Who}: \"I went up the hill to look at it. You can see it from there. I'm not sure that's good, but it's nice.\"", {}, 0, {} }, "Builder", 40 },
		{ { "PT_BUILD_INFRA_BEDS", "Something Of Our Own", Sort::Site, From::Event, Voice::Camp, "",
			"Beds:Planted <= 1 and Roster >= 2",
			"{Who}: \"We came back with almost nothing three days running. I want {N} beds dug and sown before that turns into a week.\"",
			"Level Beds:Planted >= {N}", "Build {N} farm beds and sow them", "", 120.f, 3.f,
			"Nobody dug the beds. Somebody has eaten the seed.", "Mood -3",
			"Morale 2; XP 12; Leader 6; Points Agriculture 5", "{Who} is out at the beds before breakfast, telling people where not to step.", {}, 0, {} }, "Farmer", 55 },
		{ { "PT_BUILD_INFRA_STORE", "A Place For It", Sort::Site, From::Event, Voice::Camp, "",
			"Roster >= 2 and Pieces:Depot >= 1",
			"{Who}: \"I tripped over {What} again. It's in three different depots and there's some out in the rain. Can one of them be the {For}?\"",
			"Level Depots:{Item} >= 1 and Level Kept:{Item} >= {N}", "Make a depot the {For} and get {N} pieces into it", "", 72.f, 2.f,
			"{Who} is still walking round all the depots to find anything.", "Mood -3",
			"XP 10; Mood 5; Leader 5", "{Who}: \"I've been and got it and come back, and it's not even noon.\"", {}, 0, {} }, "Hauler", 45 },
		{ { "PT_BUILD_INFRA_POWER", "Not Enough To Go Round", Sort::Site, From::Event, Voice::Camp, "",
			"PowerShort >= 1 and Roster >= 1",
			"{Who}: \"Something on the grid isn't getting any power. We build another source or we turn something off, and I'm not going to be the one who tells the kitchen.\"",
			"Level PowerShort <= 0", "Give everything on the grid the power it needs", "", 72.f, 2.f,
			"The grid is still short. {Who} resets it every morning.", "Mood -3",
			"XP 12; Morale 1; Leader 6", "{Who}: \"It's been on all day. I keep going over to check.\"", {}, 0, {} }, "Engineer", 60 },
		{ { "PT_BUILD_INFRA_LAB", "A Table To Think At", Sort::Site, From::Event, Voice::Camp, "",
			"Pieces:Lab <= 0 and Roster >= 1",
			"{Who}: \"I've got a bag of things here and I can't tell you what one of them is. I need a Research Bench. I need somewhere to put the bag.\"",
			"Level Pieces:Lab >= 1", "Build a Research Bench", "", 96.f, 2.f,
			"{Who} still has the bag. It's getting heavy.", "Mood -3",
			"Morale 1; XP 12; Leader 6", "{Who}: \"A flat table! All right. First thing out of the bag.\"", {}, 0, {} }, "Researcher", 60 },

		// ── Classify Entity ─────────────────────────────────
		{ { "PT_CLASSIFY_ANIMAL", "What Is That Thing", Sort::Animal, From::Event, Voice::Camp, "",
			"Roster >= 1",
			"{Who}: \"There was {What} {Dir}. It looked at me. Does anybody know what it eats?\"",
			"Peak Known >= 1", "Find {What} and study it (hold V)", "", 96.f, 1.f,
			"Nobody has gone to look at it. {Who} won't fetch water on that side any more.", "",
			"Points Ecology 15; XP 10", "{Who} has copied your notes on {What} into the big book and wants to know how close you got.", {}, 0, {} }, "Hunter", 38 },
		{ { "PT_CLASSIFY_PLANT", "No Page About It", Sort::Site, From::Event, Voice::Camp, "",
			"Roster >= 1",
			"{Who}: \"You know {What}, {Dir}? We haven't got a page on it. Have a proper look for me, and don't lick anything.\"",
			"Peak Known >= 1", "Find {What} and study it (hold V)", "", 96.f, 1.f,
			"There is still no page on it. {Who} has left a space.", "",
			"Points Agriculture 12; XP 8", "{Who} has pressed a leaf between two boards and copied out what you saw.", {}, 0, {} }, "Farmer", 32 },
		{ { "PT_CLASSIFY_FOOD", "Can We Eat This?", Sort::Site, From::Event, Voice::Camp, "",
			"Foods:Any >= 1 and Pieces:Lab >= 1 and Roster >= 1",
			"{Who}: \"Who brought {What} in? I'm not cooking it till somebody's had it on the Research Bench. Cooking doesn't fix everything.\"",
			"Peak Tested >= 1", "Have {What} tested at the Research Bench", "", 72.f, 1.f,
			"{Who} has pushed it to the back of the store with a cross on it.", "",
			"Points Food 12; XP 10; Morale 1", "{Who}: \"Right. I've written on the jar. Read the jar, people.\"", {}, 0, {} }, "Cook", 45 },

		// ── Rescue / Recover ────────────────────────────────
		{ { "PT_RESCUE_SURVIVOR", "Smoke Where Nobody Lives", Sort::Choice, From::Place, Voice::Subject, "",
			"Roster >= 1",
			"{Who}: \"There's smoke {Dir}. Not much. I've counted, and we're all here.\"",
			"Peak Near:35 >= 1", "Look who is there, {Dir}",
			"{Name}: \"Are you from ... no, you've got a dry coat. I came down with {Place}. The others went for help. I've been keeping the fire in so they'd find me. I can walk, a bit.\"",
			48.f, 5.f, "The smoke is gone. Nobody went to look.", "Morale -3", "", "", {}, 3,
			{
				{ "\"Come with me. We have a fire\"", "They walk with you, slowly. One more to feed.",
					"Peak Home:60 >= 1", "Bring {Name} to the camp", "",
					"Join; Morale 3; Leader 8; Compass Compassion 1", "{Name} ate three bowls and fell asleep sitting up." },
				{ "\"Take this. {Camp} will let you in\"", "Medicine from your pack. They walk there alone.",
					"", "", "MED_*=1", "Part; Trust 8; Leader 4; Compass Compassion 1",
					"{Name} set out for {Camp} with a clean bandage. You told them what to say at the gate.",
					0, "", "", "Arrived:0 >= 1", "There is no camp that would let them in." },
				{ "\"I can't help you\"", "The camp will hear of it.",
					"", "", "", "Part; Morale -4; Compass Isolation 1", "{Name} asked if you could leave some wood, at least. The smoke stopped the next day." },
			} }, "Scout", 78 },
		{ { "PT_RESCUE_REMAINS", "A Name On The Wall", Sort::Person, From::Event, Voice::Subject, "",
			"Roster >= 2",
			"{Name}: \"The one from the bunk over mine came down with {Place}, {Dir}. I don't need you to look for anybody. There'd be a name tag, though, and the mother's address was on the back.\"",
			"Peak Used >= 1 and Peak Back >= 1", "Find the name tag at {Place}, then bring it to {Name}", "", 96.f, 8.f,
			"{Name} has asked for the watch on the side away from {Place}.", "Mood -5",
			"Lift 4; Calm; Morale 2; Leader 5", "{Name} hung the tag up by the door. By evening people had put up three more.",
			{ 1, "Pick up", "Name tag", QRQuest::Look::Token, 16.f, "", .16f }, 0, {} }, "Medic", 36 },

		// ── Defend Window ───────────────────────────────────
		{ { "PT_DEFEND_RAID", "They Are On Their Way", Sort::Site, From::Event, Voice::Camp, "",
			"Roster >= 1",
			"{Who}: \"{Camp} has people on the way to us. I've made a list. A guard, two kits in a rack, a stocked shelter, whole walls, medicine, two lamps. We won't get all six. Get me {N}.\"",
			"Peak Ready >= {N} and Level Passed >= 1", "Have {N} of these: guard, 2 kits, stocked shelter, whole walls, medicine, 2 lamps. Then lose nothing", "", 60.f, .5f,
			"It's over. {Who} went round with the list afterwards and read out what we didn't have.", "Morale -1",
			"Morale 4; XP 12; Leader 15; Compass Security 1", "{Who}: \"I've still got the list. I'm keeping it for next time. Is anybody hurt?\"", {}, 0, {} }, "Guard", 100 },
		{ { "PT_DEFEND_STORM", "Doors Shut", Sort::Site, From::Event, Voice::Camp, "",
			"Roster >= 1",
			"{Who}: \"{What} is coming, in about {For}. I want whole walls, food for a day and a bunk each. After that nobody opens a door.\"",
			"Peak Ready >= 3 and Level Passed >= 1",
			"Have whole walls, food for a day and a bunk for everybody. Then sit it out", "", 40.f, 4.f,
			"It has blown over. {Who}: \"We were half ready. I was holding a door shut with my back.\"", "",
			"Morale 3; XP 10; Leader 10", "{Who}: \"Is it over? Somebody could have woken me.\"", {}, 0, {} }, "Builder", 85 },

		// ── Faction Negotiation ─────────────────────────────
		{ { "PT_NEGOTIATE_SITE", "Whose Wreck Is It", Sort::Choice, From::Person, Voice::Camp, "",
			"Roster >= 1",
			"{Who}: \"{Camp} says {Place} is theirs. They say they had people there before us. Somebody of theirs had a rifle out this morning. Do we want it that badly?\"",
			"", "", "", 72.f, 8.f, "Nobody answered {Camp}. They have moved into {Place}.", "Trust -8", "", "", {}, 3,
			{
				{ "\"It's ours. We came down with it\"", "{Camp} will hold it against us.",
					"", "", "", "Trust -8; Leader 8; Compass Extraction 1", "{Camp} heard you out and left. Two of them have been sitting on the hill above {Place} since." },
				{ "\"You one day, us the next\"", "You have to go to their gate and say it there.",
					"Peak Gate:80 >= 1", "Go to the gate of {Camp} and agree on it", "", "Trust 10; Leader 10; Compass Autonomy 1",
					"{Camp} agrees: they go one day, we go the next. They have asked if we'd leave the ladder there." },
				{ "\"Then have it\"", "Our people walked there for nothing.",
					"", "", "", "Trust 12; Morale -3; Compass Compassion 1", "{Camp} came ready to argue and went home with {Place}. Ours want to know who said yes." },
			} }, "Scout", 50 },
		{ { "PT_NEGOTIATE_WATER", "Down The Stream", Sort::Choice, From::Person, Voice::Camp, "",
			"Roster >= 2",
			"{Who}: \"{Camp} takes its water downstream of us. They showed me a cup of it. Ash, dye, somebody's socks. I'd be angry too.\"",
			"", "", "", 72.f, 10.f, "The water still goes down brown. {Camp} has stopped sending people to ask.", "Trust -8; Morale -1", "", "", {}, 3,
			{
				{ "Filter what we let out", "Four pieces of charcoal from your pack or the stores.",
					"", "", "MAT_CHARCOAL_CHUNK=4", "Trust 10; Leader 6; Compass Infrastructure 1; Points Water 5",
					"{Who} has dug a pit and filled it with charcoal and sand. It has to be dug out again every month, and there's a list by the door for whose turn it is." },
				{ "Show them how to clean it", "A walk to their gate.",
					"Peak Gate:80 >= 1", "Go to the gate of {Camp} and show them how to filter water", "", "Trust 6; Aid Water 4; Leader 6; Compass Science 1",
					"Two people from {Camp} wrote it all down and made you wait while they tried it." },
				{ "\"Boil it. We do\"", "{Camp} won't like how that sounds.",
					"", "", "", "Trust -8; Compass Autonomy 1", "{Camp} boils its water now. They tell everybody who passes why they have to." },
			} }, "Farmer", 45 },
		{ { "PT_NEGOTIATE_ROUTE", "Their Way, Our Yard", Sort::Choice, From::Person, Voice::Camp, "",
			"Roster >= 2",
			"{Who}: \"There was a stranger in the yard last night, between the huts. From {Camp}, going to {Place}. They say it's the only way through.\"",
			"", "", "", 72.f, 10.f, "They still walk through. Somebody has started leaving a barrow in the way.", "Trust -4; Morale -1", "", "", {}, 3,
			{
				{ "\"Let them walk\"", "Some of ours don't like strangers between the huts.",
					"", "", "", "Trust 8; Morale -2; Compass Autonomy 1", "One of them mended the pot that stood by the door. Nobody had asked them to." },
				{ "\"Round the outside, and by day\"", "It costs them an hour each way.",
					"", "", "", "Trust -4; Morale 2; Compass Security 1", "{Camp} goes round the outside now. The ones who complained about it are sleeping again." },
				{ "Find them a better way", "Walk it yourself: {Dir}.",
					"Peak Near:60 >= 1", "Go to {Place} and find a way round the camp", "", "Mark Landmark; Trust 10; Leader 8; Compass Infrastructure 1",
					"You have marked a way round that is shorter for them. {Camp} used it the same evening." },
			} }, "Guard", 45 },
		{ { "PT_NEGOTIATE_THIEF", "Caught In The Stores", Sort::Choice, From::Person, Voice::Camp, "",
			"Roster >= 2 and Pieces:Depot >= 1",
			"{Who}: \"We caught somebody from {Camp} in the stores last night with a sack of tubers. I've sat them by the fire. They won't say who sent them. What do I do with them?\"",
			"", "", "", 36.f, 12.f, "They were gone in the morning, and the sack with them. The bolt was open from our side.", "Morale -2", "", "", {}, 3,
			{
				{ "\"Go home. Don't come back\"", "Ours will ask why there's a lock on it.",
					"", "", "", "Trust 6; Morale -2; Compass Autonomy 1", "They ran the first hundred metres. {Camp} has heard about it." },
				{ "Give them a full bag and send them home", "Four portions of food from your pack or the stores.",
					"", "", "FOD_*=4", "Trust 12; Aid Food 4; Compass Compassion 1", "They took it and asked whether it was a trick. There are more people short of food at {Camp} than we'd been told." },
				{ "Take the matter to {Camp}", "A walk to their gate. They will have to answer for it.",
					"Peak Gate:80 >= 1", "Go to the gate of {Camp} and tell them what happened", "", "Trust -4; Morale 3; Leader 8; Compass Security 1",
					"{Camp} apologised in front of everybody. They read it off a piece of paper." },
			} }, "Guard", 48 },
		{ { "PT_NEGOTIATE_DEAL", "Short Weight", Sort::Choice, From::Person, Voice::Camp, "",
			"Roster >= 1",
			"{Who}: \"{Camp} says the last lot we sent was short. I packed it, and it wasn't. They were polite about it.\"",
			"", "", "", 72.f, 10.f, "{Camp} got no answer. They weigh everything twice now, in front of us.", "Trust -8", "", "", {}, 3,
			{
				{ "Make it good", "Six pieces of material or parts from your pack or the stores.",
					"", "", "MAT_*,CMP_*=6", "Trust 10; Leader 4; Compass Infrastructure 1", "{Camp} weighed it again and shook hands. {Who} still says the first lot was right." },
				{ "Look at it together", "A walk to their gate.",
					"Peak Gate:80 >= 1", "Go to the gate of {Camp} and look at the goods", "", "Trust 5; Leader 8; Compass Science 1",
					"It was their scale. Something had built a nest under the pan." },
				{ "\"A deal is a deal\"", "They may not come back.",
					"", "", "", "Trust -6; Compass Extraction 1", "{Camp} has put it down in writing and sent us the copy." },
			} }, "Hauler", 45 },

		// ── Site Extraction ─────────────────────────────────
		{ { "PT_SITE_EXTRACTION_SITE", "What It Keeps", Sort::Site, From::Place, Voice::Camp, "",
			"Pieces:Lab >= 1 and Roster >= 2",
			"{Who}: \"If I've read this right, there's {What} inside {Place}, {Dir}. We can't make one. I wouldn't know where to start. Somebody would have to go in and carry it out, and I know what I'm asking.\"",
			"Peak Near:60 >= 1 and Gain Stock:{Item} >= 1", "Take {What} out of {Place} and bring it to a depot. It will know you're there", "", 120.f, 5.f,
			"{Who} has rolled up the drawings of {Place} and gone back to work.", "Mood -3",
			"Points Remnant 25; XP 15; Leader 15; Morale 2", "{Who}: \"It's humming. I haven't plugged it into anything.\"", {}, 0, {} }, "Researcher", 48 },

		// ── Leader Recovery ─────────────────────────────────
		{ { "PT_DEBUFF_RECOVERY_LEADER", "One Good Day", Sort::Person, From::Event, Voice::Subject, "",
			"Roster >= 2",
			"{Who}: \"{Name} asked for something and nobody did it, and now I get one word at breakfast. Take them out on a proper job. Go along. Don't talk about it, for God's sake.\"",
			"Peak Beside >= 3", "Give {Name} field work, and stay near while they finish three tasks", "", 60.f, 1.f,
			"{Name} works alone now and leaves the table early.", "Mood -4",
			"Ease; Calm; Mood 8; Leader 6", "{Name}: \"You didn't have to stand there the whole time. Same tomorrow?\"", {}, 0, {} }, "Unassigned", 66 },
		{ { "PT_DEBUFF_RECOVERY_SHAKEN", "Steady Hands", Sort::Person, From::Event, Voice::Subject, "",
			"Roster >= 2",
			"{Who}: \"{Name} dropped a full tray this morning and then stood there looking at it. Give them their usual work, somewhere safe, and stick around.\"",
			"Peak Beside >= 3", "Stay near {Name} while they finish three tasks", "", 36.f, 2.f,
			"{Name} has asked not to carry anything made of glass.", "Mood -4",
			"Calm; Lift 2; Mood 8", "{Name} poured the tea tonight and got it all in the cups.", {}, 0, {} }, "Medic", 62 },
		{ { "PT_DEBUFF_RECOVERY_GREEN", "New At The Desk", Sort::Person, From::Event, Voice::Subject, "",
			"GreenHeads >= 1 and Roster >= 2",
			"{Who}: \"{Name} has had that desk for two days and has tidied it four times. Get them out where the work is, will you?\"",
			"Peak Beside >= 5", "Give {Name} field work, and stay near while they finish five tasks", "", 72.f, 2.f,
			"{Name} has tidied the desk again.", "Mood -3",
			"XP 30; Calm; Mood 6; Leader 8", "{Name} told somebody no today, and went red, and it stayed no.", {}, 0, {} }, "Unassigned", 50 },

		// ── Stockpile Target ────────────────────────────────
		{ { "PT_STOCKPILE_STORE", "Enough For A Bad Week", Sort::Site, From::Event, Voice::Camp, "",
			"Roster >= 2",
			"{Who}: \"There are more of us now. I want {N} pieces in the {For}, and I want them to still be there the next day.\"",
			"Level Kept:{Item} >= {N} and Held Days >= 1", "Bring the {For} up to {N} pieces and keep it there for a day", "", 96.f, 2.f,
			"The {For} is nearly empty. {Who} hands things out one at a time and wants a signature.", "Morale -1",
			"Morale 2; XP 10; Leader 6", "{Who}: \"Full last night and full this morning. Who's sick? Somebody must be sick.\"", {}, 0, {} }, "Hauler", 50 },
		{ { "PT_STOCKPILE_FOOD", "Counting Portions", Sort::Site, From::Event, Voice::Camp, "",
			"FoodDays <= 2 and Roster >= 2",
			"{Who}: \"I count the portions every evening after everybody's gone, so nobody asks me. I'd like {N} days in there, and I'd like it to last till the next evening.\"",
			"Level FoodDays >= {N} and Held Days >= 1", "Have food for {N} days in the stores and keep it there for a day", "", 96.f, 2.f,
			"{Who} has started cutting the portions smaller and hoping nobody notices. They have.", "Morale -2",
			"Morale 3; XP 10; Leader 6", "{Who} went to bed without counting. There were seconds.", {}, 0, {} }, "Cook", 68 },

		// ── Micro Research ──────────────────────────────────
		{ { "PT_MICRO_RESEARCH_STUDY", "A Small Thing", Sort::Site, From::Event, Voice::Camp, "",
			"Pieces:Lab >= 1 and Roster >= 1",
			"{Who}: \"I've had an idea about this: {What}. It needs {For} and a few hours at the Research Bench with nobody asking me where things are.\"",
			"Gain Study:{Item} >= 1", "Finish the study \"{What}\" at the Research Bench", "", 96.f, 1.f,
			"{Who} has put the sheet back in the drawer, on top of the others.", "",
			"XP 8; Mood 3", "{Who}: \"It works. I tried it twice, because the first time I didn't believe it.\"", {}, 0, {} }, "Researcher", 36 },
	};
	inline constexpr int Count = int(std::size(Table));

	// ── All three tables ─────────────────────────────────────────
	// One number for a row of any: side quests first, then these, then the
	// contracts of the other camps (QRContractRules.h). It is what the things
	// out there tell guests. Never saved.
	inline constexpr int FirstContract = QRQuest::Count+Count;
	inline constexpr int RowCount = FirstContract+QRContract::Count;
	constexpr const QRQuest::Quest* RowAt(int Index)
	{
		return Index<0 || Index>=RowCount ? nullptr : Index<QRQuest::Count ? &QRQuest::Table[Index]
			: Index<FirstContract ? &Table[Index-QRQuest::Count].Rule : &QRContract::Table[Index-FirstContract].Rule;
	}
	constexpr int RowOf(std::string_view Id)
	{
		for (int I=0; I<RowCount; ++I) if (Id==RowAt(I)->Id) return I;
		return -1;
	}
	constexpr bool IsTask(int Index) { return Index>=QRQuest::Count && Index<FirstContract; }
	constexpr bool IsTask(const QRQuest::Quest& Rule) { return KindOf(Rule.Id)>=0; }
	// It lies somewhere nobody has on a map yet: people only know the direction.
	constexpr bool Rumoured(const QRQuest::Quest& Rule) { return (IsTask(Rule) || QRContract::Is(Rule)) && Rule.By==From::Place && !QRQuest::HasStranger(Rule); }
	// Somebody waits out there, alone, and is brought in by a player.
	constexpr bool OutThere(const QRQuest::Quest& Rule) { return QRQuest::HasStranger(Rule) ? IsTask(Rule) : QRContract::HasWalker(Rule); }

	// A goal with its id and number in place. False: too long, or it names
	// something else.
	template <size_t Size>
	constexpr bool Put(char (&Out)[Size], std::string_view Goal, std::string_view Item, int Number)
	{
		size_t At=0;
		Out[0]='\0';
		const auto Add=[&](std::string_view Part)
		{
			if (At+Part.size()>=Size) return false;
			for (const char C : Part) Out[At++]=C;
			Out[At]='\0';
			return true;
		};
		while (!Goal.empty())
		{
			const size_t Open=Goal.find('{');
			if (!Add(Goal.substr(0,Open))) return false;
			if (Open==std::string_view::npos) return true;
			const size_t Close=Goal.find('}',Open);
			if (Close==std::string_view::npos) return false;
			const std::string_view Name=Goal.substr(Open+1,Close-Open-1);
			if (Name=="Item") { if (Item.empty() || !Add(Item)) return false; }
			else if (Name=="N")
			{
				char Digits[12]={};
				int Num=0;
				for (int Left=std::max(Number,0); Num==0 || Left>0; Left/=10) Digits[10-Num++]=char('0'+Left%10);
				if (!Add(std::string_view(Digits+11-Num,size_t(Num)))) return false;
			}
			else return false;
			Goal.remove_prefix(Close+1);
		}
		return true;
	}

	// ── What the camp lacks ─────────────────────────────────
	// 0 = nothing, 1 = everything.
	constexpr float Lack(int Have, int Want) { return Want<=0 ? 0.f : std::clamp(1.f-float(Have)/float(Want),0.f,1.f); }
	// For so many people.
	constexpr int KitsFor(int Heads)  { return std::clamp(Heads/3,2,6); }
	constexpr int LampsFor(int Heads) { return std::clamp(1+Heads/3,2,5); }
	constexpr int BedsFor(int Heads)  { return std::clamp(Heads/2,2,6); }
	inline constexpr int FoodDays=3;            // what a camp should have ahead
	inline constexpr int StrayPieces=8;         // from here on they want a store of their own
	inline constexpr int StoreStep=30;          // no single task asks for more than this on top
	inline constexpr int ReadyMost=6;           // guard, kits, shelter, walls, medicine, light
	constexpr int ReadyFor(int Now) { return std::clamp(Now+2,3,ReadyMost); }

	// Not every day somebody lights a fire out there: about one in three, and
	// never on the first two days.
	constexpr bool Smoke(unsigned Day, unsigned World) { return Day>2 && ((Day*2654435761u)^(World*40503u))/65536u%3u==0u; }

	// ── When one comes ──────────────────────────────────────
	// They run beside the side quests and have slots and a clock of their own.
	inline constexpr int   MaxOpen=2;
	inline constexpr float FirstAfterHours=10.f;  // the first hours belong to staying alive
	inline constexpr float GapHours=4.f;          // from one to the next
	inline constexpr int   UrgentFrom=75;         // people on the way, a storm, somebody alone out there
	inline constexpr int   LeastScore=22;         // below this the camp has no reason to ask
	inline constexpr int   Pressing=55;           // from this score on nobody goes hunting instead
	inline constexpr int   Remembers=6;           // what the last tasks were about
	constexpr bool Urgent(const Case& C) { return C.Weight>=UrgentFrom; }
	constexpr bool Urgent(const QRQuest::Quest& Rule)
	{
		for (const Case& Each : Table) if (std::string_view(Each.Rule.Id)==Rule.Id) return Urgent(Each);
		return false;
	}
	constexpr bool MayBegin(int Open, float HoursSinceLast, bool bUrgent)
	{
		return bUrgent ? Open<MaxOpen+1 && HoursSinceLast>=.5f : Open<MaxOpen && HoursSinceLast>=GapHours;
	}
	// Need 0..1: how bad it is. What ran often, and what is not that bad, waits.
	constexpr int Score(const Case& C, float Need, int TimesBefore, unsigned Roll)
	{
		return Need<=0.f ? 0 : int(float(C.Weight)*(.4f+.6f*std::min(Need,1.f)))-3*std::min(TimesBefore,4)+int(Roll%10u);
	}

	// ── A way with a light half way ─────────────────────────
	inline constexpr int   MostRoads=4;
	inline constexpr float RoadCm=2500.f;       // to both sides of it
	inline constexpr float RoadPace=1.12f;      // people walk faster along it
	inline constexpr float HalfwayM=40.f;       // as in the goal: how near the lamp has to stand
}
