#pragma once

// The contracts of the other camps (Mission and Leadership Bible 1.4.1, section
// 5; DT_MissionsFactionContracts.csv, FQ_001 to FQ_024), engine-free: what each
// one says, asks, pays and does if nobody answers. Three for each of eight
// kinds of people. Tested by Tools/Tests/contract_rules.cpp.
//
// They are rows of the same make as the side quests and run on the same runner
// (UQRMissionQuests); QRMissionContracts.cpp finds out when one is due. The
// sheet gives the names, triggers, what is asked and what it leads to. The
// words, and every number here, are ours.
//
// Who offers one, and where:
//   a camp that talks       the person at its gate (Voice::Gate)
//   the Concordat           a courier who walks up to our fence
//   the raiders             a hungry one of theirs at our fence, a store of
//                           theirs that somebody finds, or one of our own
//   the Remnant-touched     they have no camp in this game. Somebody who was
//                           with them, a garrison at a Remnant site, and the
//                           voice on a listening post stand for them.
//   the Holdfast            there is no such kind of camp. A camp that talks
//                           but does not trust us, and is afraid of what we
//                           carry, behaves like one, so it takes the part.

#include "QRMissionQuestRules.h"

namespace QRContract
{
	using QRQuest::Quest;
	using QRQuest::Sort;
	using QRQuest::From;
	using QRQuest::Voice;
	namespace Look=QRQuest::Look;

	// The eight kinds of people of the sheet, three rows each, in its order.
	enum class Side : unsigned char { Commonwealth, Concordat, Science, Engineers, Scavengers, Wary, Splinter, Touched, Count };

	struct Case
	{
		Quest Rule;
		Side With;
		const char* IfNot;     // on the sheet, under what they say
	};

	// Beside the names of the side quests, in the middle of a sentence:
	//   {Them} that camp, "the Commonwealth camp in the north"
	//   {Foe} the raiders it is about   {For} what they paid with
	inline constexpr std::string_view Names[] = { "Name", "Who", "Place", "Dir", "Camp", "What", "N", "For", "Them", "Foe" };

