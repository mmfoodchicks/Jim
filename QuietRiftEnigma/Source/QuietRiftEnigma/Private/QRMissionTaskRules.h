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
			"{Who}: \"We are stuck on {For}. I need {What} in my hands to see how it was made. One came down with {Place}, {Dir}.\"",
			"Level PartsMissing:{Item} <= 0", "Bring {What} from {Place} to the Research Bench", "", 120.f, 2.f,
			"{Who} works on something else for now. {For} has to wait.", "Mood -3",
			"XP 12; Mood 5; Leader 8; Morale 1", "{Who}: \"So that is how they did it. Now we can make our own.\"", {}, 0, {} }, "Researcher", 70 },
		{ { "PT_COLLECT_RESEARCH_SAMPLE", "Show Me One", Sort::World, From::Event, Voice::Camp, "",
			"Roster >= 1",
			"{Who}: \"For {For} I would have to see {What} with my own eyes. A drawing doesn't help. Bring me one, any one.\"",
			"Peak Seen >= 1", "Find and pick up {What}", "", 120.f, 3.f,
			"{Who} has turned to something else. {For} has to wait.", "",
			"XP 10; Mood 4; Leader 5", "{Who}: \"Not at all what I had drawn. Good. Now {For} makes sense.\"", {}, 0, {} }, "Researcher", 50 },

		// ── Engineer Collect ────────────────────────────────
		{ { "PT_COLLECT_ENGINEER_BENCH", "Held Up", Sort::Site, From::Event, Voice::Camp, "",
			"Roster >= 1",
			"{Who}: \"{For} stands still. It wants {What}, {N} more of it, and the stores don't have that.\"",
			"Level Supplied >= 1", "Bring {For} what it waits for: {N} {What}", "", 48.f, .5f,
			"{For} still stands still. {Who} has put something else on the list.", "Mood -4",
			"XP 8; Mood 5; Leader 4", "{Who}: \"It runs again. Thank you.\"", {}, 0, {} }, "Engineer", 70 },
		{ { "PT_COLLECT_ENGINEER_REPAIR", "Wind Through The Walls", Sort::Site, From::Event, Voice::Camp, "",
			"WallsWorn >= 3 and Roster >= 1",
			"{Who}: \"I counted {N} pieces of wall and roof that won't stand another storm. Most of them want {What}. Give me that, and a hand.\"",
			"Level WallsWorn <= 0", "Repair every worn wall, roof and gate. Most of them want {What}", "", 72.f, 2.f,
			"The walls are as thin as before. {Who} has stopped counting.", "Morale -1",
			"XP 12; Morale 1; Leader 5", "{Who}: \"Tight, all of it. Let it blow.\"", {}, 0, {} }, "Builder", 60 },

		// ── Route Safety ────────────────────────────────────
		{ { "PT_ROUTE_SAFE_HALFWAY", "A Light Half Way", Sort::World, From::Event, Voice::Camp, "",
			"Roster >= 2",
			"{Who}: \"It is {N} m to {Place}, and nothing on the way. One twisted foot in the dark and that is that. Put a light and a bunk half way, {Dir}.\"",
			"Level LampsNear:40 >= 1 and Level RestNear:40 >= 1", "Put a cabin lamp and a crew bunk half way to {Place}, {Dir}", "", 120.f, 3.f,
			"Nobody has gone out with the lamp. The way to {Place} is as dark as before.", "",
			"Road; XP 10; Mood 4; Leader 6", "{Who}: \"Now it is a way and not only a direction. People will walk it.\"", {}, 0, {} }, "Scout", 40 },
		{ { "PT_ROUTE_SAFE_HUNTER", "Something On The Way", Sort::Animal, From::Event, Voice::Camp, "",
			"Roster >= 1",
			"{Who}: \"There is {What} on the way to {Place}, {Dir}. Our people have to go past there. I would rather it was gone before they do.\"",
			"Level Near:150 >= 1 and Level Stalked:200 <= 0", "Go there and kill or drive off everything that hunts within 200 m", "", 36.f, 2.f,
			"{Who}: \"Nobody goes that way any more. We walk round it now.\"", "Morale -1",
			"XP 8; Morale 1; Leader 5", "Nothing hunts on the way to {Place} any more. {Who} has told the others.", {}, 0, {} }, "Hunter", 50 },

		// ── Build Infrastructure ────────────────────────────
		{ { "PT_BUILD_INFRA_LARDER", "Food That Keeps", Sort::Site, From::Event, Voice::Camp, "",
			"Pieces:Larder <= 0 and Roster >= 2",
			"{Who}: \"Half of what we carry home rots before anybody eats it. A drying rack or a sealed crate, and it would keep.\"",
			"Level Pieces:Larder >= 1 and Level FoodDays >= 2", "Build a drying rack, a sealed crate or a cold store, and have two days of food in the stores", "", 96.f, 2.f,
			"{Who} throws the bad half away every evening, as before.", "Mood -3",
			"Morale 2; XP 10; Leader 6", "{Who}: \"Smell that? Nothing. That is how a store should smell.\"", {}, 0, {} }, "Cook", 60 },
		{ { "PT_BUILD_INFRA_WATCH", "Eyes In The Dark", Sort::Site, From::Event, Voice::Camp, "",
			"Posts:WatchPost <= 0 and Roster:Guard >= 1",
			"{Who}: \"From the ground I see as far as the next bush. Give me something to stand on.\"",
			"Level Posts:WatchPost >= 1", "Build a watch post", "", 96.f, 2.f,
			"{Who} still stands on a box.", "Mood -3",
			"Morale 2; XP 10; Leader 6", "{Who}: \"From up there I can count the trees. Nobody walks up to us unseen any more.\"", {}, 0, {} }, "Guard", 60 },
		{ { "PT_BUILD_INFRA_SHELTER", "Somewhere To Run To", Sort::Site, From::Event, Voice::Camp, "",
			"Posts:SafeRoom <= 0 and Roster >= 3",
			"{Who}: \"When it starts, where do those go who can't fight? Under the table? We need a room with a door that holds, and something in it for a day.\"",
			"Level Posts:SafeRoom >= 1 and Level Posts:Supplied >= 1", "Build a safe room and put food, drink or medicine in it", "", 120.f, 2.f,
			"There is still no place to run to. People have picked their own corners.", "Morale -1",
			"Morale 3; XP 10; Leader 8", "{Who} has shown everybody the way to the safe room, twice. Nobody laughed.", {}, 0, {} }, "Medic", 55 },
		{ { "PT_BUILD_INFRA_RACK", "Something To Fight With", Sort::Site, From::Event, Voice::Camp, "",
			"Kits <= 1 and Roster >= 2",
			"{Who}: \"If they come tonight we throw stones. A rack where everybody can reach it, with {N} kits in it. Then whoever is nearest can take one.\"",
			"Level Pieces:Rack >= 1 and Level Kits >= {N}", "Build an emergency weapon rack and put {N} kits in it", "", 120.f, 2.f,
			"The rack is not there. {Who} keeps a few good stones by the door.", "Mood -3",
			"Morale 3; XP 10; Leader 8", "{Who} has written names on the hooks of the rack. Everybody knows theirs.", {}, 0, {} }, "Guard", 60 },
		{ { "PT_BUILD_INFRA_BUNKS", "A Bunk Each", Sort::Person, From::Event, Voice::Camp, "",
			"Unhoused >= 1",
			"{Who}: \"Not everybody here has a bunk. You can see in the morning who slept on the ground.\"",
			"Level Unhoused <= 0", "Give everybody a crew bunk of their own", "", 96.f, 2.f,
			"Some of us still sleep on the ground.", "Morale -2",
			"Morale 3; Leader 8", "{Who}: \"Everybody has a bunk. It was so quiet last night that I woke up.\"", {}, 0, {} }, "Builder", 65 },
		{ { "PT_BUILD_INFRA_LAMPS", "Light In The Yard", Sort::Site, From::Event, Voice::Camp, "",
			"Pieces:Lamp <= 1 and Roster >= 2",
			"{Who}: \"After dark I can't tell a friend from a fence post. {N} lamps where people walk, that is all I ask. Hunters see them too, I know.\"",
			"Level Pieces:Lamp >= {N}", "Have {N} cabin lamps burning in the camp", "", 96.f, 3.f,
			"{Who} has walked into the same post again.", "",
			"Morale 2; XP 6; Leader 4", "{Who}: \"Look at that. From up the hill it looks like a town.\"", {}, 0, {} }, "Builder", 40 },
		{ { "PT_BUILD_INFRA_BEDS", "Something Of Our Own", Sort::Site, From::Event, Voice::Camp, "",
			"Beds:Planted <= 1 and Roster >= 2",
			"{Who}: \"We live on what we find. One bad week, and we don't. {N} beds, sown, and there is something nobody can take from us.\"",
			"Level Beds:Planted >= {N}", "Build {N} farm beds and sow them", "", 120.f, 3.f,
			"{Who} has given the seeds to somebody who eats them.", "Mood -3",
			"Morale 2; XP 12; Leader 6; Points Agriculture 5", "{Who} goes out to the beds before breakfast now, only to look.", {}, 0, {} }, "Farmer", 55 },
		{ { "PT_BUILD_INFRA_STORE", "A Place For It", Sort::Site, From::Event, Voice::Camp, "",
			"Roster >= 2 and Pieces:Depot >= 1",
			"{Who}: \"{What}, everywhere. In the wrong stores, in the rain, under my feet. Make one depot the {For}, and I will find it again.\"",
			"Level Depots:{Item} >= 1 and Level Kept:{Item} >= {N}", "Make a depot the {For} and get {N} pieces into it", "", 72.f, 2.f,
			"{Who} still walks round the camp twice for every piece.", "Mood -3",
			"XP 10; Mood 5; Leader 5", "{Who}: \"One place for it. You won't believe how much of the day that was.\"", {}, 0, {} }, "Hauler", 45 },
		{ { "PT_BUILD_INFRA_POWER", "Not Enough To Go Round", Sort::Site, From::Event, Voice::Camp, "",
			"PowerShort >= 1 and Roster >= 1",
			"{Who}: \"Something on the grid gets no power. Either we make more of it, or somebody switches something off.\"",
			"Level PowerShort <= 0", "Give everything on the grid the power it needs", "", 72.f, 2.f,
			"The grid still flickers. {Who} has got used to it.", "Mood -3",
			"XP 12; Morale 1; Leader 6", "{Who}: \"Steady. You could set a clock by it.\"", {}, 0, {} }, "Engineer", 60 },
		{ { "PT_BUILD_INFRA_LAB", "A Table To Think At", Sort::Site, From::Event, Voice::Camp, "",
			"Pieces:Lab <= 0 and Roster >= 1",
			"{Who}: \"We pick things up, look at them and put them down again. With a Research Bench I could tell you what they are.\"",
			"Level Pieces:Lab >= 1", "Build a Research Bench", "", 96.f, 2.f,
			"{Who} still makes notes on their knees.", "Mood -3",
			"Morale 1; XP 12; Leader 6", "{Who}: \"Paper, light, a flat table. I had forgotten what that does to a head.\"", {}, 0, {} }, "Researcher", 60 },

		// ── Classify Entity ─────────────────────────────────
		{ { "PT_CLASSIFY_ANIMAL", "What Is That Thing", Sort::Animal, From::Event, Voice::Camp, "",
			"Roster >= 1",
			"{Who}: \"I saw {What} {Dir}. Nobody here knows the first thing about it. Is that food, or are we?\"",
			"Peak Known >= 1", "Find {What} and study it (hold V)", "", 96.f, 1.f,
			"Nobody has gone to look. {Who} calls it \"that thing\" now.", "",
			"Points Ecology 15; XP 10", "{Who} has copied your notes on {What} into the big book. \"Now we know what we are looking at.\"", {}, 0, {} }, "Hunter", 38 },
		{ { "PT_CLASSIFY_PLANT", "No Page About It", Sort::Site, From::Event, Voice::Camp, "",
			"Roster >= 1",
			"{Who}: \"There grows {What} {Dir}, and we have no page about it. Look at it closely for me, leaf by leaf.\"",
			"Peak Known >= 1", "Find {What} and study it (hold V)", "", 96.f, 1.f,
			"The page about it stays empty.", "",
			"Points Agriculture 12; XP 8", "{Who} has pressed a leaf between two boards and written under it what you saw.", {}, 0, {} }, "Farmer", 32 },
		{ { "PT_CLASSIFY_FOOD", "Can We Eat This?", Sort::Site, From::Event, Voice::Camp, "",
			"Foods:Any >= 1 and Pieces:Lab >= 1 and Roster >= 1",
			"{Who}: \"{What} lies in the stores, and nobody dares to cook it. Put a piece on the Research Bench before somebody gets hungry enough to try.\"",
			"Peak Tested >= 1", "Have {What} tested at the Research Bench", "", 72.f, 1.f,
			"{Who} has pushed the sack to the back of the store.", "",
			"Points Food 12; XP 10; Morale 1", "{Who}: \"Now it says on the jar what is in the jar.\"", {}, 0, {} }, "Cook", 45 },

		// ── Rescue / Recover ────────────────────────────────
		{ { "PT_RESCUE_SURVIVOR", "Smoke Where Nobody Lives", Sort::Choice, From::Place, Voice::Subject, "",
			"Roster >= 1",
			"{Who}: \"There is smoke {Dir}, thin, like from a very small fire. None of ours is out there.\"",
			"Peak Near:35 >= 1", "Look who is there, {Dir}",
			"{Name}: \"You are real. ... I came down with {Place}. The others went to find help. That was days ago. I can walk, a little.\"",
			48.f, 5.f, "The smoke is gone. Nobody went to look.", "Morale -3", "", "", {}, 3,
			{
				{ "\"Come with me. We have a fire\"", "They walk with you, and they are weak. One more to feed.",
					"Peak Home:60 >= 1", "Bring {Name} to the camp", "",
					"Join; Morale 3; Leader 8; Compass Compassion 1", "{Name} sat down by the fire, held a cup in both hands and has not let go of it since." },
				{ "\"Take this. {Camp} will let you in\"", "Medicine from your pack. They walk there alone.",
					"", "", "MED_*=1", "Part; Trust 8; Leader 4; Compass Compassion 1",
					"{Name} set out for {Camp} with a clean bandage and your name to say at the gate.",
					0, "", "", "Arrived:0 >= 1", "There is no camp that would let them in." },
				{ "\"I can't help you\"", "The camp will hear of it.",
					"", "", "", "Part; Morale -4; Compass Isolation 1", "{Name} nodded as if they had known it. The fire is out by now." },
			} }, "Scout", 78 },
		{ { "PT_RESCUE_REMAINS", "A Name On The Wall", Sort::Person, From::Event, Voice::Subject, "",
			"Roster >= 2",
			"{Name}: \"My bunk mate came down with {Place}, {Dir}. I know what is left there. I still want the name tag.\"",
			"Peak Used >= 1 and Peak Back >= 1", "Find the name tag at {Place}, then bring it to {Name}", "", 96.f, 8.f,
			"{Name} does not talk about {Place} any more.", "Mood -5",
			"Lift 4; Calm; Morale 2; Leader 5", "{Name} has hung the tag up by the door. By the evening there were three more beside it.",
			{ 1, "Pick up", "Name tag", QRQuest::Look::Token, 16.f, "", .16f }, 0, {} }, "Medic", 36 },

		// ── Defend Window ───────────────────────────────────
		{ { "PT_DEFEND_RAID", "They Are On Their Way", Sort::Site, From::Event, Voice::Camp, "",
			"Roster >= 1",
			"{Who}: \"{Camp} has people on the way to us. A guard, two kits in a rack, a shelter with something in it, whole walls, medicine, two lamps. Have {N} of these six when they get here.\"",
			"Peak Ready >= {N} and Level Passed >= 1", "Have {N} of these: guard, 2 kits, stocked shelter, whole walls, medicine, 2 lamps. Then lose nothing", "", 60.f, .5f,
			"It is over. {Who} has written down what we lacked, and it is not a short list.", "Morale -1",
			"Morale 4; XP 12; Leader 15; Compass Security 1", "{Who}: \"They came, and we were ready, and everybody saw that. That is worth more than the walls.\"", {}, 0, {} }, "Guard", 100 },
		{ { "PT_DEFEND_STORM", "Doors Shut", Sort::Site, From::Event, Voice::Camp, "",
			"Roster >= 1",
			"{Who}: \"{What} is coming, in about {For}. Whole walls, food for a day, a bunk for everybody. Then the doors shut.\"",
			"Peak Ready >= 3 and Level Passed >= 1",
			"Have whole walls, food for a day and a bunk for everybody. Then sit it out", "", 40.f, 4.f,
			"It has blown over. {Who}: \"That was luck. I don't like to live on luck.\"", "",
			"Morale 3; XP 10; Leader 10", "{Who}: \"Was that all? I slept through most of it.\"", {}, 0, {} }, "Builder", 85 },

		// ── Faction Negotiation ─────────────────────────────
		{ { "PT_NEGOTIATE_SITE", "Whose Wreck Is It", Sort::Choice, From::Person, Voice::Camp, "",
			"Roster >= 1",
			"{Who}: \"{Camp} says {Place} is theirs. They had people there before us, they say. If nobody talks, somebody will get hurt over it.\"",
			"", "", "", 72.f, 8.f, "Nobody answered {Camp}. They have taken that for an answer.", "Trust -8", "", "", {}, 3,
			{
				{ "\"It is ours. We fell out of the sky with it\"", "{Camp} will hold it against us.",
					"", "", "", "Trust -8; Leader 8; Compass Extraction 1", "{Camp} took the answer without a word. Their people watch {Place} from the hill now." },
				{ "\"One day you, one day we\"", "You have to go to their gate and say it there.",
					"Peak Gate:80 >= 1", "Go to the gate of {Camp} and agree on it", "", "Trust 10; Leader 10; Compass Autonomy 1",
					"{Camp} agrees: one day they, one day we. Nobody has to carry a rifle to {Place} any more." },
				{ "\"Then have it\"", "Our people walked there for nothing.",
					"", "", "", "Trust 12; Morale -3; Compass Compassion 1", "{Camp} had not counted on a yes. They will remember it. So will ours." },
			} }, "Scout", 50 },
		{ { "PT_NEGOTIATE_WATER", "Down The Stream", Sort::Choice, From::Person, Voice::Camp, "",
			"Roster >= 2",
			"{Who}: \"{Camp} draws its water below us. It comes down to them brown, they say: ash, dye, our washing. I went and looked. They are right.\"",
			"", "", "", 72.f, 10.f, "The water runs down brown, as before. {Camp} has stopped asking.", "Trust -8; Morale -1", "", "", {}, 3,
			{
				{ "Filter what we let out", "Four pieces of charcoal from your pack or the stores.",
					"", "", "MAT_CHARCOAL_CHUNK=4", "Trust 10; Leader 6; Compass Infrastructure 1; Points Water 5",
					"{Who} has dug a pit and filled it with charcoal and sand. What runs out below you could wash a shirt in." },
				{ "Show them how to clean it", "A walk to their gate.",
					"Peak Gate:80 >= 1", "Go to the gate of {Camp} and show them how to filter water", "", "Trust 6; Aid Water 4; Leader 6; Compass Science 1",
					"Two people of {Camp} wrote down every word. They have clean water tonight, and it did not cost us a drop." },
				{ "\"Boil it. We do\"", "{Camp} will remember how you said it.",
					"", "", "", "Trust -8; Compass Autonomy 1", "{Camp} boils its water now, and tells everybody who passes why." },
			} }, "Farmer", 45 },
		{ { "PT_NEGOTIATE_ROUTE", "Their Way, Our Yard", Sort::Choice, From::Person, Voice::Camp, "",
			"Roster >= 2",
			"{Who}: \"People of {Camp} walk right through the camp to get to {Place}. At night too. There is no other way, they say.\"",
			"", "", "", 72.f, 10.f, "They still walk through. Nobody greets them any more.", "Trust -4; Morale -1", "", "", {}, 3,
			{
				{ "\"Let them walk\"", "Some of ours don't like strangers between the huts.",
					"", "", "", "Trust 8; Morale -2; Compass Autonomy 1", "They nod when they pass now. One of them left a mended pot by the door." },
				{ "\"Round the outside, and by day\"", "It costs them an hour each way.",
					"", "", "", "Trust -4; Morale 2; Compass Security 1", "{Camp} walks round the outside. It is quiet at night again." },
				{ "Find them a better way", "Walk it yourself: {Dir}.",
					"Peak Near:60 >= 1", "Go to {Place} and find a way round the camp", "", "Mark Landmark; Trust 10; Leader 8; Compass Infrastructure 1",
					"You have marked a way that is shorter for them and does not touch our yard. {Camp} uses it from today." },
			} }, "Guard", 45 },
		{ { "PT_NEGOTIATE_THIEF", "Caught In The Stores", Sort::Choice, From::Person, Voice::Camp, "",
			"Roster >= 2 and Pieces:Depot >= 1",
			"{Who}: \"We caught somebody of {Camp} in the stores last night, both arms full. They sit by the fire and look at the ground.\"",
			"", "", "", 36.f, 12.f, "Somebody opened the door for them in the night. {Camp} has not said a word about it.", "Morale -2", "", "", {}, 3,
			{
				{ "\"Go home. Don't come back\"", "Ours will ask why we lock anything at all.",
					"", "", "", "Trust 6; Morale -2; Compass Autonomy 1", "They ran the first hundred metres. {Camp} knows that you let them." },
				{ "Give them a full bag and send them home", "Four portions of food from your pack or the stores.",
					"", "", "FOD_*=4", "Trust 12; Aid Food 4; Compass Compassion 1", "They could not look at you. {Camp} has hungry people, more than they had told us." },
				{ "Take the matter to {Camp}", "A walk to their gate. They will have to answer for it.",
					"Peak Gate:80 >= 1", "Go to the gate of {Camp} and tell them what happened", "", "Trust -4; Morale 3; Leader 8; Compass Security 1",
					"{Camp} has apologised, stiffly and in front of everybody. Ours liked to hear that." },
			} }, "Guard", 48 },
		{ { "PT_NEGOTIATE_DEAL", "Short Weight", Sort::Choice, From::Person, Voice::Camp, "",
			"Roster >= 1",
			"{Who}: \"{Camp} says our last goods were not worth what we took for them. They say it politely. For now.\"",
			"", "", "", 72.f, 10.f, "{Camp} got no answer. They weigh everything twice now.", "Trust -8", "", "", {}, 3,
			{
				{ "Make it good", "Six pieces of material or parts from your pack or the stores.",
					"", "", "MAT_*,CMP_*=6", "Trust 10; Leader 4; Compass Infrastructure 1", "{Camp} weighed it, and then shook hands. The next deal will be easier." },
				{ "Look at it together", "A walk to their gate.",
					"Peak Gate:80 >= 1", "Go to the gate of {Camp} and look at the goods", "", "Trust 5; Leader 8; Compass Science 1",
					"It was the scale. You both laughed, they a little later than you." },
				{ "\"A deal is a deal\"", "They may not come back.",
					"", "", "", "Trust -6; Compass Extraction 1", "{Camp} has put the matter down in writing. That is never good." },
			} }, "Hauler", 45 },

		// ── Site Extraction ─────────────────────────────────
		{ { "PT_SITE_EXTRACTION_SITE", "What It Keeps", Sort::Site, From::Place, Voice::Camp, "",
			"Pieces:Lab >= 1 and Roster >= 2",
			"{Who}: \"If what I read is right, there is {What} inside {Place}, {Dir}. We can't make such a thing, and we never will. Somebody would have to go in and carry it out.\"",
			"Peak Near:60 >= 1 and Gain Stock:{Item} >= 1", "Take {What} out of {Place} and bring it to a depot. The place feels you coming", "", 120.f, 5.f,
			"{Who} has rolled up the drawings of {Place} again.", "Mood -3",
			"Points Remnant 25; XP 15; Leader 15; Morale 2", "{Who}: \"It hums. Do you hear that? It is not connected to anything.\"", {}, 0, {} }, "Researcher", 48 },

		// ── Leader Recovery ─────────────────────────────────
		{ { "PT_DEBUFF_RECOVERY_LEADER", "One Good Day", Sort::Person, From::Event, Voice::Subject, "",
			"Roster >= 2",
			"{Who}: \"Nobody did what {Name} asked for, and it shows. A day of real work would help, with somebody there who sees it.\"",
			"Peak Beside >= 3", "Give {Name} field work, and stay near while they finish three tasks", "", 60.f, 1.f,
			"{Name} works on alone, and says so.", "Mood -4",
			"Ease; Calm; Mood 8; Leader 6", "{Name}: \"You didn't have to stand there the whole time.\" They were glad that you did.", {}, 0, {} }, "Unassigned", 66 },
		{ { "PT_DEBUFF_RECOVERY_SHAKEN", "Steady Hands", Sort::Person, From::Event, Voice::Subject, "",
			"Roster >= 2",
			"{Who}: \"{Name} is still shaking. Give them their own work, nothing dangerous, and stay near.\"",
			"Peak Beside >= 3", "Stay near {Name} while they finish three tasks", "", 36.f, 2.f,
			"{Name} keeps their hands in their pockets when somebody looks.", "Mood -4",
			"Calm; Lift 2; Mood 8", "{Name} held up both hands, flat, and looked at them for a while. Nothing moved.", {}, 0, {} }, "Medic", 62 },
		{ { "PT_DEBUFF_RECOVERY_GREEN", "New At The Desk", Sort::Person, From::Event, Voice::Subject, "",
			"GreenHeads >= 1 and Roster >= 2",
			"{Who}: \"{Name} has a desk now, and no idea what to do with it. Take them out where the work is. Nobody learns that from a book.\"",
			"Peak Beside >= 5", "Give {Name} field work, and stay near while they finish five tasks", "", 72.f, 2.f,
			"{Name} is still learning it the hard way.", "Mood -3",
			"XP 30; Calm; Mood 6; Leader 8", "{Name} gave three orders today, and none of them twice.", {}, 0, {} }, "Unassigned", 50 },

		// ── Stockpile Target ────────────────────────────────
		{ { "PT_STOCKPILE_STORE", "Enough For A Bad Week", Sort::Site, From::Event, Voice::Camp, "",
			"Roster >= 2",
			"{Who}: \"For as many as we are I want {N} pieces in the {For}, and not only for one afternoon.\"",
			"Level Kept:{Item} >= {N} and Held Days >= 1", "Bring the {For} up to {N} pieces and keep it there for a day", "", 96.f, 2.f,
			"The {For} is as thin as before. {Who} hands things out one by one.", "Morale -1",
			"Morale 2; XP 10; Leader 6", "{Who}: \"Full, and still full this morning. I could get used to that.\"", {}, 0, {} }, "Hauler", 50 },
		{ { "PT_STOCKPILE_FOOD", "Counting Portions", Sort::Site, From::Event, Voice::Camp, "",
			"FoodDays <= 2 and Roster >= 2",
			"{Who}: \"I count the portions every evening, and I don't like what I count. {N} days ahead, for a whole day, and I will stop counting.\"",
			"Level FoodDays >= {N} and Held Days >= 1", "Have food for {N} days in the stores and keep it there for a day", "", 96.f, 2.f,
			"{Who} still counts the portions, and counts them small.", "Morale -2",
			"Morale 3; XP 10; Leader 6", "{Who} did not count tonight. People ate slowly, for once.", {}, 0, {} }, "Cook", 68 },

		// ── Micro Research ──────────────────────────────────
		{ { "PT_MICRO_RESEARCH_STUDY", "A Small Thing", Sort::Site, From::Event, Voice::Camp, "",
			"Pieces:Lab >= 1 and Roster >= 1",
			"{Who}: \"{What}. It is a small thing, but small things add up. It takes {For} and a few quiet hours at the Research Bench.\"",
			"Gain Study:{Item} >= 1", "Finish the study \"{What}\" at the Research Bench", "", 96.f, 1.f,
			"{Who} has put the sheet back into the drawer.", "",
			"XP 8; Mood 3", "{Who}: \"Written down, and tried twice. From today we do it like that.\"", {}, 0, {} }, "Researcher", 36 },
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
