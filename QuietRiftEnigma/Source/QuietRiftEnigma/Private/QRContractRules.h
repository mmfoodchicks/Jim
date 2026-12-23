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
			"\"We put it to a vote, whether to ask you. It was eleven to nine. The intake's silted shut and by the book we have {N} days of water. Would you help us dig? You'd get filters for it, or food. That was voted too.\"",
			72.f, 10.f,
			"{Them} dug its intake free alone. It took too long. There is an entry about you in their book.", "Aid Water -20; Folk -1; Trust -6",
			"", "", {}, 3,
			{
				{ "We will dig with you", "Three places near their camp. They give filters or food off their shelf, and a treaty: their trust does not fade any more.",
					"Peak Used >= 3 and Level Back >= 1", "Clear the intake near {Them}, then tell them at the gate", "",
					"Aid Water 60; Trust 12; Pact Treaty; Points Water 6; Compass Compassion 1; Pay CON_FILTER*,EQP_WATER*,FOD_* 4",
					"The water runs again at {Them}. They entered your hours in the book and wanted a signature. {For}", 0, "", "", "", "",
					{ 3, "Clear", "Silted intake", Look::Track, 14.f, "", 1.6f } },
				{ "Here is how we clean ours", "Your filters, copied down. They need less help, and give a treaty for it.",
					"", "", "", "Aid Water 30; Trust 8; Pact Treaty; Points Water 4; Compass Science 1",
					"They copied it twice, once for the wall. \"So that's what the pellets are for. We've been putting them in the lamp.\"", 0, "", "",
					"Tech:TN_WATER_SAFETY >= 1", "Nobody of ours has worked out yet how water is made safe." },
				{ "Water has a price", "They pay now, with what lies on their shelf. They will tell the other camps.",
					"", "", "", "Trust -18; Heard Commonwealth -8; Compass Compassion -1; Morale -2; Pay CON_*,FOD_*,MAT_*,CMP_* 8",
					"They paid, and asked for a receipt. {For}" },
			} }, Side::Commonwealth, "If nobody helps, they will lose water, and people with it." },

		{ { "FQ_002", "Refugee Sponsorship", Sort::Choice, From::Event, Voice::Gate, "", "",
			"People have left {Foe} and walked to {Them}. One of them did not arrive. Somebody at the gate asks for help.",
			"", "",
			"\"{N} of them set out and we've counted one short. {Name}, had a bad foot. The others say {Dir}, by a fire, if it's still burning. We'd go ourselves but we've got nobody who can carry. If you'd rather keep them, keep them, only tell us, so we can close the list.\"",
			48.f, 9.f,
			"Somebody found {Name} beside the path, days later.", "Trust -5; Morale -3; Compass Compassion -1",
			"", "", {}, 3,
			{
				{ "We bring them to your gate", "A walk there and a walk back, with somebody who is slow. They give food or cloth off their shelf, and trust.",
					"Level Arrived:60 >= 1", "Find {Name}, {Dir}, and bring them to {Them}", "",
					"Folk 1; Trust 14; Compass Compassion 1; Heard Commonwealth 4; Pay FOD_*,CMP_*,MED_* 3; Part",
					"The others had kept a bowl for {Name}, and it was cold, and they heated it again. {For}" },
				{ "They can stay with us", "One more to feed, and one more to work.",
					"Level Home:50 >= 1", "Find {Name}, {Dir}, and bring them home", "",
					"Join; Trust 6; Morale 3; Compass Compassion 1",
					"{Name} is staying with us. {Them} has sent a note with the date they were taken off the list." },
				{ "We cannot go", "They will not hold it against you for long.",
					"", "", "", "Trust -4; Compass Compassion -1",
					"\"I'll tell the others you were asked.\"" },
			} }, Side::Commonwealth, "If nobody goes, {Name} stays out there." },

		{ { "FQ_003", "Mutual Defense Bell", Sort::Choice, From::Event, Voice::Gate, "", "",
			"{Them} counts raiders at its fence. Somebody at the gate asks for a word with you.",
			"", "",
			"\"{Foe} came as far as the fence last night. They stood there and counted us, out loud. We've had a meeting about it. If there was a line between us, half way, with a bell on each end, would you come if it rang? We would. That was unanimous.\"",
			72.f, 0.f,
			"{Foe} came back in the night. {Them} lost two people and half their food.", "Folk -2; Aid Food -25; Feed 15; Trust -5",
			"", "", {}, 3,
			{
				{ "Put up the line, and come when it rings", "Two masts half way. When raiders are at your camp their people wound some of them first, once in three days. The raiders will hate you both for it.",
					"Peak Used >= 2 and Level Back >= 1", "Put up the signal masts half way, {Dir}, then tell them at the gate", "",
					"Trust 12; Pact Bell; Heat 15; Compass Security 1",
					"The bell at {Them} rings now when yours does. They have tested it five times today.", 0, "", "", "", "",
					{ 2, "Put up", "Signal mast", Look::Antenna, 9.f, "", 2.4f } },
				{ "We warn each other, no more", "Nobody owes anybody a fight. They show you where the raiders live.",
					"", "", "", "Trust 4; Heat 4; MarkFoe",
					"They marked {Foe} on your map and corrected two of your streams while they had the pencil." },
				{ "Keep us out of it", "The raiders have no new reason to come to you.",
					"", "", "", "Trust -5",
					"\"It'll go in the minutes, you understand. I have to put something.\"" },
			} }, Side::Commonwealth, "If nobody answers, they stand alone the next time." },

		// ── The Concordat, the sheet's Security Junta ───────────────
		{ { "FQ_004", "Proof of Discipline", Sort::Choice, From::Event, Voice::Subject, "", "Roster >= 4",
			"A courier of the Concordat is coming up to the camp, alone, in dark kit. They have a question for you.", "", "",
			"\"{Name}, Concordat, Inspections. Your settlement is due for review. Settlements found able to guard themselves are left as they are. The others are brought under administration. The review takes twelve hours and I'll need a chair.\"",
			36.f, 12.f,
			"{Name} waited the full hour the form allows and left. You have been entered as unable to guard yourselves.", "Heat 12; Trust -5; Morale -1",
			"", "", {}, 3,
			{
				{ "Look as long as you like", "For twelve hours: three guards, three weapon kits in the racks, no worn wall. They give rounds from the capital's stock, a drill for your guards, and four days without a raid.",
					"Level Roster:Guard >= 3 and Level Kits >= 3 and Level WallsWorn <= 0 and Level Hours >= 12",
					"{Name} watches the camp for half a day: three guards, three kits, no worn wall", "",
					"Drill 12; Arms 30; Hush 96; Trust 15; Compass Security 2",
					"{Name} walked the fence twice, counted the kits and asked who had made the hinges. The capital leaves you alone for some days. {For}" },
				{ "Perhaps this helps with the form", "6 pieces of food or medicine. The form says what you want it to say, for two days.",
					"", "", "FOD_*,MED_*=6", "Hush 48; Trust 3; Morale -1",
					"{Name} put it in the bag, ticked every box without looking up and asked for the date." },
				{ "We answer to nobody", "The camp will like it. The capital will not.",
					"", "", "", "Morale 3; Heat 12; Trust -6; Compass Autonomy 2",
					"\"There's a space for remarks. How are you spelling 'nobody'?\"" },
			} }, Side::Concordat, "If nobody answers, the capital takes you for weak." },

		{ { "FQ_005", "The Cache Ledger", Sort::Choice, From::Event, Voice::Subject, "", "",
			"A courier of the Concordat is coming up to the camp, alone, in dark kit. They have a question for you.", "", "",
			"\"A consignment of ours was not received. It is believed to be {Dir}. {Foe} has made a claim on it. I need the number of crates, from somebody who is not {Foe}. If the seals are whole when I send for them, you may buy rounds from the capital's stock. I am not cleared to say what is in them.\"",
			48.f, 12.f,
			"{Foe} carried the crates off. They have more rounds than before.", "Blunt -3; Trust -4",
			"", "", {}, 3,
			{
				{ "We count them and leave them", "They give rounds out of the capital's stock, as many as it can spare.",
					"Peak Used >= 4 and Level Back >= 1", "Count the crates {Dir}, then tell {Name} at the fence", "",
					"Trust 10; Heat 6; Compass Security 1; Arms 45; Part",
					"\"Four. That agrees with the docket. Sign here, and here.\" {For}", 0, "", "", "", "",
					{ 4, "Count", "Ammunition crate", Look::Crate, 8.f, "", .9f } },
				{ "Say yes, and empty them", "What is in the crates is yours. The capital comes to fetch it.",
					"Peak Used >= 4", "Empty the crates {Dir}", "",
					"Trust -20; Compass Extraction 1; Raid; Part",
					"The crates are empty. Somebody was lying on the hill with a glass the whole time, and the Concordat has set out.", 0, "", "", "", "",
					{ 4, "Take", "Ammunition crate", Look::Crate, 8.f, "AMO_PISTOL*20;AMO_RIFLE*15;AMO_SHOTGUN*10;AMO_SMG*20", .9f } },
				{ "Burn them, then nobody shoots with them", "The raiders have to do without. So does the capital.",
					"Peak Used >= 4", "Set fire to the crates {Dir}", "",
					"Blunt 3; Heat 8; Trust -3; Morale 1; Part",
					"It went off for ten minutes. {Foe} will be short of rounds for a while. {Name} has put the consignment down as weather damage.", 0, "", "", "", "",
					{ 4, "Set fire to", "Ammunition crate", Look::Crate, 8.f, "", .9f } },
			} }, Side::Concordat, "If nobody goes, the raiders carry them off." },

		{ { "FQ_006", "Prisoner Transfer", Sort::Choice, From::Event, Voice::Subject, "", "",
			"A courier of the Concordat is coming up to the camp, alone, in dark kit. They have a question for you.", "", "",
			"\"There are two persons held at {Place}, no papers. Under 'next of kin' they've put you. Their board comes to eight meals. If it's settled by the end of the week they are released to you. If it isn't, they are assigned.\"",
			36.f, 15.f,
			"Nobody came for the two in the pen. They have been given rifles and a number each.", "Folk 2; Morale -3; Compass Compassion -1",
			"", "", {}, 3,
			{
				{ "Pay for them", "8 pieces of food. Two people come to your camp and stay.",
					"", "", "FOD_*=8", "Arrive 2; Morale 2; Trust 4; Compass Compassion 1",
					"By evening two people stood at the gate. One of them still had the receipt." },
				{ "We will open that pen ourselves", "Put the post out of action. Whoever is in the pen is free then. The capital will not thank you.",
					"Level PostDown >= 1", "Break open the holding pen {Dir}", "",
					"Arrive 2; Morale 5; Trust -10; Heat 10; Compass Compassion 2",
					"The pen is open. The two of them have set out for your camp, by the back way." },
				{ "They are not our people", "Somebody in the camp may have known them.",
					"", "", "", "Folk 2; Morale -4; Trust 2; Compass Compassion -2; Compass Security 1",
					"\"Then I'll strike that line.\" Somebody at supper asked what the two had looked like." },
			} }, Side::Concordat, "If nobody answers, they are pressed into service." },

		// ── The Science Directorate ────────────────────────────
		{ { "FQ_007", "Sample Exchange", Sort::Choice, From::Event, Voice::Gate, "", "",
			"{Them} asks for a sample, and it has to be labelled. Somebody waits at their gate.",
			"", "",
			"\"Seven of ours ate {What}. Four are ill. Which tells us nothing, because they all ate other things as well. We'd need {N} pieces that have been properly tested, labelled, and the label should say by whom. The last people brought us a bag. It was warm. There was no label on the bag.\"",
			72.f, 8.f,
			"{Them} tested {What} on two volunteers. One of them has written up the results.", "Folk -1; Trust -4",
			"", "", {}, 3,
			{
				{ "You get them tested", "Test it on your Research Bench, then bring {N} pieces. They give medicine off their shelf, and what they know.",
					"Level Tested >= 1 and Level Back >= 1", "Test {What}, then bring {N} pieces of it to {Them}", "",
					"Points Medicine 8; Points Ecology 8; Trust 12; Compass Science 1; Pay MED_* 3",
					"They read the label before they looked at you. \"You've put the time on it! Come in, come in, mind the cable.\" {For}", 0, "", "", "", "", {}, "{Item}={N}" },
				{ "Here, take these as they are", "{N} pieces, untested. It may be fine.",
					"", "", "{Item}={N}", "Trust 5; Pay MED_* 1",
					"Nobody died of it. They have sent you a blank label to copy. {For}", 1,
					"Folk -2; Aid Medicine -20; Trust -25; Compass Science -1; Morale -2",
					"Two of theirs were dead by morning, and the rest need every drop of medicine they have. They know whose sample it was." },
				{ "Test it yourselves", "They have a bench of their own.",
					"", "", "", "Trust -3",
					"\"Well, we can. It means asking for volunteers again. I'd hoped not to have to ask.\"" },
			} }, Side::Science, "If nobody brings one, they test it on themselves." },

		{ { "FQ_008", "Unsafe Experiment", Sort::Choice, From::Event, Voice::Gate, "", "",
			"The lamps at {Them} flicker, and people there have burns. Somebody at the gate wants to talk to you, quietly.",
			"", "",
			"\"Not so loud, please. They're putting something from {Place} through a cell culture. I did the first two runs myself, so I can't exactly ... there are two people in there with burns that won't close. I don't have the vote to stop it. You wouldn't need one.\"",
			60.f, 0.f,
			"The thing behind the tents at {Them} blew out in the night. They lost two people and most of their medicine.", "Folk -2; Aid Medicine -25; Stir 25; Trust -4",
			"", "", {}, 3,
			{
				{ "We help you to shut it down", "Three devices round their camp. They give medicine off their shelf, and their notes.",
					"Peak Used >= 3 and Level Back >= 1", "Shut down the three devices round {Them}, then go to the gate", "",
					"Settle; Trust 10; Points Medicine 8; Points Remnant 6; Compass Compassion 1; Pay MED_* 3",
					"The devices are cold, and one of the two with burns has slept. {For}", 0, "", "", "", "",
					{ 3, "Shut down", "Humming device", Look::Device, 24.f, "", 1.3f } },
				{ "Tell me where the notes are", "A case behind the tents. Take it and be gone. They will know who it was.",
					"Peak Used >= 1 and Level Gate:120 <= 0", "Take the case near {Them} and get away with it", "",
					"Points Remnant 14; Points Medicine 6; Trust -18; Heard Science -8; Compass Extraction 1",
					"You have the notes. {Them} has put up a drawing of you at the gate, and it's a good one.", 0, "", "", "", "",
					{ 1, "Take", "Case of notes", Look::Core, 20.f, "", .4f } },
				{ "That's your own affair", "It goes wrong, sooner or later.",
					"", "", "", "Folk -2; Aid Medicine -20; Stir 20; Morale -2; Compass Compassion -1",
					"Two days later there was a round black patch where the tent had been. Two people had been in it." },
			} }, Side::Science, "If nobody stops it, it goes wrong." },

		{ { "FQ_009", "Remnant Reading Pact", Sort::Choice, From::Event, Voice::Gate, "", "",
			"{Them} reads {Place} as well. They would like a word about it at their gate.",
			"", "",
			"\"You've been at {Place}. You left a glove. We were there the day after and it was already warm, and I'd put that down to you, partly, eighty per cent. If two crews keep going in on different days it will wake. Could we agree on one reading? You take it, while it's calm, and we both use it.\"",
			72.f, 0.f,
			"They went on alone at {Place}, and it has got warmer.", "Stir 20; Trust -4",
			"", "", {}, 3,
			{
				{ "One reading for both", "Study it while it sleeps or is hardly warm, then bring them the page. They add theirs, the place calms down, and it is a treaty.",
					"Peak Studied >= 1 and Level Wake <= 1 and Level Back >= 1", "Study {Place} while it is calm, then bring the reading to {Them}", "",
					"Settle; Points Remnant 14; Trust 12; Pact Treaty; Compass Remnant 1; Compass Science 1",
					"They found a mistake in yours, and you found one in theirs. Nobody goes there now without telling the other." },
				{ "Say yes, and keep it to ourselves", "You read it alone. They find out, and no camp of theirs signs anything with you again.",
					"Peak Studied >= 1", "Study {Place} without telling anybody", "",
					"Points Remnant 12; Stir 15; Trust -25; Heard Science -10; Pact Broken; Compass Extraction 1",
					"You have the reading. They heard of it before you were home." },
				{ "Then we stay away from it", "It can calm down again.",
					"", "", "", "Settle; Trust 3",
					"\"Oh. Good. I'd prepared several more arguments.\"" },
			} }, Side::Science, "If nobody answers, they go on alone, and it wakes." },

		// ── The Engineer Compact ──────────────────────────────
		{ { "FQ_010", "Parts For Power", Sort::Choice, From::Event, Voice::Gate, "", "",
			"{Them} has every tool there is and nothing to eat. Somebody at their gate asks for you.",
			"", "",
			"\"We've got a lathe, two presses and {N} days of food. Somebody of ours went for more and is sat by the road with it, too scared to walk the last bit. So either you fetch them or you feed us. We'll mend whatever you've got.\"",
			60.f, 8.f,
			"Three people left {Them} with their tools on their backs.", "Folk -3; Trust -3",
			"", "", {}, 3,
			{
				{ "We bring you something to eat", "12 pieces of food, handed over at the gate. They mend everything you carry, and give parts off their shelf.",
					"Level Back >= 1", "Bring 12 pieces of food to {Them}", "",
					"Aid Food 14; Trust 10; Service; Compass Infrastructure 1; Pay CMP_*,MAT_*,TOL_* 5",
					"They ate standing up. Then they took your tools off you, had a good laugh at the state of them, and brought them back mended. {For}", 0, "", "", "", "", {}, "FOD_*=12" },
				{ "We fetch your sacks", "One of theirs sits by the way with the food and does not dare go on alone. Walk with them. The raiders will hear of it.",
					"Level Arrived:60 >= 1", "Meet {Name}, {Dir}, and walk with them to {Them}", "",
					"Aid Food 30; Trust 12; Service; Heat 6; Compass Security 1; Pay CMP_*,MAT_* 3; Part",
					"{Name} put the sacks down and went straight to sleep on them. The bench worked on your tools until dark. {For}" },
				{ "We have nothing to spare", "They have heard that before.",
					"", "", "", "Trust -3",
					"\"Right. Well. Had to ask.\"" },
			} }, Side::Engineers, "If nobody helps, people walk away from the yard." },

		{ { "FQ_011", "Bridge Crew", Sort::Choice, From::Event, Voice::Gate, "", "",
			"{Them} wants to mend the way between your camps. They ask for somebody at their gate.",
			"", "",
			"\"That slope half way over to you. It's come down three times. Needs shoring in three places, six timbers, and I want a lamp on it and somewhere to sleep, because my lot won't walk it in one go. You in?\"",
			96.f, 0.f,
			"{Them} did their half of the road and stopped at the middle, to the metre.", "Trust -8",
			"", "", {}, 3,
			{
				{ "We build it together", "6 logs or planks now, then three places to shore up, and a lamp and a bunk beside them. People walk that way faster as long as both stand.",
					"Peak Used >= 3 and Level LampsNear:40 >= 1 and Level RestNear:40 >= 1", "Shore up the slope half way, {Dir}, with a lit lamp and a bunk beside it", "MAT_*_LOG,MAT_*_PLANK=6",
					"Road; Trust 12; Morale 2; Compass Infrastructure 1",
					"There is a road to {Them} now. Somebody has already scratched a rude word into the lamp post.", 0, "", "", "", "",
					{ 3, "Shore up", "Loose slope", Look::Log, 10.f, "", 2.f } },
				{ "You dig, we pay for it", "16 pieces of material or parts. Only the lamp and the bunk are left to you.",
					"Level LampsNear:40 >= 1 and Level RestNear:40 >= 1", "Put up a lit lamp and a bunk half way, {Dir}", "MAT_*,CMP_*=16",
					"Road; Trust 9; Compass Infrastructure 1",
					"There is a road to {Them} now. They have put up a board with the names of the people who dug it." },
				{ "The old way is good enough", "It is, in dry weather.",
					"", "", "", "Trust -3",
					"\"Suit yourself. Mind the third bend.\"" },
			} }, Side::Engineers, "If nobody comes, the way stays as bad as it is." },

		{ { "FQ_012", "Grid Isolation", Sort::Choice, From::Event, Voice::Gate, "", "",
			"The lamps at {Them} burn too bright, and {Place} hums along with them. Somebody at their gate wants to talk.",
			"", "",
			"\"Don't laugh. We ran a line to the thing at {Place}. Asked it for two kilowatts and it's giving us nine. And I've turned it down! I've turned it right down. I need three isolators in, all on the same day, and I'm two pairs of hands short.\"",
			60.f, 0.f,
			"The lamps at {Them} went out one after the other, and {Place} lit up instead.", "Stir 40; Folk -1; Trust -4",
			"", "", {}, 3,
			{
				{ "Fit the isolators with them", "Three places round their yard. They give parts off their shelf, and show you how it is done.",
					"Peak Used >= 3 and Level Back >= 1", "Fit the three isolators round {Them}, then tell them at the gate", "",
					"Settle; Points Electronics 10; Trust 10; Compass Infrastructure 1; Pay CMP_*,MAT_* 4",
					"The lamps are down to what they should be, and the lathe has stopped starting by itself. {For}", 0, "", "", "", "",
					{ 3, "Fit", "Isolator", Look::Fuse, 22.f, "", .5f } },
				{ "Cut the feed, and do not ask them", "One box beside their yard. Take it and walk away. It ends at once, and they sit in the dark.",
					"Peak Used >= 1 and Level Gate:120 <= 0", "Take the feed out near {Them} and get away with it", "",
					"Settle; Settle; Points Electronics 5; Trust -14; Heard Engineers -6",
					"The yard is dark and {Place} has gone cold. They found the cut end in the morning, and the marks of your cutters on it.", 0, "", "", "", "",
					{ 1, "Take apart", "Feed box", Look::Device, 26.f, "RAW_WIRE*6", .9f } },
				{ "Sort it out yourselves", "They give parts, so that nobody asks again.",
					"", "", "", "Stir 30; Trust 3; Compass Extraction 1; Pay CMP_*,MAT_* 5",
					"They handed it over and didn't meet your eye. {For}" },
			} }, Side::Engineers, "If nobody helps, they go on feeding it." },

		// ── The Free Scavengers ───────────────────────────────
		{ { "FQ_013", "Finders Keepers", Sort::Choice, From::Place, Voice::Gate, "", "",
			"{Them} has found a wreck and wants to talk before somebody does something stupid. At their gate.",
			"", "",
			"\"So we've found one. {Dir}, that's all you get for free. Doors shut, seals on, nobody's touched it. I could be there by tonight. But you've got people, and you've got faces I don't mind, so. What's it worth?\"",
			48.f, 6.f,
			"{Them} emptied the wreck. What lay about there is on their shelf now.", "Haul 100",
			"", "", {}, 4,
			{
				{ "Half each", "They take half of what lies there now, and mark the rest on your map.",
					"", "", "", "Haul 50; Intel; Trust 5",
					"{Place} is on your map. Half of it is still there, and it's the heavier half." },
				{ "Sell us the map", "8 parts, rounds or pieces of medicine. Nobody else goes there.",
					"", "", "CMP_*,AMO_*,MED_*=8", "Intel; Trust 4",
					"{Place} is on your map. \"Never heard of it,\" they say, and bite one of the parts." },
				{ "Then let us race for it", "They only say that it lies {Dir}. If you are there first it is yours. If not, it is theirs.",
					"Peak Near:80 >= 1", "Get to the wreck before they do. It lies {Dir}", "",
					"Intel; Trust 3; Morale 3; Compass Autonomy 1",
					"You were first at {Place}. They came over the ridge, saw you, and one of them had to pay another one something." },
				{ "Say no, and follow their tracks", "It costs nothing that way. They will notice, and they will tell the others.",
					"", "", "", "Intel; Trust -15; Heard Scavengers -8; Compass Extraction 1",
					"{Place} is on your map. They found your boot prints next to theirs the whole way." },
			} }, Side::Scavengers, "If nobody answers, they empty it themselves." },

		{ { "FQ_014", "No Bosses", Sort::Choice, From::Event, Voice::Gate, "", "",
			"{Them} offers to work for you, in their own way. Somebody waits at their gate.",
			"", "",
			"\"{Place}. It's on your map, I've seen your map, don't ask. You're busy. We're not. Half of what comes out goes in your stores and I don't fill in anything, I don't get counted, and nobody walks behind me with a rifle.\"",
			48.f, 8.f,
			"They worked {Place} for somebody else.", "Haul 60; Trust -2",
			"", "", {}, 3,
			{
				{ "Work it your own way", "Less than a day. Half of what lies there comes into your stores, the rest onto their shelf. Your guards and the capital will not like it.",
					"Level Hours >= 18", "They are working {Place}. Half of it comes to your stores", "",
					"Crew 50; Trust 8; Compass Autonomy 2",
					"It was all in front of the store in the morning, with a pair of somebody's socks drying on top. {For}" },
				{ "With one of our guards along", "Three quarters of it comes into your stores. They will not forget the guard.",
					"Level Hours >= 18", "They are working {Place}, with a guard of ours beside them", "",
					"Crew 75; Trust -6; Compass Security 1",
					"Your guard counted it, they counted your guard's count, and they left without eating. {For}", 0, "", "", "Roster:Guard >= 2", "You need two guards for that: one goes along, one stays." },
				{ "Not on our ground", "Some of your own people will sleep better.",
					"", "", "", "Trust -6; Morale 1; Compass Autonomy -1",
					"\"Your ground. Did you hear that? They've got ground.\"" },
			} }, Side::Scavengers, "If nobody answers, they ask somebody else." },

		{ { "FQ_015", "The Bad Deal", Sort::Choice, From::Event, Voice::Gate, "", "",
			"{Them} owes somebody, and it shows. They ask for a quiet word at the gate.",
			"", "",
			"\"Shelf's a bit thin today. Yes. Funny story. We owe {Foe} ten meals and they're not the sort you write a letter to. I'm not asking you for anything! You asked about the shelf.\"",
			60.f, 12.f,
			"{Foe} collected. Two people at {Them} could not pay, and were taken along.", "Folk -2; Blunt -2; Feed 10; Trust -2",
			"", "", {}, 4,
			{
				{ "We pay it", "10 pieces of food. The raiders are fed and stay at home for three days, and the scavengers owe you.",
					"", "", "FOD_*=10", "Feed 10; Hush 72; Trust 16; Compass Compassion 1",
					"They carried it over the ridge themselves. All of them came back." },
				{ "Tell them the debt is ours now", "The raiders come to you to collect. The scavengers owe you for it.",
					"", "", "", "Trust 22; Heard Scavengers 6; Compass Security 1; March",
					"The word is out. {Foe} has set out for your camp." },
				{ "Then tell us where they live", "Other camps will hear it from you. The scavengers won't like that.",
					"", "", "", "MarkFoe; Blunt 2; Heat 10; Trust -8; Heard Commonwealth 5",
					"They drew it in the dirt and rubbed it out with a boot. {Foe} is on your map, and soon on others." },
				{ "Then you can owe us as well", "They pay for your silence, with what lies on their shelf.",
					"", "", "", "Trust -25; Compass Compassion -2; Morale -2; Pay AMO_*,WPN_*,ATT_*,RIG_*,RAW_* 10",
					"\"That's how it is, is it?\" They put it on the table. {For}" },
			} }, Side::Scavengers, "If nobody does anything, the raiders collect." },

		// ── A camp that is afraid, the sheet's Holdfast ─────────────
		{ { "FQ_016", "Do Not Bring It Here", Sort::Choice, From::Event, Voice::Gate, "", "",
			"{Them} keeps you off at shouting distance. They want to see something from you first.",
			"", "",
			"\"That's near enough! No, there! You've got {What} over there, we've had somebody look. You bring that in here and we've all got it. One clean day. A whole one! Then you can come as far as the post.\"",
			96.f, 10.f,
			"{Them} has moved its fence a little further out.", "Trust -5",
			"", "", {}, 3,
			{
				{ "Give us a day", "Nobody sick and no turned bed in your camp for a whole day, then go and tell them. They give food or medicine off their shelf, and open up to you.",
					"Level Sick <= 0 and Level Beds:Mutated <= 0 and Held Days >= 1 and Level Back >= 1", "A whole day with nobody sick and no turned bed, then go to the gate of {Them}", "",
					"Trust 22; Compass Science 1; Pay MED_*,FOD_* 3",
					"They let you come as far as the post, and then one of them came out to it. {For}" },
				{ "We keep our sick outside the fence", "They believe it at once. Your own people hear it too.",
					"", "", "", "Trust 14; Morale -8; Compass Compassion -2; Compass Isolation 1",
					"\"Good! Keep them there!\" It was loud enough for your own people to hear." },
				{ "Then stay in there", "Nothing changes.",
					"", "", "", "Trust -4",
					"\"We will! What do you think the fence is for?\"" },
			} }, Side::Wary, "If you do nothing, their gate stays shut." },

		{ { "FQ_017", "Closed Gate Medicine", Sort::Choice, From::Event, Voice::Gate, "", "",
			"{Them} has medicine, and a gate that stays shut. One of ours needs it.",
			"", "",
			"\"We've got some! You're not coming in for it! See the flat stone? Put food on that, six, and go back thirty steps. Thirty! I'll count them!\"",
			72.f, 8.f,
			"{Them} keeps its medicine, and its gate shut.", "Trust -2",
			"", "", {}, 3,
			{
				{ "Put food on the stone", "6 pieces of food. They put medicine on the stone, if there is any on their shelf.",
					"", "", "FOD_*=6", "Aid Food 6; Trust 6; Pay MED_* 4",
					"Somebody came out with a scarf over their mouth and two pairs of gloves on, and picked it up with a stick. {For}", 0, "", "",
					"Shelf:MED_* >= 1", "There is no medicine on their shelf this morning. Ask again tomorrow." },
				{ "Take it", "What lies on their shelf is yours then. Every camp will hear of it, and your own people too.",
					"", "", "", "Trust -60; Heard Commonwealth -15; Heard Science -15; Heard Engineers -10; Morale -8; Compass Compassion -3; Pay MED_* 20",
					"They stood back and let you. One of them kept asking you to leave the small bottle. {For}", 0, "", "",
					"Shelf:MED_* >= 1", "There is no medicine on their shelf this morning." },
				{ "Show them that nobody here is ill", "Nobody sick and nobody wounded in your camp, then go and tell them.",
					"Level Sick <= 0 and Level Wounded <= 0 and Level Back >= 1", "Get everybody well, then go to the gate of {Them}", "",
					"Trust 18; Compass Science 1; Pay MED_* 2",
					"They made you show your hands and put out your tongue, from three metres off. Then they opened the gate. {For}" },
			} }, Side::Wary, "If nobody finds a way, they keep it." },

		{ { "FQ_018", "Border Lights", Sort::Choice, From::Event, Voice::Gate, "", "",
			"{Them} wants lights between your ground and theirs. Somebody waits at their gate.",
			"", "",
			"\"One of yours went past the fence last night! I had them in the sights! I'm not saying I'd have, I'm saying I had them! Put four lights round us so I can see who it is, and after dark you stay your side of them. We'll do the same for you.\"",
			72.f, 0.f,
			"Somebody at {Them} fired at a shadow last night. It was a bush.", "Trust -5; Heat 15; Morale -1",
			"", "", {}, 2,
			{
				{ "We set the lights up", "Four places round their camp. From then on they leave your camp alone, and after dark their ground is closed to you.",
					"Peak Used >= 4 and Level Back >= 1", "Set up the four lights round {Them}, then tell them at the gate", "",
					"Trust 12; Pact Border; Compass Isolation 1",
					"Four lights stand round {Them}. Stay outside them after dark, and they won't shoot.", 0, "", "", "", "",
					{ 4, "Set up", "Boundary light", Look::Antenna, 80.f, "", 1.6f } },
				{ "We walk where we like", "So do they, then.",
					"", "", "", "Trust -8; Heat 20; Compass Autonomy 1",
					"\"I've told you now! You heard me tell you!\"" },
			} }, Side::Wary, "If nobody does it, somebody shoots first." },

		// ── The raiders ────────────────────────────────────
		{ { "FQ_019", "The Price of Hunger", Sort::Choice, From::Event, Voice::Subject, "", "",
			"", "", "",
			"\"I'm {Name}. I'm from {Them}. They don't know I'm here. We haven't had anything since the day before yesterday, and when it's like that they go and get it off somebody, and you're the closest. I don't want to do it again. So I came to ask.\"",
			12.f, 7.f,
			"{Name} waited at the fence until the light was gone, and then went back to {Them}.", "Heat 10; March",
			"", "", {}, 4,
			{
				{ "Give them something to eat", "12 pieces of food. Whoever has eaten does not come to take it. Most of the time.",
					"", "", "FOD_*=12", "Aid Food 14; Heat -35; Hush 96; Morale 1; Compass Compassion 2",
					"{Name} carried it off in two sacks, stopping every few steps to change hands. There will be no raid from there this week.", 25,
					"Aid Food 14; Heat 10; Compass Compassion 2",
					"They ate. Somebody asked {Name} where it came from, and {Name} told them." },
				{ "Stay here, and bring who wants to come", "Two more to feed, and two fewer over there. Not everybody here will like it.",
					"", "", "", "Join; Arrive 1; Folk -2; Blunt 1; Heat 8; Morale -2; Compass Compassion 1",
					"{Name} stayed. After dark one more came over the fence and called their name until somebody woke up." },
				{ "The Concordat has full stores", "They try it there, and some of them do not come back.",
					"", "", "", "Aid Food 10; Folk -2; Blunt 2; Hush 72; Heard Concordat -4; Compass Compassion -1",
					"\"Is that true, though?\" asked {Name}. Two nights later there was shooting, far off, near the capital." },
				{ "Go home", "They will come, and few of them can still run.",
					"", "", "", "Blunt 2; Heat 10; March",
					"\"They said you'd say that.\" They have set out already." },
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
					"It took an hour to burn down. {Them} has to collect all of it again.", 0, "", "", "", "",
					{ 3, "Set fire to", "Raiders' crate", Look::Crate, 5.f, "", 1.f } },
				{ "Carry it home", "It is real, and it is heavy. They count as well as you do.",
					"Peak Used >= 3", "Empty the crates {Dir}", "",
					"Blunt 2; Aid Food -10; Heat 20; Compass Extraction 1; March",
					"It is yours now. {Them} has found the empty tarp and set out for your camp.", 0, "", "", "", "",
					{ 3, "Take", "Raiders' crate", Look::Crate, 5.f, "AMO_PISTOL*24;FOD_RATION_BAR*6;MED_BANDAGE*4", 1.f } },
				{ "Leave something in it for them", "One explosive arrow or bolt. It kills people, and some of yours will ask who thought of that.",
					"Level Hours >= 8", "They will fetch it tonight. Stay away from it", "AMO_ARROW_EXPLOSIVE,AMO_BOLT_EXPLOSIVE=1",
					"Folk -3; Blunt 3; Heat 15; Morale -2; Compass Compassion -2",
					"There was one bang before sunrise. {Them} has three people fewer." },
			} }, Side::Splinter, "If nobody touches it, they fetch it before they come." },

		{ { "FQ_021", "The Leader Is The Raid", Sort::Choice, From::Person, Voice::Camp, "", "Roster >= 3",
			"{Who}: \"Every time it is the same voice shouting over there. Without it {Them} is a few hungry people who have nowhere to go.\"",
			"", "",
			"\"Every time it is the same voice shouting over there. Without it {Them} is a few hungry people who have nowhere to go. Do we have to keep shooting at all of them?\"",
			168.f, 12.f,
			"Nobody decided anything. You could hear the shouting again last night.", "Heat 5",
			"", "", {}, 3,
			{
				{ "Wait for that voice, and end it", "The leader walks along whenever five or more of them come. Stop that one.",
					"Level Headless >= 1", "The leader of {Them} comes with every big party. Stop them", "",
					"Hush 120; Blunt 2; Leader 10; Morale 4; Compass Security 1",
					"The leader of {Them} is dead. The others are arguing about who gets the coat." },
				{ "Feed the hungry ones behind the leader's back", "14 pieces of food, and a word with every sack. It may cost the leader the camp.",
					"", "", "FOD_*=14", "Aid Food 14; Headless; Folk -3; Hush 96; Compass Compassion 2",
					"Somebody at {Them} said it out loud, at supper, in front of the leader: it was your food. The leader has gone, and a few others with them.", 45,
					"Aid Food 14; Hush 48; Heat 5; Compass Compassion 1",
					"They ate. The leader made a speech and took the credit for it." },
				{ "Make the leader an offer", "30 rounds, and they look elsewhere for a week. The camp will not like it, and they will shoot with them one day.",
					"", "", "AMO_PISTOL,AMO_RIFLE,AMO_SMG,AMO_SHOTGUN=30", "Blunt -2; Hush 168; Morale -5; Heard Commonwealth -4; Compass Security -1",
					"The leader took it and asked what else you had. They will come again, but not this week." },
			} }, Side::Splinter, "If nobody decides, everything goes on as it was." },

		// ── The Remnant-touched ──────────────────────────────
		{ { "FQ_022", "The Bright Lie", Sort::Choice, From::Event, Voice::Subject, "", "",
			"", "", "",
			"\"{Name}. I sit with a lamp at {Place}. It has no wire. You put your hand on it and you ask, and it is warm. I asked it where my brother is. Eleven of us sit there. You look tired. Come and sit.\"",
			48.f, 0.f,
			"One of ours went along with {Name} and came back at dawn. They want to go again tonight.", "Morale -3; Stir 20",
			"", "", {}, 4,
			{
				{ "Go there and measure it", "Study the place and see what the lamp really is, and what it costs.",
					"Peak Studied >= 1", "Study {Place}, {Dir}, and find out what the lamp is", "",
					"Points Remnant 10; Mark Landmark; Morale 3; Compass Remnant 1; Part",
					"It takes its power from whoever has a hand on it. {Name}'s friends have been running that lamp for weeks, and they are very thin. You have told the camp." },
				{ "Ask it, the way they say", "Put your hand on it. You learn more that way, and it wakes up.",
					"Peak Used >= 1", "Put your hand on the lamp at {Place}, {Dir}", "",
					"Stir 50; Points Remnant 16; Mark Danger; Morale -3; Compass Remnant 1; Part",
					"It was warm. Then every slab in the place lit up.", 0, "", "", "", "",
					{ 1, "Touch", "Bright lamp", Look::Device, 18.f, "", .9f } },
				{ "Sit down and sleep first", "2 pieces of medicine. Nobody has let them sleep for days. They may stay.",
					"", "", "MED_*=2", "Join; Morale 2; Compass Compassion 1",
					"{Name} slept for a day and a half, woke up, and was hungry and very embarrassed." },
				{ "Go away from here", "They ask the next one by the fire.",
					"", "", "", "Morale 1; Compass Isolation 1; Part",
					"\"It is all right,\" says {Name}. \"I will ask it about you.\"" },
			} }, Side::Touched, "If nobody answers, they talk to whoever will listen." },

		{ { "FQ_023", "Human Relay", Sort::Choice, From::Event, Voice::Subject, "", "",
			"", "", "",
			"\"Don't make me go near the slabs. All right? I'm {Name}. They've got us walking in front at {Place}. They hold the rifles, we go first, and if nothing happens to us they come in after. I ran. I left two people there. I ran.\"",
			48.f, 0.f,
			"The two at {Place} were sent in front again. Neither came out.", "Morale -4; Stir 25; Compass Compassion -1",
			"", "", {}, 3,
			{
				{ "We get them out of there", "Drive out whoever holds {Place}. The two are free then, and they know where to go.",
					"Level Garrison <= 0", "Drive the people out of {Place}, {Dir}", "",
					"Join; Arrive 2; Morale 6; Points Remnant 6; Compass Compassion 2",
					"The two are on their way to your camp. {Name} has gone out to meet them." },
				{ "Buy them free", "10 pieces of food or medicine. They take it, and look for others.",
					"", "", "FOD_*,MED_*=10", "Join; Arrive 2; Morale 2; Stir 15; Compass Compassion 1",
					"They took the food and didn't haggle. By evening the two were here. One of them hit {Name}, and then they all sat down." },
				{ "We cannot fight them", "{Name} goes on alone.",
					"", "", "", "Morale -4; Compass Compassion -2; Part",
					"\"No. All right. I'll ask at the next one.\"" },
			} }, Side::Touched, "If nobody helps, the two do not live long." },

		{ { "FQ_024", "Cut The Signal", Sort::Choice, From::Person, Voice::Camp, "", "Roster >= 3",
			"{Who}: \"Every night there is a voice on our receiver, and it reads out what we did that day.\"",
			"", "",
			"\"Every night at the same time there is a voice on our receiver, and it reads out what we did that day. It comes from {Place}, {Dir}. Last night it read out what I had for lunch.\"",
			36.f, 10.f,
			"The voice stopped in the middle of a sentence last night. They have set out.", "Heat 20; March",
			"", "", {}, 2,
			{
				{ "Cut it", "Put the post out of action. The capital hears less, and comes later.",
					"Level PostDown >= 1", "Cut the relay at {Place}, {Dir}", "",
					"Heat -20; Hush 72; Morale 3; Points Electronics 4; Compass Security 1",
					"There is nothing on the receiver tonight. Somebody turned it up as far as it goes, to be sure." },
				{ "Give it something to read", "Stay within 80 m of the post for a minute without being heard, and feed it nonsense.",
					"Peak Quiet:80 >= 60", "Get within 80 m of {Place}, {Dir}, and stay unheard for a minute", "",
					"Hush 96; Heat -8; Points Electronics 10; Compass Science 1",
					"Tonight the voice read out three hundred guards and a wall of iron. It asked for that line to be repeated." },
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