	inline constexpr Case Table[] =
	{
		// ── The Commonwealth ────────────────────────────────
		{ { "FQ_001", "Shared Water Ledger", Sort::Choice, From::Event, Voice::Gate, "", "",
			"{Them} is short of water. Somebody waits at their gate and wants to talk about it.",
			"", "",
			"\"We share every drop here and write it down, and the book says {N} more days. Our intake is silted shut, and we are too few to dig it free. Help us, and what we have is open to you.\"",
			72.f, 10.f,
			"{Them} dug its intake free alone. It took too long, and they wrote down who did not come.", "Aid Water -20; Folk -1; Trust -6",
			"", "", {}, 3,
			{
				{ "We will dig with you", "Three places near their camp. They give filters or food off their shelf, and a treaty: their trust does not fade any more.",
					"Peak Used >= 3 and Level Back >= 1", "Clear the intake near {Them}, then tell them at the gate", "",
					"Aid Water 60; Trust 12; Pact Treaty; Points Water 6; Compass Compassion 1; Pay CON_FILTER*,EQP_WATER*,FOD_* 4",
					"The water runs again at {Them}. They wrote your name in the book. {For}", 0, "", "", "", "",
					{ 3, "Clear", "Silted intake", Look::Track, 14.f, "", 1.6f } },
				{ "Here is how we clean ours", "Your filters, copied down. They need less help, and give a treaty for it.",
					"", "", "", "Aid Water 30; Trust 8; Pact Treaty; Points Water 4; Compass Science 1",
					"They copied it twice, once for the wall. \"So that is what the pellets are for.\"", 0, "", "",
					"Tech:TN_WATER_SAFETY >= 1", "Nobody of ours has worked out yet how water is made safe." },
				{ "Water has a price", "They pay now, with what lies on their shelf. They will not forget it, and they talk to others.",
					"", "", "", "Trust -18; Heard Commonwealth -8; Compass Compassion -1; Morale -2; Pay CON_*,FOD_*,MAT_*,CMP_* 8",
					"They paid, and nobody at the gate shook your hand. {For}" },
			} }, Side::Commonwealth, "If nobody helps, they will lose water, and people with it." },

		{ { "FQ_002", "Refugee Sponsorship", Sort::Choice, From::Event, Voice::Gate, "", "",
			"People have left {Foe} and walked to {Them}. One of them did not arrive. Somebody at the gate asks for help.",
			"", "",
			"\"{N} of them set out, and all but one are here. {Name} could not keep up. The others say {Dir}, by a fire if there is any luck. Bring them to us, or take them in yourselves. We would do the same for one of yours.\"",
			48.f, 9.f,
			"Somebody found {Name} by the way, days later. Nobody had gone to look.", "Trust -5; Morale -3; Compass Compassion -1",
			"", "", {}, 3,
			{
				{ "We bring them to your gate", "A walk there and a walk back, with somebody who is slow. They give food or cloth off their shelf, and trust.",
					"Level Arrived:60 >= 1", "Find {Name}, {Dir}, and bring them to {Them}", "",
					"Folk 1; Trust 14; Compass Compassion 1; Heard Commonwealth 4; Pay FOD_*,CMP_*,MED_* 3; Part",
					"{Name} sat down between the others and did not let go of the cup. {For}" },
				{ "They can stay with us", "One more to feed, and one more to work.",
					"Level Home:50 >= 1", "Find {Name}, {Dir}, and bring them home", "",
					"Join; Trust 6; Morale 3; Compass Compassion 1",
					"{Name} is one of us now. {Them} sent word that they are glad of it." },
				{ "We cannot go", "They will not hold it against you for long.",
					"", "", "", "Trust -4; Compass Compassion -1",
					"\"Then it has to be somebody else who goes.\"" },
			} }, Side::Commonwealth, "If nobody goes, {Name} stays out there." },

		{ { "FQ_003", "Mutual Defense Bell", Sort::Choice, From::Event, Voice::Gate, "", "",
			"{Them} counts raiders at its fence. Somebody at the gate asks for a word with you.",
			"", "",
			"\"{Foe} came as far as our fence last night. Alone we are a meal, and so are you. Put up a signal line with us, half way, and when it rings the other one comes.\"",
			72.f, 0.f,
			"{Foe} came back in the night. {Them} lost two people and half their food. Nobody had answered them.", "Folk -2; Aid Food -25; Feed 15; Trust -5",
			"", "", {}, 3,
			{
				{ "Put up the line, and come when it rings", "Two masts half way. When raiders are at your camp their people wound some of them first, once in three days. The raiders will hate you both for it.",
					"Peak Used >= 2 and Level Back >= 1", "Put up the signal masts half way, {Dir}, then tell them at the gate", "",
					"Trust 12; Pact Bell; Heat 15; Compass Security 1",
					"The bell at {Them} answers now when yours is rung.", 0, "", "", "", "",
					{ 2, "Put up", "Signal mast", Look::Antenna, 9.f, "", 2.4f } },
				{ "We warn each other, no more", "Nobody owes anybody a fight. They show you where the raiders live.",
					"", "", "", "Trust 4; Heat 4; MarkFoe",
					"They marked {Foe} on your map and shook your hand." },
				{ "Keep us out of it", "The raiders have no new reason to come to you.",
					"", "", "", "Trust -5",
					"\"They will not ask you whose side you are on.\"" },
			} }, Side::Commonwealth, "If nobody answers, they stand alone the next time." },

		// ── The Concordat, the sheet's Security Junta ───────────────
		{ { "FQ_004", "Proof of Discipline", Sort::Choice, From::Event, Voice::Subject, "", "Roster >= 4",
			"A courier of the Concordat is coming up to the camp, alone, in dark kit. They have a question for you.", "", "",
			"\"{Name}, for the Concordat. The capital keeps a list. Camps that can guard themselves are left alone. Camps that cannot are taken over, for their own good. I am to look at yours for half a day.\"",
			36.f, 12.f,
			"{Name} left without a word and took the list along. The capital thinks you are weak.", "Heat 12; Trust -5; Morale -1",
			"", "", {}, 3,
			{
				{ "Look as long as you like", "For twelve hours: three guards, three weapon kits in the racks, no worn wall. They give rounds from the capital's stock, a drill for your guards, and four days without a raid.",
					"Level Roster:Guard >= 3 and Level Kits >= 3 and Level WallsWorn <= 0 and Level Hours >= 12",
					"{Name} watches the camp for half a day: three guards, three kits, no worn wall", "",
					"Drill 12; Arms 30; Hush 96; Trust 15; Compass Security 2",
					"{Name} walked round the fence twice and wrote it all down. The capital leaves you alone for some days. {For}" },
				{ "Put this on your list instead", "6 pieces of food or medicine. The list says what you want it to say, for two days.",
					"", "", "FOD_*,MED_*=6", "Hush 48; Trust 3; Morale -1",
					"{Name} put it in the bag and wrote one word: adequate." },
				{ "We answer to nobody", "The camp will like it. The capital will not.",
					"", "", "", "Morale 3; Heat 12; Trust -6; Compass Autonomy 2",
					"\"I will write that down as well.\"" },
			} }, Side::Concordat, "If nobody answers, the capital takes you for weak." },

		{ { "FQ_005", "The Cache Ledger", Sort::Choice, From::Event, Voice::Subject, "", "",
			"A courier of the Concordat is coming up to the camp, alone, in dark kit. They have a question for you.", "", "",
			"\"Four crates of ours did not arrive. They lie {Dir}, and {Foe} says they are theirs. Count them, touch nothing, and tell me the number, and the capital sells you rounds. Open them, and it does not.\"",
			48.f, 12.f,
			"{Foe} carried the crates off. They have more rounds than before.", "Blunt -3; Trust -4",
			"", "", {}, 3,
			{
				{ "We count them and leave them", "They give rounds out of the capital's stock, as many as it can spare.",
					"Peak Used >= 4 and Level Back >= 1", "Count the crates {Dir}, then tell {Name} at the fence", "",
					"Trust 10; Heat 6; Compass Security 1; Arms 45; Part",
					"\"Four. Good. That is the right answer.\" {For}", 0, "", "", "", "",
					{ 4, "Count", "Ammunition crate", Look::Crate, 8.f, "", .9f } },
				{ "Say yes, and empty them", "What is in the crates is yours. The capital comes to fetch it.",
					"Peak Used >= 4", "Empty the crates {Dir}", "",
					"Trust -20; Compass Extraction 1; Raid; Part",
					"The crates are empty, and somebody watched you do it. The Concordat has set out.", 0, "", "", "", "",
					{ 4, "Take", "Ammunition crate", Look::Crate, 8.f, "AMO_PISTOL*20;AMO_RIFLE*15;AMO_SHOTGUN*10;AMO_SMG*20", .9f } },
				{ "Burn them, then nobody shoots with them", "The raiders have to do without. So does the capital.",
					"Peak Used >= 4", "Set fire to the crates {Dir}", "",
					"Blunt 3; Heat 8; Trust -3; Morale 1; Part",
					"It went off for ten minutes. {Foe} will be short of rounds for a while, and {Name} has nothing to report.", 0, "", "", "", "",
					{ 4, "Set fire to", "Ammunition crate", Look::Crate, 8.f, "", .9f } },
			} }, Side::Concordat, "If nobody goes, the raiders carry them off." },

		{ { "FQ_006", "Prisoner Transfer", Sort::Choice, From::Event, Voice::Subject, "", "",
			"A courier of the Concordat is coming up to the camp, alone, in dark kit. They have a question for you.", "", "",
			"\"We have two people in the pen at {Place}. They say they belong to nobody, and they gave your name. Food is short. Eight meals and they walk. Otherwise the capital finds a use for them.\"",
			36.f, 15.f,
			"Nobody came for the two in the pen. They carry rifles for the capital now.", "Folk 2; Morale -3; Compass Compassion -1",
			"", "", {}, 3,
			{
				{ "Pay for them", "8 pieces of food. Two people come to your camp and stay.",
					"", "", "FOD_*=8", "Arrive 2; Morale 2; Trust 4; Compass Compassion 1",
					"By evening two people stood at the gate, with nothing but their names." },
				{ "We will open that pen ourselves", "Put the post out of action. Whoever is in the pen is free then. The capital will not thank you.",
					"Level PostDown >= 1", "Break open the holding pen {Dir}", "",
					"Arrive 2; Morale 5; Trust -10; Heat 10; Compass Compassion 2",
					"The pen is open. Two of them have set out for your camp." },
				{ "They are not our people", "One of you will ask about it tonight.",
					"", "", "", "Folk 2; Morale -4; Trust 2; Compass Compassion -2; Compass Security 1",
					"\"Noted.\" Nobody by the fire said anything that evening." },
			} }, Side::Concordat, "If nobody answers, they are pressed into service." },

		// ── The Science Directorate ────────────────────────────
		{ { "FQ_007", "Sample Exchange", Sort::Choice, From::Event, Voice::Gate, "", "",
			"{Them} asks for a sample, and it has to be labelled. Somebody waits at their gate.",
			"", "",
			"\"Some of ours have eaten {What}. Some of them are ill and some are not. We need {N} pieces from somebody who has tested it, with a name and a result on the label. Not unknown meat in a bag, please.\"",
			72.f, 8.f,
			"{Them} tested {What} on two volunteers. Nobody there wants to talk about it.", "Folk -1; Trust -4",
			"", "", {}, 3,
			{
				{ "You get them tested", "Test it on your Research Bench, then bring {N} pieces. They give medicine off their shelf, and what they know.",
					"Level Tested >= 1 and Level Back >= 1", "Test {What}, then bring {N} pieces of it to {Them}", "",
					"Points Medicine 8; Points Ecology 8; Trust 12; Compass Science 1; Pay MED_* 3",
					"They read the label twice. \"Finally, somebody who writes things down.\" {For}", 0, "", "", "", "", {}, "{Item}={N}" },
				{ "Here, take these as they are", "{N} pieces, untested. It may be fine.",
					"", "", "{Item}={N}", "Trust 5; Pay MED_* 1",
					"Nobody died of it. Next time they want a label. {For}", 1,
					"Folk -2; Aid Medicine -20; Trust -25; Compass Science -1; Morale -2",
					"Two of theirs were dead by morning, and the rest need every drop of medicine they have. They know whose sample it was." },
				{ "Test it yourselves", "It is their stomach, after all.",
					"", "", "", "Trust -3",
					"\"We will. That is what worries me.\"" },
			} }, Side::Science, "If nobody brings one, they test it on themselves." },

		{ { "FQ_008", "Unsafe Experiment", Sort::Choice, From::Event, Voice::Gate, "", "",
			"The lamps at {Them} flicker, and people there have burns. Somebody at the gate wants to talk to you, quietly.",
			"", "",
			"\"Keep your voice down. They run something from {Place} through a cell culture back there. Two of ours have burns that do not close. I would stop it, but I only stand at the gate.\"",
			60.f, 0.f,
			"The thing behind the tents at {Them} blew out in the night. They lost two people and most of their medicine.", "Folk -2; Aid Medicine -25; Stir 25; Trust -4",
			"", "", {}, 3,
			{
				{ "We help you to shut it down", "Three devices round their camp. They give medicine off their shelf, and their notes.",
					"Peak Used >= 3 and Level Back >= 1", "Shut down the three devices round {Them}, then go to the gate", "",
					"Settle; Trust 10; Points Medicine 8; Points Remnant 6; Compass Compassion 1; Pay MED_* 3",
					"It is quiet behind the tents, and the burns begin to close. {For}", 0, "", "", "", "",
					{ 3, "Shut down", "Humming device", Look::Device, 24.f, "", 1.3f } },
				{ "Tell me where the notes are", "A case behind the tents. Take it and be gone. They will know who it was.",
					"Peak Used >= 1 and Level Gate:120 <= 0", "Take the case near {Them} and get away with it", "",
					"Points Remnant 14; Points Medicine 6; Trust -18; Heard Science -8; Compass Extraction 1",
					"You have the notes. They have a description of you.", 0, "", "", "", "",
					{ 1, "Take", "Case of notes", Look::Core, 20.f, "", .4f } },
				{ "They are grown people", "It goes wrong, sooner or later.",
					"", "", "", "Folk -2; Aid Medicine -20; Stir 20; Morale -2; Compass Compassion -1",
					"Two days later the tent was gone, and so were the people in it." },
			} }, Side::Science, "If nobody stops it, it goes wrong." },

		{ { "FQ_009", "Remnant Reading Pact", Sort::Choice, From::Event, Voice::Gate, "", "",
			"{Them} reads {Place} as well. They would like a word about it at their gate.",
			"", "",
			"\"We know that you were at {Place}. So were we. Two crews who poke at it on different days, that is how it wakes. One reading, yours, while it is calm, and we work from the same page. Nobody carries anything out in the meantime.\"",
			72.f, 0.f,
			"They went on alone at {Place}. So did it.", "Stir 20; Trust -4",
			"", "", {}, 3,
			{
				{ "One reading for both", "Study it while it sleeps or is hardly warm, then bring them the page. They add theirs, the place calms down, and it is a treaty.",
					"Peak Studied >= 1 and Level Wake <= 1 and Level Back >= 1", "Study {Place} while it is calm, then bring the reading to {Them}", "",
					"Settle; Points Remnant 14; Trust 12; Pact Treaty; Compass Remnant 1; Compass Science 1",
					"Two pages side by side say more than one. Nobody goes there now without telling the other." },
				{ "Say yes, and keep it to ourselves", "You read it alone. They find out, and no camp of theirs signs anything with you again.",
					"Peak Studied >= 1", "Study {Place} without telling anybody", "",
					"Points Remnant 12; Stir 15; Trust -25; Heard Science -10; Pact Broken; Compass Extraction 1",
					"You have the reading. They heard of it before you were home." },
				{ "Then we stay away from it", "It gets some peace.",
					"", "", "", "Settle; Trust 3",
					"\"That is more than most people offer.\"" },
			} }, Side::Science, "If nobody answers, they go on alone, and it wakes." },

		// ── The Engineer Compact ──────────────────────────────
		{ { "FQ_010", "Parts For Power", Sort::Choice, From::Event, Voice::Gate, "", "",
			"{Them} has every tool there is and nothing to eat. Somebody at their gate asks for you.",
			"", "",
			"\"Everything in this yard works except the people. {N} days of food, if nobody takes seconds. Feed us, or fetch the one who has our sacks, and for that our bench works for you.\"",
			60.f, 8.f,
			"Three people left {Them} with their tools on their backs. The rest are too tired to be angry.", "Folk -3; Trust -3",
			"", "", {}, 3,
			{
				{ "We bring you something to eat", "12 pieces of food, handed over at the gate. They mend everything you carry, and give parts off their shelf.",
					"Level Back >= 1", "Bring 12 pieces of food to {Them}", "",
					"Aid Food 14; Trust 10; Service; Compass Infrastructure 1; Pay CMP_*,MAT_*,TOL_* 5",
					"They ate standing up. Then they took your tools away and brought them back like new. {For}", 0, "", "", "", "", {}, "FOD_*=12" },
				{ "We fetch your sacks", "One of theirs sits by the way with the food and does not dare go on alone. Walk with them. The raiders will hear of it.",
					"Level Arrived:60 >= 1", "Meet {Name}, {Dir}, and walk with them to {Them}", "",
					"Aid Food 30; Trust 12; Service; Heat 6; Compass Security 1; Pay CMP_*,MAT_* 3; Part",
					"{Name} put the sacks down and laughed for the first time that day. The bench worked on your tools until dark. {For}" },
				{ "We have nothing to spare", "They have heard that before.",
					"", "", "", "Trust -3",
					"\"Nobody has.\"" },
			} }, Side::Engineers, "If nobody helps, people walk away from the yard." },

		{ { "FQ_011", "Bridge Crew", Sort::Choice, From::Event, Voice::Gate, "", "",
			"{Them} wants to mend the way between your camps. They ask for somebody at their gate.",
			"", "",
			"\"Half way to you the slope slides every time it rains. Shore it up with us, hang a lamp there and put up a bunk, and it is a road. Yours and ours.\"",
			96.f, 0.f,
			"{Them} did their half of the road. The other half is still mud.", "Trust -8",
			"", "", {}, 3,
			{
				{ "We build it together", "6 logs or planks now, then three places to shore up, and a lamp and a bunk beside them. People walk that way faster as long as both stand.",
					"Peak Used >= 3 and Level LampsNear:40 >= 1 and Level RestNear:40 >= 1", "Shore up the slope half way, {Dir}, with a lit lamp and a bunk beside it", "MAT_*_LOG,MAT_*_PLANK=6",
					"Road; Trust 12; Morale 2; Compass Infrastructure 1",
					"There is a road to {Them} now, and somebody has already hung a cup on the lamp.", 0, "", "", "", "",
					{ 3, "Shore up", "Loose slope", Look::Log, 10.f, "", 2.f } },
				{ "You dig, we pay for it", "16 pieces of material or parts. Only the lamp and the bunk are left to you.",
					"Level LampsNear:40 >= 1 and Level RestNear:40 >= 1", "Put up a lit lamp and a bunk half way, {Dir}", "MAT_*,CMP_*=16",
					"Road; Trust 9; Compass Infrastructure 1",
					"There is a road to {Them} now. They dug it, and you may say that you paid for it." },
				{ "The old way is good enough", "It is, in dry weather.",
					"", "", "", "Trust -3",
					"\"Then mind your ankles.\"" },
			} }, Side::Engineers, "If nobody comes, the way stays as bad as it is." },

		{ { "FQ_012", "Grid Isolation", Sort::Choice, From::Event, Voice::Gate, "", "",
			"The lamps at {Them} burn too bright, and {Place} hums along with them. Somebody at their gate wants to talk.",
			"", "",
			"\"We tied the yard to something that comes from {Place}. It gives more than we asked for, and it is getting warmer. Three isolators and we are off it, cleanly. I would like to do that before it decides for itself.\"",
			60.f, 0.f,
			"The lamps at {Them} went out one after the other, and {Place} lit up instead.", "Stir 40; Folk -1; Trust -4",
			"", "", {}, 3,
			{
				{ "Fit the isolators with them", "Three places round their yard. They give parts off their shelf, and show you how it is done.",
					"Peak Used >= 3 and Level Back >= 1", "Fit the three isolators round {Them}, then tell them at the gate", "",
					"Settle; Points Electronics 10; Trust 10; Compass Infrastructure 1; Pay CMP_*,MAT_* 4",
					"The lamps are dimmer now, and nobody minds. {For}", 0, "", "", "", "",
					{ 3, "Fit", "Isolator", Look::Fuse, 22.f, "", .5f } },
				{ "Cut the feed, and do not ask them", "One box beside their yard. Take it and walk away. It ends at once, and they sit in the dark.",
					"Peak Used >= 1 and Level Gate:120 <= 0", "Take the feed out near {Them} and get away with it", "",
					"Settle; Settle; Points Electronics 5; Trust -14; Heard Engineers -6",
					"It is dark in the yard, and quiet out at {Place}. They found the cut end in the morning.", 0, "", "", "", "",
					{ 1, "Take apart", "Feed box", Look::Device, 26.f, "RAW_WIRE*6", .9f } },
				{ "It is your yard", "They give parts, so that nobody asks again.",
					"", "", "", "Stir 30; Trust 3; Compass Extraction 1; Pay CMP_*,MAT_* 5",
					"Nobody spoke of it again. {For}" },
			} }, Side::Engineers, "If nobody helps, they go on feeding it." },

		// ── The Free Scavengers ───────────────────────────────
		{ { "FQ_013", "Finders Keepers", Sort::Choice, From::Place, Voice::Gate, "", "",
			"{Them} has found a wreck and wants to talk before somebody does something stupid. At their gate.",
			"", "",
			"\"We found one, {Dir}. Nobody has been in it. We could all run there and shout at each other, or we do this properly. What is it worth to you?\"",
			48.f, 6.f,
			"{Them} emptied the wreck. What lay about there is on their shelf now.", "Haul 100",
			"", "", {}, 4,
			{
				{ "Half each", "They take half of what lies there now, and mark the rest on your map.",
					"", "", "", "Haul 50; Intel; Trust 5",
					"{Place} is on your map. Half of it is still there. They counted, and they kept their word." },
				{ "Sell us the map", "8 parts, rounds or pieces of medicine. Nobody else goes there.",
					"", "", "CMP_*,AMO_*,MED_*=8", "Intel; Trust 4",
					"{Place} is on your map, and they have already forgotten where it is." },
				{ "Then let us race for it", "They only say that it lies {Dir}. If you are there first it is yours. If not, it is theirs.",
					"Peak Near:80 >= 1", "Get to the wreck before they do. It lies {Dir}", "",
					"Intel; Trust 3; Morale 3; Compass Autonomy 1",
					"You were first at {Place}. They stood on the ridge for a while and then waved." },
				{ "Say no, and follow their tracks", "The place costs nothing that way. They will know, and they will tell the others.",
					"", "", "", "Intel; Trust -15; Heard Scavengers -8; Compass Extraction 1",
					"{Place} is on your map. They know where you got it from." },
			} }, Side::Scavengers, "If nobody answers, they empty it themselves." },

		{ { "FQ_014", "No Bosses", Sort::Choice, From::Event, Voice::Gate, "", "",
			"{Them} offers to work for you, in their own way. Somebody waits at their gate.",
			"", "",
			"\"You have {Place} on your map and no time for it. We have time. No roll call, no escort, no questions. Half of what we carry out goes into your stores.\"",
			48.f, 8.f,
			"They worked {Place} for somebody else.", "Haul 60; Trust -2",
			"", "", {}, 3,
			{
				{ "Work it your own way", "Less than a day. Half of what lies there comes into your stores, the rest onto their shelf. Your guards and the capital will not like it.",
					"Level Hours >= 18", "They are working {Place}. Half of it comes to your stores", "",
					"Crew 50; Trust 8; Compass Autonomy 2",
					"They put it down in front of the store and were gone before anybody asked a question. {For}" },
				{ "With one of our guards along", "Three quarters of it comes into your stores. They will not forget the guard.",
					"Level Hours >= 18", "They are working {Place}, with a guard of ours beside them", "",
					"Crew 75; Trust -6; Compass Security 1",
					"It was all counted twice. {For}", 0, "", "", "Roster:Guard >= 2", "You need two guards for that: one goes along, one stays." },
				{ "Not on our ground", "Some of your own people will sleep better.",
					"", "", "", "Trust -6; Morale 1; Compass Autonomy -1",
					"\"Your ground. Listen to that. Your ground.\"" },
			} }, Side::Scavengers, "If nobody answers, they ask somebody else." },

		{ { "FQ_015", "The Bad Deal", Sort::Choice, From::Event, Voice::Gate, "", "",
			"{Them} owes somebody, and it shows. They ask for a quiet word at the gate.",
			"", "",
			"\"Bad week, bad deal. We owe {Foe} ten meals, and they do not take excuses. I am not asking you for anything. I am only telling you why there is so little on the shelf.\"",
			60.f, 12.f,
			"{Foe} collected. Two people at {Them} could not pay, and were taken along.", "Folk -2; Blunt -2; Feed 10; Trust -2",
			"", "", {}, 4,
			{
				{ "We pay it", "10 pieces of food. The raiders are fed and stay at home for three days, and the scavengers owe you.",
					"", "", "FOD_*=10", "Feed 10; Hush 72; Trust 16; Compass Compassion 1",
					"They carried it over the ridge themselves and came back lighter." },
				{ "Tell them the debt is ours now", "The raiders come to you to collect. The scavengers will not forget that.",
					"", "", "", "Trust 22; Heard Scavengers 6; Compass Security 1; March",
					"The word is out. {Foe} has set out for your camp." },
				{ "Then tell us where they live", "Other camps will hear it from you. The scavengers feel sold.",
					"", "", "", "MarkFoe; Blunt 2; Heat 10; Trust -8; Heard Commonwealth 5",
					"They said it looking at the ground. {Foe} is on your map, and soon on others." },
				{ "Then you can owe us as well", "They pay for your silence, with what lies on their shelf.",
					"", "", "", "Trust -25; Compass Compassion -2; Morale -2; Pay AMO_*,WPN_*,ATT_*,RIG_*,RAW_* 10",
					"They put it on the table without a word. {For}" },
			} }, Side::Scavengers, "If nobody does anything, the raiders collect." },

		// ── A camp that is afraid, the sheet's Holdfast ─────────────
		{ { "FQ_016", "Do Not Bring It Here", Sort::Choice, From::Event, Voice::Gate, "", "",
			"{Them} keeps you off at shouting distance. They want to see something from you first.",
			"", "",
			"\"That is near enough! We know that you have {What} over there. Bring it in here and we are all dead in a week. Keep your camp clean for a whole day, and we can talk like people.\"",
			96.f, 10.f,
			"{Them} has moved its fence a little further out.", "Trust -5",
			"", "", {}, 3,
			{
				{ "Give us a day", "Nobody sick and no turned bed in your camp for a whole day, then go and tell them. They give food or medicine off their shelf, and open up to you.",
					"Level Sick <= 0 and Level Beds:Mutated <= 0 and Held Days >= 1 and Level Back >= 1", "A whole day with nobody sick and no turned bed, then go to the gate of {Them}", "",
					"Trust 22; Compass Science 1; Pay MED_*,FOD_* 3",
					"They came three steps nearer than last time. {For}" },
				{ "We keep our sick outside the fence", "They believe it at once. Your own people hear it too.",
					"", "", "", "Trust 14; Morale -8; Compass Compassion -2; Compass Isolation 1",
					"\"Good. That is how it is done.\" Nobody in the camp looked at you that evening." },
				{ "Then stay in there", "Nothing changes.",
					"", "", "", "Trust -4",
					"\"We intend to.\"" },
			} }, Side::Wary, "If you do nothing, their gate stays shut." },

		{ { "FQ_017", "Closed Gate Medicine", Sort::Choice, From::Event, Voice::Gate, "", "",
			"{Them} has medicine, and a gate that stays shut. One of ours needs it.",
			"", "",
			"\"Yes, we have it. No, you are not coming in. You cough, or one of yours does. Put something to eat on the flat stone, go back thirty steps, and then we will see.\"",
			72.f, 8.f,
			"{Them} keeps its medicine, and its gate shut.", "Trust -2",
			"", "", {}, 3,
			{
				{ "Put food on the stone", "6 pieces of food. They put medicine on the stone, if there is any on their shelf.",
					"", "", "FOD_*=6", "Aid Food 6; Trust 6; Pay MED_* 4",
					"They counted, and then somebody came out with a scarf over the mouth. {For}", 0, "", "",
					"Shelf:MED_* >= 1", "There is no medicine on their shelf this morning. Ask again tomorrow." },
				{ "Take it", "What lies on their shelf is yours then. Nobody who hears of it will forget it, and your own people will hear of it.",
					"", "", "", "Trust -60; Heard Commonwealth -15; Heard Science -15; Heard Engineers -10; Morale -8; Compass Compassion -3; Pay MED_* 20",
					"They stood back and let you. One of them was crying. {For}", 0, "", "",
					"Shelf:MED_* >= 1", "There is no medicine on their shelf this morning." },
				{ "Show them that nobody here is ill", "Nobody sick and nobody wounded in your camp, then go and tell them.",
					"Level Sick <= 0 and Level Wounded <= 0 and Level Back >= 1", "Get everybody well, then go to the gate of {Them}", "",
					"Trust 18; Compass Science 1; Pay MED_* 2",
					"They looked at your hands, your eyes and your tongue. Then they opened the gate. {For}" },
			} }, Side::Wary, "If nobody finds a way, they keep it." },

		{ { "FQ_018", "Border Lights", Sort::Choice, From::Event, Voice::Gate, "", "",
			"{Them} wants lights between your ground and theirs. Somebody waits at their gate.",
			"", "",
			"\"Your people walk past our fence at night, and one of these nights somebody here shoots first. Put four lights round us and stay outside them after dark. We do the same with yours.\"",
			72.f, 0.f,
			"Somebody at {Them} fired at a shadow last night. This time it was only a shadow.", "Trust -5; Heat 15; Morale -1",
			"", "", {}, 2,
			{
				{ "We set the lights up", "Four places round their camp. From then on they leave your camp alone, and after dark their ground is closed to you.",
					"Peak Used >= 4 and Level Back >= 1", "Set up the four lights round {Them}, then tell them at the gate", "",
					"Trust 12; Pact Border; Compass Isolation 1",
					"Four lights stand round {Them}. Stay outside them after dark, and nobody has to be afraid.", 0, "", "", "", "",
					{ 4, "Set up", "Boundary light", Look::Antenna, 80.f, "", 1.6f } },
				{ "We walk where we like", "So do they, then.",
					"", "", "", "Trust -8; Heat 20; Compass Autonomy 1",
					"\"Then do not say that nobody told you.\"" },
			} }, Side::Wary, "If nobody does it, somebody shoots first." },

		// ── The raiders ────────────────────────────────────
		{ { "FQ_019", "The Price of Hunger", Sort::Choice, From::Event, Voice::Subject, "", "",
			"", "", "",
			"\"{Name}. I am from {Them}, and nobody there knows that I am here. We have not eaten since the day before yesterday. When that happens they go and take it, and you are the nearest. I thought that I would ask first.\"",
			12.f, 7.f,
			"{Name} waited at the fence until the light was gone. Now nobody asks any more.", "Heat 10; March",
			"", "", {}, 4,
			{
				{ "Give them something to eat", "12 pieces of food. Whoever has eaten does not come to take it. Most of the time.",
					"", "", "FOD_*=12", "Aid Food 14; Heat -35; Hush 96; Morale 1; Compass Compassion 2",
					"{Name} carried it off in two sacks. No raid comes from a camp that has eaten.", 25,
					"Aid Food 14; Heat 10; Compass Compassion 2",
					"They ate. And then {Name} told them how much there is in your stores." },
				{ "Stay here, and bring who wants to come", "Two more to feed, and two fewer over there. Not everybody here will like it.",
					"", "", "", "Join; Arrive 1; Folk -2; Blunt 1; Heat 8; Morale -2; Compass Compassion 1",
					"{Name} stayed. After dark one more came over the fence, with empty hands." },
				{ "The Concordat has full stores", "They try it there, and some of them do not come back.",
					"", "", "", "Aid Food 10; Folk -2; Blunt 2; Hush 72; Heard Concordat -4; Compass Compassion -1",
					"{Name} thought about it for a while. Two nights later there was shooting, far off, near the capital." },
				{ "Go home", "They will come, and few of them can still run.",
					"", "", "", "Blunt 2; Heat 10; March",
					"\"Then I did not ask.\" They have set out already." },
			} }, Side::Splinter, "If nobody answers, they come and take it." },

		{ { "FQ_020", "Burn Their Teeth", Sort::Site, From::Place, Voice::Thing, "", "",
			"{Who} saw crates under a tarp, {Dir}. Raiders put those down when they mean to come back soon.",
			"Peak Near:35 >= 1", "Look for the raiders' store {Dir}",
			"Three crates under a tarp: food, rounds, and a drawing of your fence with every gap marked. {Them} is about ready.",
			36.f, 9.f,
			"{Them} has fetched what lay under the tarp. They are better armed now.", "Blunt -3; Heat 15",
			"", "", { 1, "Look into", "Covered store", Look::Crate, 4.f, "", 1.1f }, 3,
			{
				{ "Set fire to it", "They come later, and with less. Smoke is seen from far away.",
					"Peak Used >= 3", "Set fire to the crates {Dir}", "",
					"Blunt 3; Aid Food -15; Hush 24; Heat 8; Smell",
					"It burned blue at first. {Them} has to start again from nothing.", 0, "", "", "", "",
					{ 3, "Set fire to", "Raiders' crate", Look::Crate, 5.f, "", 1.f } },
				{ "Carry it home", "It is real, and it is heavy. They count as well as you do.",
					"Peak Used >= 3", "Empty the crates {Dir}", "",
					"Blunt 2; Aid Food -10; Heat 20; Compass Extraction 1; March",
					"It is yours now. {Them} has set out to ask about it.", 0, "", "", "", "",
					{ 3, "Take", "Raiders' crate", Look::Crate, 5.f, "AMO_PISTOL*24;FOD_RATION_BAR*6;MED_BANDAGE*4", 1.f } },
				{ "Leave something in it for them", "One explosive arrow or bolt. It kills people, and some of yours will ask who thought of that.",
					"Level Hours >= 8", "They will fetch it tonight. Stay away from it", "AMO_ARROW_EXPLOSIVE,AMO_BOLT_EXPLOSIVE=1",
					"Folk -3; Blunt 3; Heat 15; Morale -2; Compass Compassion -2",
					"There was one dull bang before sunrise. {Them} is fewer now, and angrier." },
			} }, Side::Splinter, "If nobody touches it, they fetch it before they come." },

		{ { "FQ_021", "The Leader Is The Raid", Sort::Choice, From::Person, Voice::Camp, "", "Roster >= 3",
			"{Who}: \"Every time it is the same voice shouting over there. Without it {Them} is a few hungry people who have nowhere to go.\"",
			"", "",
			"\"Every time it is the same voice shouting over there. Without it {Them} is a few hungry people who have nowhere to go. I say we stop fighting the hungry ones.\"",
			168.f, 12.f,
			"Nobody decided anything, and the voice is still there.", "Heat 5",
			"", "", {}, 3,
			{
				{ "Wait for that voice, and end it", "The leader walks along whenever five or more of them come. Stop that one.",
					"Level Headless >= 1", "The leader of {Them} comes with every big party. Stop them", "",
					"Hush 120; Blunt 2; Leader 10; Morale 4; Compass Security 1",
					"The voice is gone. {Them} is busy with itself for a while, and nobody knows who comes after." },
				{ "Feed the hungry ones behind the leader's back", "14 pieces of food, and a word with every sack. It may cost the leader the camp.",
					"", "", "FOD_*=14", "Aid Food 14; Headless; Folk -3; Hush 96; Compass Compassion 2",
					"They asked out loud who had fed them, and it was not the leader. Nobody follows that voice any more.", 45,
					"Aid Food 14; Hush 48; Heat 5; Compass Compassion 1",
					"They ate, and the voice told them whom to thank for it: itself." },
				{ "Make the leader an offer", "30 rounds, and they look elsewhere for a week. The camp will not like it, and they will shoot with them one day.",
					"", "", "AMO_PISTOL,AMO_RIFLE,AMO_SMG,AMO_SHOTGUN=30", "Blunt -2; Hush 168; Morale -5; Heard Commonwealth -4; Compass Security -1",
					"The voice laughed and took it. They will come again, but not this week." },
			} }, Side::Splinter, "If nobody decides, everything goes on as it was." },

		// ── The Remnant-touched ──────────────────────────────
		{ { "FQ_022", "The Bright Lie", Sort::Choice, From::Event, Voice::Subject, "", "",
			"", "", "",
			"\"{Name}. I have seen a lamp that burns without a wire and without oil. It is at {Place}. You only put your hand on it and ask. We all did. Come and see. It is not dangerous. Nothing is dangerous any more.\"",
			48.f, 0.f,
			"One of ours went along with {Name} and came back at dawn without a word.", "Morale -3; Stir 20",
			"", "", {}, 4,
			{
				{ "Go there and measure it", "Study the place and see what the lamp really is, and what it costs.",
					"Peak Studied >= 1", "Study {Place}, {Dir}, and find out what the lamp is", "",
					"Points Remnant 10; Mark Landmark; Morale 3; Compass Remnant 1; Part",
					"There is a light, and there is a price: it drinks from whoever touches it. Now the whole camp knows." },
				{ "Ask it, the way they say", "Put your hand on it. You learn more that way, and it wakes up.",
					"Peak Used >= 1", "Put your hand on the lamp at {Place}, {Dir}", "",
					"Stir 50; Points Remnant 16; Mark Danger; Morale -3; Compass Remnant 1; Part",
					"It answered. So did everything round it.", 0, "", "", "", "",
					{ 1, "Touch", "Bright lamp", Look::Device, 18.f, "", .9f } },
				{ "Sit down and sleep first", "2 pieces of medicine. Nobody has let them sleep for days. They may stay.",
					"", "", "MED_*=2", "Join; Morale 2; Compass Compassion 1",
					"{Name} slept for a day and a half. After that nobody heard them talk about the lamp again." },
				{ "Go away from here", "They ask the next one by the fire.",
					"", "", "", "Morale 1; Compass Isolation 1; Part",
					"{Name} smiled at you the whole time." },
			} }, Side::Touched, "If nobody answers, they talk to whoever will listen." },

		{ { "FQ_023", "Human Relay", Sort::Choice, From::Event, Voice::Subject, "", "",
			"", "", "",
			"\"I got away. {Name}, that is my name. They make us walk in front of them at {Place}, where it hums. If it looks at you, then you were in front. If it does not, they go in. Two of us are still there.\"",
			48.f, 0.f,
			"The two at {Place} were in front once too often.", "Morale -4; Stir 25; Compass Compassion -1",
			"", "", {}, 3,
			{
				{ "We get them out of there", "Drive out whoever holds {Place}. The two are free then, and they know where to go.",
					"Level Garrison <= 0", "Drive the people out of {Place}, {Dir}", "",
					"Join; Arrive 2; Morale 6; Points Remnant 6; Compass Compassion 2",
					"Nobody walks in front of anybody at {Place} any more. The two are on their way to your camp." },
				{ "Buy them free", "10 pieces of food or medicine. They take it, and look for others.",
					"", "", "FOD_*,MED_*=10", "Join; Arrive 2; Morale 2; Stir 15; Compass Compassion 1",
					"They were glad of the food. By evening the two were here, and {Name} did not let go of them." },
				{ "We cannot fight them", "{Name} goes on alone.",
					"", "", "", "Morale -4; Compass Compassion -2; Part",
					"\"I did not think that you could.\"" },
			} }, Side::Touched, "If nobody helps, the two do not live long." },

		{ { "FQ_024", "Cut The Signal", Sort::Choice, From::Person, Voice::Camp, "", "Roster >= 3",
			"{Who}: \"Every night there is a voice on our receiver, and it reads out what we did that day.\"",
			"", "",
			"\"Every night at the same time there is a voice on our receiver, and it reads out what we did that day. It comes from {Place}, {Dir}. When it has read enough, they come. It has nearly read enough.\"",
			36.f, 10.f,
			"The voice stopped in the middle of a sentence. They have heard enough, and they have set out.", "Heat 20; March",
			"", "", {}, 2,
			{
				{ "Cut it", "Put the post out of action. The capital hears less, and comes later.",
					"Level PostDown >= 1", "Cut the relay at {Place}, {Dir}", "",
					"Heat -20; Hush 72; Morale 3; Points Electronics 4; Compass Security 1",
					"The receiver only hisses tonight. The capital does not know what we had for supper." },
				{ "Give it something to read", "Stay within 80 m of the post for a minute without being heard, and feed it nonsense.",
					"Peak Quiet:80 >= 60", "Get within 80 m of {Place}, {Dir}, and stay unheard for a minute", "",
					"Hush 96; Heat -8; Points Electronics 10; Compass Science 1",
					"Tonight the voice read out three hundred guards and a wall of iron. Then there was a long silence." },
			} }, Side::Touched, "If nobody stops it, the capital has heard enough." },
	};
	inline constexpr int Count=int(std::size(Table));

