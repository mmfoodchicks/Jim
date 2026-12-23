#pragma once

// Notes, logs and orders that other people left behind: the journal's pages
// of recovered writing (encyclopedia 18.10.3: "Recovered notes/fragments
// appear as readable pages"). Engine-free; tested by Tools/Tests/paper_rules.cpp.
//
// Canon: PROLOGUE_DESIGN.md 2.1 (dates) and 4.1 (people), GAME_OVERVIEW.md
// (Voss, the Concordat). Nothing here says who of the ship's people lives: the
// game leaves that open. The capital's place is never given away, the main
// story has a trail of its own for that (QRObscuraRules.h). Hints about rock,
// air and sites say what the game really does.
//
// The order of the rows may change; saves keep the Id.

namespace QRPaper
{
	enum class EPlace : unsigned char { Bridge, Core, Luggage, Galley, MedBay, Mast, Power, Armory, AnyWreck,
		Impact, Vents, Water, Ridge, Cave, Post, Remnant };

	struct FPaper
	{
		const char* Id;
		EPlace Place;
		const char* Title;
		const char* By;       // who wrote it, and when
		const char* Words;    // '|' = a new paragraph
	};

	inline constexpr FPaper Table[] = {
		// ── The ship ──
		{"PAPER_BRIDGE", EPlace::Bridge, "Bridge recorder, last eleven minutes", "Lt. Sahana Bhat, flight dynamics. 2 February 2057, 23:44",
			"\"Twenty-three forty-four. Four hundred and nine tracks. All small, all retrograde. None of them are in the ephemeris, I've gone back to the 2050 edition and they're not in that either. A stream like this should be gone in a few thousand years, so something's feeding it. I'll come back to that.\"|"
			"\"Twenty-three fifty. Four hundred and fourteen. All drifting. Drifting's fine. I'm sorry, I'll keep to the numbers.\"|"
			"\"Twenty-three fifty-three. Bay C reports all lids shut but one. I've sent somebody down to look for her.\"|"
			"\"Track four one seven. Range three hundred and fifty-two, closing at fourteen point one. No drift. Checking. No drift. Twenty-five seconds. Sound it. Sound it, sound the bloody thing!\""},
		{"PAPER_CORE", EPlace::Core, "Ring engineer's shift book", "Callum Docherty. January 2057",
			"3 Jan. Ring B up to speed. Seven years standing still and the main bearing ran sweet first go. Bought it a drink.|"
			"11 Jan. Pump two leaking, new seal. Pump one leaking by teatime. Used the last seal. Told stores.|"
			"19 Jan. Aft trunk losing power every night, 0200, forty minutes, regular. It's going to Rib B6. Chapped the hatch and asked. Man thanked me for my diligence and shut it.|"
			"28 Jan. Asked again. Got a letter back with a seal on it, there is no such load. Read the meter to them down the phone. They hung up.|"
			"2 Feb. Checked every cradle bolt in C myself, torque's in the back of the book. They're rated as lifeboats and they'll do it. Pump one leaking."},
		{"PAPER_LETTER", EPlace::Luggage, "A letter in a jacket", "Unsigned. Written on the ship",
			"They won't let us send anything till we're down, so you'll get this one and the next one together. Read this first. It'd take fifty minutes to reach you, did you know that? I worked it out on the back of a menu.|"
			"They woke us up in groups. It felt like one bad night's sleep and then I couldn't stand up. Two days I went about holding on to the wall. The doctor says I've lost eight per cent of my hip. I told her I'd got plenty.|"
			"I've seen Jupiter. It's in the window all the time, going round and round, and after a week you put your cup down on the sill and don't look.|"
			"I'll do the south side the way we said, beans first. And tell me what you called the dog. You said you'd tell me when I woke up."},
		{"PAPER_LINA", EPlace::Luggage, "List of things Capitao may do", "Lina Abreu, 9, sixteen on paper",
			"1. He may sit on my chest in the cradle, because the doctor did not see him.|"
			"2. He may not talk in the countdown.|"
			"3. He may be scared of the noise but NOT of the dark, we did that already.|"
			"4. If we get split up he has to stay where he is and I come and get him. Papai too.|"
			"5. On the ground he looks for water, because capybaras can smell it (I think). Then we boil it. Papai says ALWAYS.|"
			"6. He may have a potato if there is one over."},
		{"PAPER_GALLEY", EPlace::Galley, "Menu for the first day on the ground", "Benno Hauser, Galley Three",
			"Bread. Real bread, I have hidden eleven kilos of flour since Mars orbit and told everybody it is starch.|"
			"Soup. The agronomist must give me potatoes. He counts them at night, so I ask him nicely and I ask him in the daytime.|"
			"The last tin of peaches is for the children. Also one half peach for the sergeant. Not on a plate where people can see it, she does not want that.|"
			"For the wall of the new kitchen, in letters a hand high: WHAT WE DO NOT KNOW WE DO NOT EAT. One person takes one crumb, and then we wait until the next day. Six hundred mouths, one month, not one sick stomach. I am not starting now because somebody has found a berry."},
		{"PAPER_WARD", EPlace::MedBay, "Ward notes, Group C", "Dr. Ngozi Umeh. 30 January to 2 February 2057",
			"24 revived, 24 walking by day three. Nil to report, so nobody upstairs will read this.|"
			"613: file says 16. She is 9, look at her teeth. Dosed for 9. Have amended the file in ink.|"
			"614: three days behind the rest on balance, says it's fine, holds on to furniture. To Matos for assessment tomorrow. Bandage practice first, bleeds easily.|"
			"Unlisted passenger, Rib B6, female. Declines bloods, tablets, cradle. Then changed her mind about the bloods. There is no sedative in them, not now and not in years. Asked her what she did all that time. \"I read.\" Asked Claes about it. He asked me who else had seen the result."},
		{"PAPER_SONG", EPlace::Mast, "What the Song does", "Isak Forsgren, communications. Undated",
			"Sped up six hundred times it's a tune. I should stop playing it like that. At the right speed it's a list, one item every few minutes, and I don't know what the items are.|"
			"The long note is what I use. It's never early and it's never late. I ran seven years of it against our clock and there's a difference, so I went looking for the fault, and it's us. We're slow. We're slow by exactly what a ship's clock loses on three flybys. I did that sum four times.|"
			"So it's a better clock than ours, and ours is the best one anybody has built. What do you need that for? What are you waiting for, that it has to be right to the second?|"
			"Hauser's asked me to stop playing it at breakfast. He was humming it when he asked."},
		{"PAPER_NADIR", EPlace::Power, "Card on the cradle of the reactor", "Power section, standing instructions",
			"AFTER SEPARATION. 1. The core shuts itself down. Do not open the housing to see whether it has.|"
			"2. The capacitor banks hold their charge for months. Do not touch two terminals at once. Do not let anybody hold a tool across them for you.|"
			"3. To restore the ring bus: one coupler, two people, dry ground. Not in rain.|"
			"In marker underneath: IT IS NOT GOING TO BLOW UP. IT CAN'T. ASK SOMEBODY ELSE."},
		{"PAPER_MANIFEST", EPlace::Armory, "Manifest, second sheet", "Colonial Authority. Rib B6. Seal broken",
			"Items 1 to 14: withheld.|"
			"Item 15: cases, long, 6. For the advance party on the surface only. If the advance party does not answer: destroy.|"
			"Item 16: letter, sealed, 1. For Director G. Imrie, by hand.|"
			"Item 17: specialist, 1. N. Sayegh. Not to be listed, berthed or woken with the passengers.|"
			"In pencil: \"Nothing from the advance party since spring. I have asked twice whether the passengers may be told there is one. Reply: not at this time. O. C.\""},
		{"PAPER_SAYEGH", EPlace::AnyWreck, "A single page, folded small", "N. Sayegh",
			"Claes wants one word from me the day we land: machine, place, or person. He has three folders ready.|"
			"What I have is seventeen probes. The loud ones went first. The ones that mostly listened lasted for weeks. The last one had a stuck switch and never said a word, and it sat among those stones for eleven days, and then the switch came loose by itself.|"
			"I've tried it as an attack and I can't make the times fit. They fit if something was working down a list and got to them.|"
			"So we go in one at a time and we keep our mouths shut. I'll tell him Tuesday. He'll ask which folder."},
		{"PAPER_POTATO", EPlace::AnyWreck, "Seed book, first page", "Tomas Abreu, agronomist",
			"40 kg seed potato, Cerrado, 8 kinds. Check every one for soft spots before planting. Keep 10 kg back. Do not eat the 10 kg.|"
			"Wet ground there will be sour: lime. Dry ground will be salt: flush it, clean water, twice.|"
			"Leave a gap to anything that grows there already, 8 m or more. Its pollen will get into ours.|"
			"If a leaf comes up with glass in it, dig out the whole row and burn it, the same day. My father lost a field once by waiting for Sunday.|"
			"Lina has given them names. I have said she can keep one."},
		{"PAPER_ONODERA", EPlace::AnyWreck, "Field book 212", "Dr. Tomoko Onodera, geologist, 72",
			"Books 1 to 211 are in a cellar in Sendai. If my nephew has thrown them out I shall hear about it in fifty minutes.|"
			"From the lounge window, two evenings: flood basalt, old ice, a lot of iron. I count 31 craters. For that area I'd expect 300. Bhat says I should clean my glasses. I had cleaned my glasses.|"
			"Either the surface is very young or something fills them in. Young surfaces are hot and this one isn't.|"
			"First thing on the ground: one trench, 2 m, by hand. There is a form for it. I've filled in the form."},

		// ── Those who came first ──
		{"PAPER_PROBE_NINE", EPlace::Impact, "Data plate, Probe Nine", "Launched 2043. Found where it lies",
			"OUTBOUND MESSAGE, REPEATED 3 114 TIMES:|"
			"ARRIVED. INSTRUMENTS GOOD. SENDING ON ALL BANDS. PLEASE CONFIRM.|"
			"ARRIVED. INSTRUMENTS GOOD. SENDING ON ALL BANDS. PLEASE CONFIRM.|"
			"INCOMING, 1. SOURCE LOCAL. FORMAT UNKNOWN. 3 114 SHORT PULSES.|"
			"NO FURTHER ENTRIES."},
		{"PAPER_PROBE_PICTURE", EPlace::Impact, "Burnt film, Probe Eleven", "Launched 2044",
			"One picture is left on the drum. Slabs in a ring, each with a line of light in it. There is something in the middle, about the height of a tree.|"
			"The probe's own shadow is on the ground in the lower corner. There is a second shadow beside it, as tall as a person.|"
			"The next eleven frames are all of the sky, level and in focus. The dents say that the probe had come down on its side."},
		{"PAPER_PROBE_LAST", EPlace::Impact, "Memory block, Probe Seventeen", "Launched 2046. Switch stuck at LISTEN",
			"Day 1: nothing sent. Fault in transmit relay.|"
			"Day 4: ground at the probe two degrees warmer than ground at 20 m.|"
			"Day 9: light in nearest slab rises and falls once a second. Matches probe clock.|"
			"Day 11: relay freed itself. Sent: ARRIVED. Light at site: none. Record ends eleven seconds later."},

		// ── Out in the land ──
		{"PAPER_VENTS", EPlace::Vents, "Scratched on a plate", "Somebody who camped here",
			"DONT SLEEP ON THE WARM BIT. I KNOW ITS WARM|"
			"It hums and thats alright. When it stops humming RUN. You get about two breaths|"
			"We had two good nights here. 3rd night it had the tent the stove and a pair of boots. He was off being sick or it would of had him in them"},
		{"PAPER_WATER", EPlace::Water, "Page from a water book", "A camp that moved on",
			"Pool by the ice. Clear, cold, no taste. 4 drank. 3 ill by night, 1 not. Not safe.|"
			"Pool with skin on it. Smells of coins. Boiled 1 hour, 2 drank, both well. Safe if boiled.|"
			"Pool by the ice again, boiled. 4 drank, all well. Entry above still stands for raw.|"
			"Red cups along the brine: not tested. H. picked one and her hand swelled.|"
			"Fog days: do not send one person. There is something in the shallows. You hear it splash until it has seen you."},
		{"PAPER_RIDGE", EPlace::Ridge, "Tag on a drill rod", "Bore Eight, drill crew. Day 5 after the crash",
			"BORE EIGHT. HOLE 1. DAY 5.|"
			"9 m razorstone, 2 bits gone. 14 m magnet grain, compass useless. 22 m broke through. No return, no water. Void.|"
			"Dropped a rod down it, 3 m, steel. Heard it ring on the bottom. Ringing went on a good minute, then stopped all at once, like when you put your hand on it.|"
			"Pulled out and plugged. DO NOT REOPEN. Ask any of the four of us, we'll tell you the same."},

		// ── Caves: the survey crew ──
		{"PAPER_CAVE_ROOF", EPlace::Cave, "Survey crew, card 1: the roof", "Left at the mouth for the next shift",
			"FOR NEXT SHIFT. Roof makes a noise before it comes down. Creaking: you've got about half your time left. Small stones falling: drop the pick, walk out, don't go back for the pick.|"
			"Left alone overnight it settles.|"
			"Frame = 2 logs + rope. Post holes are already cut. Two frames in the big room, three in the deep one. With all of them up we've dug a full day and had no trouble."},
		{"PAPER_CAVE_AIR", EPlace::Cave, "Survey crew, card 2: the air", "In another hand",
			"Last little room in the deep ones: bad air!! You can't smell it. You feel great, that's how you know.|"
			"Our cook went in for the kit bag and came out singing hymns. Took two of us to sit on him. He doesn't remember it and he's asked us to stop telling people.|"
			"Kit bag's still in there, it's a good one. If you go, hold your breath the whole way in and the whole way out, and have a mate at the door."},
		{"PAPER_CAVE_FLOOR", EPlace::Cave, "Survey crew, card 3: the floor", "Pencil, very shaky",
			"count the boulders in the end room before you sit down in there|"
			"there were six yesterday and theres five"},
		{"PAPER_CAVE_LAST", EPlace::Cave, "Survey crew, last card", "Signed by three of five",
			"To whoever comes to see where we've got to. The vein is good, best we've had. The quota was thirty kilos a head a week and we were making it, in here, on our own timbers.|"
			"Now it's sixty. We sent back to ask if that was a mistake.|"
			"We've left the picks, they're the capital's. We've taken the food because we dug for it. Three of us are going east to look for somebody else's fire. The other two have gone home, they've got people there. Don't take it out on them, they didn't sign."},

		// ── The Concordat ──
		{"PAPER_ORDER_RING", EPlace::Post, "Standing order 4: the ring", "Director G. Imrie, for all posts",
			"4.1 Posts are established to observe outward. Commanders whose people are found observing inward will please explain it to me in writing.|"
			"4.2 There is no relief force. I would rather say so here than have somebody discover it. Every post we lose shortens the distance we can see, and reach. A post which finds itself in difficulty should withdraw in good time and take its papers with it.|"
			"4.3 Travellers are to be turned back, and on the first occasion they are to be turned back civilly. I have had complaints about this, and from what I have seen they were justified."},
		{"PAPER_ORDER_SHIP", EPlace::Post, "Standing order 31: the Meridian", "Director G. Imrie. Written before the crash",
			"31.1 In the first days of February a ship will arrive, with some six hundred people aboard who believe they are the first here. They have been told so by the Authority, which has known otherwise for thirteen years.|"
			"31.2 We shall not correct them. All posts will keep radio silence from the first of the month.|"
			"31.3 There are children on the list. I mention it so that nobody has to come and tell me.|"
			"31.4 Should they settle at a distance from the sites they are to be left alone. Should they begin to dig, at any depth, I am to be woken."},
		{"PAPER_ORDER_TWO", EPlace::Post, "Standing order 33: amended", "Director G. Imrie. After the crash",
			"33.1 The ship has broken up, as you will all have seen. I am told that the pods could not be counted from the masts, and that we shall not have a proper figure.|"
			"33.2 No post will go out to them. I have been asked to reconsider this by eleven people since midnight. I have reconsidered it.|"
			"33.3 Food and medicine may be taken where they have more than they can carry away. They are not to be struck, and they are not to be fired on unless they fire first.|"
			"33.4 Anybody who feels unable to carry out 33.2 may be excused from the ring on application to me in person. My door has been open all night. Two have applied."},
		{"PAPER_GUARD", EPlace::Post, "Diary of a guard", "Post commander's second. Year six",
			"Mon. Rain. Paint's off the mast again. Changed the flag.|"
			"Tue. The new people have got a fire. Little yellow one, you can see it from the ladder.|"
			"Wed. They've got a dog!! Argued about what sort for an hour. I say shepherd.|"
			"Thu. Order from inside. Not to observe the settlement except for purposes of report.|"
			"Fri. Wrote report. One dog, shepherd."},
		{"PAPER_PUNISH", EPlace::Post, "Punishment book", "Ring of posts, year five",
			"Asleep on watch. Two days' bread.|"
			"Lost lamp. Works it off, 9 days.|"
			"Lost same lamp. 9 days.|"
			"Fired on animal at night, within hearing of site. Relieved. Sent in to the capital. Kit to be forwarded.|"
			"Asked where the above had gone. No entry required (Dir.). Kit returned to store."},
		{"PAPER_SPEECH", EPlace::Post, "Address on the sixth landing day", "Director G. Imrie. A copy for each post",
			"Friends, it is six years since we climbed out of a ship the size of a church hall, and I stood on a crate and promised you that within the year somebody would tell us what we had been sent to look at. I have a copy of that speech. It does not improve.|"
			"Nobody has told us. I wrote eleven times, and then I went and looked for myself, as some of you know, because you held the lamp.|"
			"It was built, and it was left running, and I believe the people who left it expected to come back for it. It keeps count of something. I cannot tell you of what. When it is handled it wakes, and most of you knew at least one of the twenty-three who were standing nearest.|"
			"So there will be a fence, and we shall be on the outside of it with everybody else. I know that it is dull work. There is soup."},

		// ── Remnant sites ──
		{"PAPER_SITE_WAKE", EPlace::Remnant, "Study sheet: what wakes it", "Concordat, second survey",
			"Response at centre stone, weakest to strongest: (1) walking in. (2) raised voices. (3) taking a reading. (4) current on the lines. (5) gunshot. (6) removing a piece. (7) breaking a piece.|"
			"Returns to rest when the site is empty. Allow two to three hours.|"
			"Readings taken while awake contain roughly three times as much. Survey asks for permission to take them. Refused. Survey asks again. Refused, G. I."},
		{"PAPER_SITE_COUNT", EPlace::Remnant, "Study sheet: the count", "Concordat, second survey. Unsigned",
			"Two sites, 31 km apart. Two observers, two matched watches. The light changes at both at the same instant, to within what we can measure.|"
			"Looked for a cable: 14 trenches, none. If the signal went by radio there would be a lag of a ten-thousandth of a second and we could have measured that. There isn't one.|"
			"First legible number: too long for this sheet, see back. At one a second it was started before there were people.|"
			"Director asks how much is left. Told him we can't say that it is going down. He asked us to look again. We have. Same answer."},
		{"PAPER_SITE_LOSS", EPlace::Remnant, "List of names", "Concordat, year two",
			"Twenty-three names in one careful hand, with ages. The youngest is nineteen.|"
			"Below them: \"Opened 0910. All well at 0940. Tremor or dropped tool, accounts differ, 0943.\"|"
			"The last line has been gone over several times with the pen: \"I had approved the opening.\""},
		{"PAPER_SITE_IMRIE", EPlace::Remnant, "A note without a name on it", "The hand of the standing orders",
			"Third of March again. Walked out alone, sat down at the usual stone, 0910 till dark.|"
			"It lights a little when I sit, and it goes no further than that. It has done the same every year. We might simply have sat down, that first year. It was raining, and I believe somebody said that we would all get wet.|"
			"Knees bad on the way back. Told the gate I had been inspecting the drains."},
	};
	inline constexpr int Count = int(sizeof(Table) / sizeof(Table[0]));

