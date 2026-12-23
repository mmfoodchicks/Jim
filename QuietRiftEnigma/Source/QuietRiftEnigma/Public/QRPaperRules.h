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
		{"PAPER_BRIDGE", EPlace::Bridge, "Bridge recorder, last eleven minutes", "Lt. Priya Raman, flight dynamics. 2 February 2057, 23:44",
			"\"Twenty-three forty-four. We are in the stream. Four hundred and nine tracks, all small, all going the wrong way round. It is not in any table I was given. A stream like this ought to be swept clean in a few thousand years, unless something keeps feeding it.\"|"
			"\"Twenty-three fifty. Four hundred and fourteen. They all drift across the window. That is what you want. The one that does not drift is yours.\"|"
			"\"Twenty-three fifty-three. All cradles report closed but one. I have sent somebody to look for her.\"|"
			"\"Track four one seven. Three hundred and fifty-two kilometres. Fourteen point one. It is not drifting. It is not drifting. Twenty-five seconds.\"|"
			"\"For the record, the numbers were good.\""},
		{"PAPER_CORE", EPlace::Core, "Ring engineer's shift book", "Callum Hollis. January 2057",
			"3 Jan. Spun her up. Seven years asleep and the bearing sings like a kettle. Beautiful.|"
			"11 Jan. Pump two leaks. Fixed it. Pump one is jealous and leaks now too.|"
			"19 Jan. Somebody has drawn power off the aft trunk every night this week, two in the morning, forty minutes. Rib B6. I asked. The man at the hatch thanked me for my diligence, and that is all he did.|"
			"28 Jan. Asked again. Got a letter with a seal on it. It says the load does not exist. I have been told off by paper before, but never by paper that cannot read a meter.|"
			"2 Feb. If anybody finds this: the lifeboat rating on the ring is real. I did those bolts myself."},
		{"PAPER_LETTER", EPlace::Luggage, "A letter in a jacket", "Unsigned. Written on the ship",
			"I know this reaches you in about fifty minutes if they let me send it, and they say after arrival, so I am writing it now and sending it then.|"
			"They woke us in groups. You lie in a warm drawer for seven years and what you feel is one bad night. My legs were like string for two days. The doctor says eight in a hundred parts of my hip bones stayed behind somewhere past Earth.|"
			"There is a window. It is full of Jupiter. I had words ready for it and I did not use any of them.|"
			"I will plant what we said, along the south side. Send me the name for the dog. I still have not decided and he will want one."},
		{"PAPER_LINA", EPlace::Luggage, "List of things Capitao may do", "Lina Abreu, 9, sixteen on paper",
			"1. He may sit on my chest in the cradle, because the doctor did not see him.|"
			"2. He may not talk during the countdown.|"
			"3. He may be scared but only of the noise.|"
			"4. On the ground he looks for water, because capybaras can smell it. When he finds some we boil it first. Papai says ALWAYS.|"
			"5. If we get split up he waits where he is and I come and get him. Not the other way round.|"
			"6. This also goes for Papai."},
		{"PAPER_GALLEY", EPlace::Galley, "Menu for the first day on the ground", "Benno Hauser, Galley Three",
			"Bread, real, from the flour I have been lying about since Mars orbit.|"
			"Soup of whatever the agronomist lets me have. He counts his potatoes at night, I have seen him.|"
			"For the children: the last tin of peaches. For the sergeant: also peaches, and nobody is to say a word.|"
			"Rule for the new kitchen, to be painted on the wall in letters a hand high: NOBODY EATS WHAT NOBODY KNOWS. One person tastes, a crumb, and then we wait a day. I have cooked for six hundred people for a month and lost none, and I will not begin with berries."},
		{"PAPER_WARD", EPlace::MedBay, "Ward notes, Group C", "Dr. Adaeze Okafor. 30 January to 2 February 2057",
			"Twenty-four revived, twenty-four walking by the third day. I would like that noted, since nobody notes it when it works.|"
			"613 is nine years old, whatever her file says. I have put the dose down for nine and the file can argue with me.|"
			"614 is three days behind the others and pretending not to be. Sent to the sergeant for the assessment. It will help. It is hard to be afraid of your own legs with Reyes shouting at them.|"
			"One woman from the unlisted party has asked me for nothing at all: no tests, no tablets, no cradle. Seven years on this ship and her blood says she slept through none of it. I asked how. She said, \"I read.\""},
		{"PAPER_SONG", EPlace::Mast, "What the Song does", "Ezra Lindqvist, communications. Undated",
			"Everybody hears a hum. It is not a hum, it is a very slow list.|"
			"The long note comes every so many beats, and it is never early and never late. I ran seven years of it against our clock. Our clock is wrong. Not by much. By exactly as much as a clock on a ship ought to be wrong, falling round one planet after another to get here.|"
			"So either the moon has the best clock anybody ever built, or it is keeping time for somebody who needs it to be right to the second, a very long time from now.|"
			"I play it to people at breakfast. Hauser asks me to stop. He hums it while he cuts bread."},
		{"PAPER_NADIR", EPlace::Power, "Card on the cradle of the reactor", "Power section, standing instructions",
			"IF YOU ARE READING THIS IN THE DIRT: well done, you found the heavy bit.|"
			"The core has shut itself down. It did so before you finished falling. It is not going to explode. It never was. Please stop asking.|"
			"The capacitor banks beside it hold their charge for months. Do not touch both ends of anything.|"
			"A coupler, two people and a dry day will bring the ring bus back. One person and a wet day will bring a doctor."},
		{"PAPER_MANIFEST", EPlace::Armory, "Manifest, second sheet", "Colonial Authority. Rib B6. Seal broken",
			"Item 1 to 14: withheld.|"
			"Item 15: Cases, long, six. To be handed to the advance party on the surface and to nobody else. If the advance party does not answer, to be destroyed.|"
			"Item 16: Sealed letter, one, for Director H. Voss, in person.|"
			"Item 17: One specialist, N. Haddad. Not to be listed, berthed or woken with the others.|"
			"In pencil, in another hand: \"They have not answered since the spring. Nobody has told the passengers there was ever anybody there to answer.\" - D. K."},
		{"PAPER_HADDAD", EPlace::AnyWreck, "A single page, folded small", "N. Haddad",
			"I was asked to say, on arrival, whether it is a machine, a place or a person. They would like it to be one of the three, because there are departments for those.|"
			"Seventeen probes. All of them went quiet within sight of the same kind of stones. The ones that shouted went first. The ones that listened lasted longest. The last one did nothing at all, by accident, a stuck switch, and it sat there for eleven days.|"
			"I do not think they were destroyed. I think they were counted.|"
			"If I am right, we should go in quietly, and only one of us at a time, and we should be very careful about what we take."},
		{"PAPER_POTATO", EPlace::AnyWreck, "Seed book, first page", "Tomas Abreu, agronomist",
			"Forty kilos of seed potatoes from the Cerrado, eight kinds, and they let me bring every one.|"
			"The ground there will be sour in the wet places and salt in the dry ones. Lime for the first, clean water for the second, and do not plant beside whatever grows there already: it was here first and it has opinions, and they travel on the wind.|"
			"If a leaf comes up with glass in it, burn the row. Not the leaf. The row.|"
			"Lina asks if they are named. They are named."},
		{"PAPER_SATO", EPlace::AnyWreck, "Field book 212", "Dr. Hana Sato, geologist, 72",
			"I have filled two hundred and eleven of these on one planet and saved this one for a second.|"
			"From orbit: basalt, old ice, a great deal of iron. Craters, but too few of them. A surface this quiet should have been hit ten times more often than it was.|"
			"There are two answers. The ground is young, or somebody keeps it tidy.|"
			"I would like to dig one hole. I am told there is a form."},

		// ── Those who came first ──
		{"PAPER_PROBE_NINE", EPlace::Impact, "Data plate, Probe Nine", "Launched 2043. Found where it lies",
			"OUTBOUND MESSAGE, REPEATED 3 114 TIMES:|"
			"ARRIVED. INSTRUMENTS GOOD. SENDING ON ALL BANDS. PLEASE CONFIRM.|"
			"ARRIVED. INSTRUMENTS GOOD. SENDING ON ALL BANDS. PLEASE CONFIRM.|"
			"INCOMING, ONE LINE, NOT FROM EARTH, NOT WORDS: THREE THOUSAND ONE HUNDRED AND FOURTEEN SHORT PULSES, THEN NOTHING."},
		{"PAPER_PROBE_PICTURE", EPlace::Impact, "Burnt film, Probe Eleven", "Launched 2044",
			"One picture is left on the drum. Slabs in a ring, each with a thread of light in it, and in the middle something that is not a tree.|"
			"The lower corner has the shadow of the probe on the ground. There is a second shadow beside it, about as tall as a person.|"
			"The next eleven frames are of the sky, very sharp, as if something had picked the camera up to see what it was looking at."},
		{"PAPER_PROBE_LAST", EPlace::Impact, "Memory block, Probe Seventeen", "Launched 2046. Switch stuck at LISTEN",
			"Day 1: nothing sent. Fault in transmit relay.|"
			"Day 4: ground temperature round the probe two degrees above the ground elsewhere.|"
			"Day 9: the light in the nearest slab now rises and falls in time with the probe's own clock.|"
			"Day 11: relay freed itself. First message sent: ARRIVED. All light at the site went out. Eleven seconds later so did the probe."},

		// ── Out in the land ──
		{"PAPER_VENTS", EPlace::Vents, "Scratched on a plate", "Somebody who camped here",
			"WARM GROUND IS NOT A GIFT.|"
			"It hums, then it stops humming. When it stops you have about as long as it takes to read this.|"
			"Slept here two nights, best sleep since the crash. Third night it took the tent, the stove and Marek's boots. Marek was in his socks, over there, being sick, which is why there is still a Marek."},
		{"PAPER_WATER", EPlace::Water, "Page from a water book", "A camp that moved on",
			"Pool by the ice: clear, cold, tastes of nothing. Four of us drank. Three were ill by night.|"
			"Pool with the skin on it: smells of pennies. Boiled it an hour. Fine. Boiled is fine. It was always going to be boiled is fine.|"
			"Red cups along the brine: pretty. Leave them.|"
			"What follows you down here in the fog does not splash. If the splashing stops, go up."},
		{"PAPER_RIDGE", EPlace::Ridge, "Tag on a drill rod", "Bore Eight, drill crew. Day 5 after the crash",
			"The bore came down pointing at the ground, so we did what it was built for.|"
			"9 m: razorstone, took the teeth off two bits. 14 m: magnet grain, the compass gave up. 22 m: hollow.|"
			"Not a cave. The rod went through a floor. We could hear it ring down there for a long time and then we heard it being put down.|"
			"Pulled out. Plugged it. Not talking about it at supper."},

		// ── Caves: the survey crew ──
		{"PAPER_CAVE_ROOF", EPlace::Cave, "Survey crew, card 1: the roof", "Left at the mouth for the next shift",
			"The rock in here talks before it does anything. A creak means you are halfway. Small stones means you are done: put the pick down and walk out.|"
			"It gets over it if you leave it be. Give it a night.|"
			"Two logs and a rope make a frame. The holes for the posts are cut already. The big room wants two of them, the deep one three. Do that and you can swing all day."},
		{"PAPER_CAVE_AIR", EPlace::Cave, "Survey crew, card 2: the air", "In another hand",
			"If the cave is a deep one, its last little room has bad air. Nothing to smell. You get cheerful, then stupid.|"
			"Ferreira went in for the kit we left and came out singing, and he does not sing. We went back for the kit with one breath each.|"
			"Whatever is still in there can stay in there. It is good kit. Hold your breath."},
		{"PAPER_CAVE_FLOOR", EPlace::Cave, "Survey crew, card 3: the floor", "Pencil, very shaky",
			"Count the boulders in the end room before you sit on one.|"
			"There were six yesterday."},
		{"PAPER_CAVE_LAST", EPlace::Cave, "Survey crew, last card", "Signed by three of five",
			"Best vein we have seen anywhere. We came for the ore the capital asks for, thirty kilos a head a week, and we could have done it here without digging any deeper.|"
			"Then they made it sixty.|"
			"We are not going back. We are going to walk until there is a fire with people round it who do not count us. If you are one of theirs and you found this: there is room."},

		// ── The Concordat ──
		{"PAPER_ORDER_RING", EPlace::Post, "Standing order 4: the ring", "Director H. Voss, for all posts",
			"Posts look outward. Nobody posted to the ring has business looking the other way, and nobody who does will be posted there twice.|"
			"A post is a hand of this settlement. Cut off one and it reaches less far. Commanders will therefore not count on relief; they will count on not needing it.|"
			"Travellers are to be turned round politely the first time."},
		{"PAPER_ORDER_SHIP", EPlace::Post, "Standing order 31: the Meridian", "Director H. Voss. Written before the crash",
			"In the first days of February a ship will arrive. It carries six hundred people who have been told that they are the first.|"
			"They are not to learn otherwise from us. Radio silence in the ring from the first of the month.|"
			"They will be tired and frightened and there will be children. None of this is their doing. It does not change what is under the ground, or what happened to the last people who made a noise above it.|"
			"If they settle far from the sites, leave them be. If they start to dig, tell me."},
		{"PAPER_ORDER_TWO", EPlace::Post, "Standing order 33: amended", "Director H. Voss. After the crash",
			"The ship has broken up. I have watched the pods come down all night and so have you, so I will not pretend that anybody slept.|"
			"No post is to go out to them. I know what I am asking.|"
			"They will find each other. People do. Then they will begin to want things, and the nearest things to want are ours. Food and medicine may be taken from them where they have more than they can carry. Their people may not be touched unless they shoot.|"
			"Whoever cannot follow this order may come and tell me so to my face. Nobody will be punished for that. Two have already."},
		{"PAPER_GUARD", EPlace::Post, "Diary of a guard", "Post commander's second. Year six",
			"Rain that eats the paint again. Changed the flag.|"
			"The new ones have a fire now. You can see it from the mast at night, a little yellow one. Tavi says they have a dog. We argued about the dog for an hour.|"
			"Order came to stop looking at it.|"
			"Looked at it."},
		{"PAPER_PUNISH", EPlace::Post, "Punishment book", "Ring of posts, year five",
			"Asleep on watch: two days' bread. Lost a lamp: work it off. Fired at an animal at night within hearing of a site: relieved, sent inside, not seen since at any post.|"
			"Asked what is inside: nothing entered. Somebody has ruled a line through the whole row and written \"do not enter these\"."},
		{"PAPER_SPEECH", EPlace::Post, "Address on the sixth landing day", "Director H. Voss. A copy for each post",
			"Six years ago we got out of a ship the size of a barn, and I promised you we would be told what we were looking at within a year.|"
			"I have since been told nothing, by anybody, for five. So I have looked for myself.|"
			"It is not a weapon. It is not a city. It is something that was left running by people who meant to come back, and it is counting. I do not know to what. I know that it stops being patient when it is handled, and I know what twenty-three of us look like when it stops being patient.|"
			"We are not guarding it from the world. We are guarding the world from the next clever man with a spade."},

		// ── Remnant sites ──
		{"PAPER_SITE_WAKE", EPlace::Remnant, "Study sheet: what wakes it", "Concordat, second survey",
			"In order, least to most: walking to the middle. Talking loudly. Reading from it. Current on the lines. A shot. Taking a piece away. Breaking a piece.|"
			"It goes back down by itself when everybody leaves. So leave. Come back after a meal.|"
			"Awake, it tells you more. That is the trap in it: the best hour for reading is the hour before you have to run."},
		{"PAPER_SITE_COUNT", EPlace::Remnant, "Study sheet: the count", "Concordat, second survey. Unsigned",
			"Two sites, a long day's walk apart, two people, two good watches. The light in the slabs moves at the same moment at both.|"
			"There is no cable. We have dug. There is no delay either, and there ought to be one, light itself would need time for it.|"
			"The first number we can make out is so large that at one a second it must have started before there was anybody to count for.|"
			"The Director asked how much is left. I said it does not look like that kind of count. He asked again."},
		{"PAPER_SITE_LOSS", EPlace::Remnant, "List of names", "Concordat, year two",
			"Twenty-three names, in one hand, neatly. Ages beside them. The youngest is nineteen.|"
			"Under it: \"We had it open and it was going well. Somebody dropped a wrench.\""},
		{"PAPER_SITE_VOSS", EPlace::Remnant, "A note without a name on it", "The hand of the standing orders",
			"I come here alone on the day of the list and I do not write reports about it.|"
			"It has got used to me. The light comes up a little when I sit down, and no further. If I had been told in the first year that it only wanted us to sit down, there would be no list.|"
			"I cannot order six hundred people to sit down. I can only keep them away, and be hated for it, and that I can do."},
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
			"Everybody slept in a cradle, and every cradle was a lifeboat. That rating was forced on the ship's builders after ships had been lost on the way to Mars. It is why there is anybody here to read this.|"
			"She broke in two on 2 February 2057, five minutes before midnight. The back half let its cradles go over this country. The front half had no engines and came down some twenty kilometres from them."},
		{"CDX_LORE_SRA", "Lore", "Standard Readiness Assessment",
			"The crew called it the Rat Run: fourteen stations in the Well, none of them hard, all of them mandatory. Walk, run, jump, crouch, carry, aim, dress a wound.|"
			"Seven years on your back take eight parts in a hundred out of the bone of your hips. The point of the course was to find out what was left before somebody had to rely on it."},
		{"CDX_LORE_THARSIS", "Lore", "Tharsis IV",
			"A moon that was not there in 2039 and was there in 2040, on an orbit about as far out as Callisto's. As heavy as the Earth, with air that people can breathe. Nothing about it fits the place it is in.|"
			"Seventeen probes were sent between 2041 and 2046 and next to nothing came back. One picture shows shapes on the ground that are too regular.|"
			"In 2044 a slow signal from it, repeating, was found to have a structure. Four years of argument later the Meridian was on her way."},
		{"CDX_EVENT_IMPACT_HOUR", "Lore", "Impact Hour",
			"2 February 2057, 23:55 ship time. A stone two and a half metres across met the ship at fourteen kilometres a second, just ahead of the bay where Group C lay strapped in.|"
			"It came out of a stream of debris that goes round Jupiter the wrong way and is on no chart. Such a stream should be gone in a few thousand years. Something keeps it supplied.|"
			"What was left of the ship burned its last fuel to fall towards the ground rather than past it, and let every cradle go. People wake up in them all over this country, or do not."},
		{"CDX_PERSON_OKAFOR", "People", "Dr. Adaeze Okafor",
			"Chief medical officer. She closed your cradle herself and said that there would be a whole new sky in the window the next time you opened your eyes.|"
			"What you know about dressing a wound you know from her: pressure first, then the bandage, then sit down before you fall down."},
		{"CDX_PERSON_REYES", "People", "SFC Marisol Reyes",
			"Colonial Security, and the voice on the gantry above the assessment. Never raises it. Believes that people who are too busy to be afraid do quite well.|"
			"\"Heads back. Chins down. Hands on the bar.\" That was the last order anybody was given on board."},
		{"CDX_PERSON_LINA", "People", "Lina Abreu",
			"Nine, sixteen on paper. Cradle 613, next to yours, with a toy capybara called Capitao that was not on the list of permitted items.|"
			"Her father Tomas grew things for a living and brought his own potatoes to another world."},
		// Opens with the first of the Director's own orders (IsFromVoss).
		{"CDX_PERSON_VOSS", "People", "Director Harlan Voss",
			"The Meridian was not the first ship. A small, fast one left in 2044, as soon as the signal was understood to be one, and arrived in 2051. No list of passengers was ever shown for it. Harlan Voss led it, and he leads what became of it: the Concordat, the largest camp on this moon, with a ring of armed posts round it.|"
			"His orders are short and he explains them, which makes them worse. He knew the day the Meridian would come and told his posts to keep quiet. He let people be robbed and forbade that they be hurt. He believes that what lies under the ground here must be left alone, by everybody, for good, and he has a list of names to show why.|"
			"He is not wrong about all of it."},
	};
	inline constexpr int FactCount = int(sizeof(Facts) / sizeof(Facts[0]));
	inline constexpr const char* VossPage = "CDX_PERSON_VOSS";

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
	constexpr bool IsFromVoss(int Row) { return Table[Row].Place == EPlace::Post && Mentions(Table[Row].By, "Voss"); }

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