	constexpr int Find(std::string_view Id)
	{
		for (int I=0; I<Count; ++I) if (Id==Table[I].Rule.Id) return I;
		return -1;
	}
	constexpr const Case* CaseOf(std::string_view Id) { const int I=Find(Id); return I<0 ? nullptr : &Table[I]; }
	constexpr bool Is(const Quest& Q) { return Find(Q.Id)>=0; }

	// Somebody who waits out there and is brought in: at the gate of the camp
	// that asked, or at home.
	constexpr bool Escorts(const QRQuest::Way& W)
	{
		return QRQuest::Mentions(W.Goal,"Arrived:") || QRQuest::Mentions(W.Goal,"Home:");
	}
	constexpr bool HasWalker(const Quest& Q)
	{
		if (!Is(Q) || QRQuest::HasStranger(Q)) return false;
		for (int I=0; I<Q.WayCount; ++I) if (Escorts(Q.Ways[I])) return true;
		return false;
	}
	// Told at the end to whoever asked, or handed over there.
	constexpr bool EndsWithThem(const QRQuest::Way& W) { return QRQuest::Mentions(W.Goal,"Back "); }
	// Whoever came to our fence waits there while this is being done: to be
	// told, to watch, or because it is about them.
	constexpr bool Stays(const QRQuest::Way& W)
	{
		return EndsWithThem(W) || Escorts(W) || QRQuest::Mentions(W.Goal,"Hours ") || QRQuest::Mentions(W.Effects,"Join") || QRQuest::Mentions(W.Effects,"Part");
	}
	// It is done somewhere out there, and somebody has to walk.
	constexpr bool Travels(const QRQuest::Way& W)
	{
		for (const char* Each : { "Used ","Near:","Quiet:","Studied ","PostDown ","Garrison ","Gate:","LampsNear:" }) if (QRQuest::Mentions(W.Goal,Each)) return true;
		return EndsWithThem(W) || Escorts(W);
	}
	// What the raiders think of us is what this camp thinks of us, when the row
	// names no others. Engineers have no raiders of their own.
	constexpr bool IsOwnFoe(Side With) { return With==Side::Concordat || With==Side::Splinter || With==Side::Touched || With==Side::Wary; }