	constexpr bool IsWreck(EPlace P) { return P <= EPlace::AnyWreck; }

	// Papers are dealt round the places of their kind, the nearest to the start
	// first, so that every one lies somewhere as long as there is one such
	// place. Number: which of its kind the row is. -1: no such place here.
	constexpr int NumberOf(int Row)
	{
		int Number = 0;
		for (int I = 0; I < Row; ++I) Number += Table[I].Place == Table[Row].Place;
		return Number;
	}
	constexpr int DealtTo(int Row, int Places) { return Places > 0 ? NumberOf(Row) % Places : -1; }

	// A page is laid out when somebody comes near and taken in again when all
	// are gone, until it has been read.
	inline constexpr double LaidWithinCm = 14000.0, TakenInBeyondCm = 22000.0;

	// The journal's standing pages: what everybody on board knew, and what the
	// papers add up to. Shown when an entry of the journal has no text itself.
	struct FFact { const char* Id; const char* Section; const char* Title; const char* Words; };
	inline constexpr FFact Facts[] = {
		{"CDX_LORE_MERIDIAN", "Lore", "UCAV Meridian's Threshold",
			"A colony ship of the Mars class with a bigger tank bolted on. Launched on 14 November 2049 with 684 people: 600 colonists, 42 crew, 18 scientists and 24 of Colonial Security. Seven years to Jupiter, past Venus once and Earth twice.|"
			"Everybody slept in a cradle, and every cradle was rated as a lifeboat. The builders fought that rule. It came in after ships had been lost on the way to Mars.|"
			"She broke in two on 2 February 2057, five minutes before midnight. The back half let its cradles go over this country. The front half had no engines and came down some twenty kilometres from them."},
		{"CDX_LORE_SRA", "Lore", "Standard Readiness Assessment",
			"The crew called it the Rat Run: fourteen stations in the Well. Walking, sprinting, a jump, a climb, a duct, a range, an axe and a jammed door.|"
			"Seven years on your back take eight parts in a hundred out of the bone of your hips. The course was there to find out how much each person could still do, and Matos wrote it down."},
		{"CDX_LORE_SEMELE", "Lore", "Semele",
			"A moon that was not there in 2039 and was there in 2040, on an orbit about as far out as Callisto's. As heavy as the Earth, with air that people can breathe. It is warmer than it should be at this distance from the sun.|"
			"Seventeen probes were sent between 2041 and 2046 and next to nothing came back. One picture shows shapes on the ground that are too regular.|"
			"In 2044 a slow, repeating signal from it was found to have a structure. The Meridian was launched five years later."},
		{"CDX_EVENT_IMPACT_HOUR", "Lore", "Impact Hour",
			"2 February 2057, 23:55 ship time. A stone two and a half metres across met the ship at fourteen kilometres a second, just ahead of the bay where Group C lay strapped in.|"
			"It came out of a stream of debris that goes round Jupiter the wrong way and is on no chart. Such a stream should be gone in a few thousand years, and nobody has explained why this one is not.|"
			"What was left of the ship burned its last fuel to fall towards the ground rather than past it, and let every cradle go. They came down spread over this country, and not all of them have been opened."},
		{"CDX_PERSON_UMEH", "People", "Dr. Ngozi Umeh",
			"Chief medical officer. She closed your cradle herself and was going to be in the one behind you.|"
			"She taught you to dress a wound on your own arm, the evening before the crash, because you had bled on her floor."},
		{"CDX_PERSON_MATOS", "People", "SFC Ivelisse Matos",
			"Colonial Security. She ran the assessment from the gantry in the Well and gave you \"adequate\", which is said to be her highest mark.|"
			"\"Heads back. Chins down. Hands on the bar.\" That was her on the intercom, in the last half minute."},
		{"CDX_PERSON_LINA", "People", "Lina Abreu",
			"Nine, sixteen on paper. Cradle 613, next to yours, with a toy capybara called Capitao that was not on the list of permitted items.|"
			"Her father Tomas is an agronomist and brought forty kilos of his own seed potatoes."},
		// Opens with the first of the Director's own orders (IsFromDirector).
		{"CDX_PERSON_IMRIE", "People", "Director Graeme Imrie",
			"The Meridian was not the first ship. A small, fast one left in 2044, as soon as the signal was understood to be one, and arrived in 2051. No list of passengers was ever shown for it. Graeme Imrie led it. He leads what became of it, the Concordat, which is the largest camp on this moon and has a ring of armed posts round it.|"
			"He is about sixty-four and was an administrator in Scotland and then for the Colonial Authority. He knew the day the Meridian would come and ordered his posts to keep radio silence. After the crash he let survivors be robbed and forbade his people to hurt them.|"
			"He wants what lies under the ground here left alone by everybody. In his second year here a site woke while his people had it open, and twenty-three of them died."},
	};
	inline constexpr int FactCount = int(sizeof(Facts) / sizeof(Facts[0]));
	inline constexpr const char* DirectorPage = "CDX_PERSON_IMRIE";

	constexpr bool Mentions(const char* Text, const char* Word)
	{
		for (; *Text; ++Text)
		{
			const char* A = Text; const char* B = Word;
			while (*B && *A == *B) { ++A; ++B; }
			if (!*B) return true;
		}
		return false;
	}
	// One of the Director's own orders opens his page.
	constexpr bool IsFromDirector(int Row) { return Table[Row].Place == EPlace::Post && Mentions(Table[Row].By, "Imrie"); }

	constexpr bool SameId(const char* A, const char* B)
	{
		while (*A && *A == *B) { ++A; ++B; }
		return *A == *B;
	}
	constexpr int Find(const char* Id)
	{
		for (int I = 0; I < Count; ++I) if (SameId(Table[I].Id, Id)) return I;
		return -1;
	}
	constexpr int FindFact(const char* Id)
	{
		for (int I = 0; I < FactCount; ++I) if (SameId(Facts[I].Id, Id)) return I;
		return -1;
	}
}