	// ── Pace ──────────────────────────────────────────

	inline constexpr int   MaxOpen=2;               // and never two with one camp
	inline constexpr float FirstAfterHours=30.f;    // game hours; the first day belongs to staying alive
	inline constexpr float GapHours=8.f;            // from one to the next
	inline constexpr float CampRestHours=36.f;      // the same camp waits longer
	constexpr bool MayBegin(int Open, double Now, float HoursSinceLast) { return Open<MaxOpen && Now>=double(FirstAfterHours) && HoursSinceLast>=GapHours; }
	constexpr bool CampRested(float HoursSinceTheirs) { return HoursSinceTheirs>=CampRestHours; }

	// ── When one is due ────────────────────────────────────
	// The numbers of QRMissionContracts.cpp. In a camp's own measures: days of
	// a store, trust from -100 to 100, hostility from 0 to 1.

	inline constexpr float WaterLow=4.f;            // days: below it a Commonwealth camp asks
	inline constexpr float FoodLow=2.5f;            // an engineers' yard asks
	inline constexpr float HungryRaiders=2.f;       // a raider comes to the fence
	inline constexpr float FriendTrust=25.f;        // from here on they trade (QRFactionComponent)
	inline constexpr float MinTrust=-20.f;          // below it they are enemies and offer nothing
	inline constexpr float FoeHeat=.25f;            // raiders with less in mind are nobody's talk
	inline constexpr float FoeReady=.35f;           // and from here on they put stores down
	inline constexpr int   FoeSoldiers=5;
	inline constexpr float MarchSoonHeat=.30f;      // of the capital, for the voice on the receiver
	inline constexpr int   RaidsBefore=2;           // before somebody speaks of the leader
	inline constexpr int   SamplePieces=3;
	// The map is 16 km across by default and may be 64, so far and near are
	// shares of the way from its middle to its edge.
	inline constexpr double NearCamp=.45;           // a site or raiders that trouble another camp
	inline constexpr double NearUs=.75;             // a wreck worth talking about
	inline constexpr double ApartM=1200.;           // below it a road between two camps is no road
	inline constexpr double NightCm=30000.;         // "past our fence at night"
	inline constexpr float  NightHours=24.f;        // how long they talk about it

	// ── How long ────────────────────────────────────────────
	// The hours of a row are for the work. The way there and back comes on top:
	// a kilometre on foot takes 170 to 290 seconds, 4 to 6 game hours.
	inline constexpr float HoursPerKm=5.f;
	inline constexpr float MostTravelHours=240.f;
	constexpr float TravelHours(double Metres) { return std::min(MostTravelHours,float(Metres*.001)*HoursPerKm); }
	// "Take them to {Camp}", in any of the three tables: somebody on foot keeps
	// up with us at a jog, so the way there comes on top of the row's hours.
	inline constexpr double FollowMps=2.8;
	constexpr bool TakesThere(const QRQuest::Way& W) { return QRQuest::Mentions(W.Goal,"Arrived:"); }

	// ── What is agreed for good ─────────────────────────────────

	// Treaty: they keep in touch, so trust does not fade. Bell: their people
	// thin a raid out. Border: no raid from them, and their ground is closed
	// after dark. Broken: a word was not kept, and no camp of that kind signs
	// anything again.
	enum class Pact : unsigned char { None, Treaty, Bell, Border, Broken };
	inline constexpr std::string_view PactNames[] = { "None", "Treaty", "Bell", "Border", "Broken" };
	constexpr Pact PactOf(std::string_view Name)
	{
		for (int I=1; I<int(std::size(PactNames)); ++I) if (Name==PactNames[I]) return Pact(I);
		return Pact::None;
	}
	inline constexpr float GivenUpTrust=-45.f;      // whoever thinks this of us has nothing left to agree on

	inline constexpr float BellHours=72.f;          // between two answers
	inline constexpr int   BellWounds=2;            // raiders who reach us limping
	inline constexpr float BellHarm=.5f;            // of their health
	inline constexpr double BellCm=40000.;          // raiders this near to our camp

	inline constexpr double BorderCm=11000.;        // the lights stand 80 m out; this far off is "at the fence"
	inline constexpr float BorderTrust=-4.f;        // once a night
	inline constexpr float BorderRestHours=12.f;
	constexpr bool IsDark(float DayProgress) { return DayProgress>=.55f && DayProgress<.95f; }

	// ── What it does to a camp ─────────────────────────────────

	inline constexpr float HeatPerPoint=.01f;       // "Heat 10" = .10 of hostility
	inline constexpr float RoundsPerSoldier=10.f;   // what the capital would give one more soldier
	inline constexpr int   LeastPeople=4;           // no contract empties a camp
	constexpr int PeopleAfter(int Now, int Change, int Out, int Cap)
	{
		const int Floor=std::max(std::min(Now,LeastPeople),Out);
		return std::clamp(Now+Change,Floor,std::max(Cap,Now));
	}
	// Blunt: soldiers who are not soldiers any more, or new ones. The camp
	// keeps its people either way.
	constexpr int SoldiersAfter(int Now, int Fewer, int People, int Out)
	{
		return std::clamp(Now-Fewer,0,std::max(0,People-Out));
	}
	// So many rounds the capital has over: what its stock would arm.
	constexpr int RoundsFrom(float Resources, float PerSoldier, int Wanted)
	{
		if (PerSoldier<=0.f || Resources<=0.f) return 0;
		return std::clamp(int(Resources/PerSoldier*RoundsPerSoldier),0,Wanted);
	}
	constexpr float CostOf(int Rounds, float PerSoldier) { return float(Rounds)/RoundsPerSoldier*PerSoldier; }
	// Of one pile, how much goes to the side that gets so many in a hundred.
	// The odd piece falls to them on the first pile, to the others on the next.
	constexpr int ShareOf(int Pile, int Percent, int Index)
	{
		const int Whole=Pile*std::clamp(Percent,0,100);
		return std::min(Pile,Whole/100+(Whole%100!=0 && Index%2==0 ? 1 : 0));
	}
	// Nothing on their shelf that they promised: it is owed, and that counts.
	inline constexpr float OwedTrust=5.f;
	// Rounds are counted in fives where other goods are counted in pieces.
	constexpr int PieceOf(std::string_view Id) { return Id.substr(0,4)=="AMO_" ? 5 : 1; }
	inline constexpr double PayCm=15000.;           // who stands this near to the gate gets it
}
