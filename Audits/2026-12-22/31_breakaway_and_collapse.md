# People who break away, and the end of a colony

Backlog 4.5 and the "Colony Collapse" outcome of the Master GDD. Nothing here
has been built or played yet; it passes the offline check and its own tests.

## 1. What the review of the Remnant sites found

All four findings were real. All four are fixed.

- **A raid party gone after a load.** The site forgot that somebody was on
  the way to take it. It is remembered now, unless they already hold the site.
- **Shut in the Sealed Cell after a load.** Whoever stood inside with the slab
  down could not get out. There is now a way to push the slab up from inside,
  with or without power.
- **The relay prompt hid behind Study.** The study prompt now also says what a
  relay needs, and crouching offers the relay first.
- **Quieted counted once for every stabilizer.** It now counts once per site.

## 2. What a player notices

**People who go together.** When three or more people have the same grievance
and their mood is at the bottom, they talk about leaving together (a line on
screen after a day). A day later they say so: who, over what, and on which
evening, at least three full days away. A last word comes the evening before.
Then they walk out side by side, each with a day of food.

- It can be stopped until the last evening: put the matter right, lift the
  mood, or ask them one by one to stay (F, once a day each). When fewer than
  three still want to go, everybody unpacks. The words on screen, what they
  answer when you ask them, and the new journal page all name the remedy.
- At most half of the camp goes, never more than six, and three always stay.
  A camp of five or fewer never breaks up this way.
- Nobody packs alone while others talk about going together.
- **Raids count.** Whoever runs from three raids holds that against the camp
  ("I run from every raid, and there is always another one"). A raid beaten
  without a loss, a raid sat out in a safe room or fought, and three quiet
  days each take one back.

**Their camp.** A day later there is smoke 0.9 to 1.8 km away and a mark on
everybody's map: "Mara's camp in the north". The face at the gate is one that
used to live with you.

- Nobody asked them to stay: they are bitter and may raid you with one or two
  people, at most every three days. Two of them asked: the gate is open. A
  grudge fades by itself within weeks.
- They trade, go hungry, grow and can die out like any other camp.
- When what drove them out has been right at home for two days, and they have
  been gone for four, they walk up to your camp and ask to come back, with
  their names, looks and skills. Sent away, they go back and ask again after
  eight days.
- Killing the one at the gate hurts the mood at home: everybody knew them.

**The end of a colony.** When nobody has lived in the camp for a day, the
colony is over. The journal gets a page, "What remains": how long it lasted,
who died, who left, which camps they made, what still stands, how much food is
left, what was learned. The game goes on. After three days somebody comes to
the empty camp: your own old people first, else two or three strangers. Take
them in, or say nothing for twelve hours and they move in by themselves. The
page then gets a last line: who lit the fire again. A new end writes a new
page.

## 3. Decisions

- The design documents ask for deserters, splinter camps, a "Colony Collapse"
  outcome and settlements that can be reclaimed. They give no numbers. **Every
  number is ours** and stands in `QRLegacyRules.h` and `QRMoraleRules.h`.
- A splinter camp is not a new kind of camp. It keeps house and trades as the
  Free Scavengers do, with its own name, memory and rules for raiding. So the
  trade shelves and prices of the scavengers apply.
- The story does not count these camps, so no chapter moves on or back when
  one appears. A visit there is a place in the journal like any other.
- The end of a colony is not one of the story's four endings. It is recorded
  as its own outcome and goes back to the story's when people live there again.
- In creative mode none of this happens.
- One jump of the clock (sleeping) counts for two hours at most towards the
  end of a colony.
- Old saves start with nobody packing and no camp of our own. Save version 16
  is still open, so the new fields went into it.

Where it is: rules `Private/QRLegacyRules.h`, game side
`Public/QRLegacyDirector.h` and `Private/QRLegacyDirector.cpp` (host only, made
on first use), the walk back to the camp `QRNeighbourDirector.cpp`, the single
leavers `QRMorale.cpp`, the camp itself `QRFactionCamp.cpp`, the journal pages
`QRCodexWidget.cpp`. Tests: `Tools/Tests/legacy_rules.cpp` runs 4000 random
colonies and 4000 random lives, `morale_rules.cpp` the raids. The part inside
the engine (finding ground, walking out, the gate, the pages) has no test.

## 4. Stand-ins

| What | Size | What stands in today |
|---|---|---|
| Camp of a handful of people: lean-tos, a fire, a rope with washing | about 10 m across | the forward post of the other camps, 16 m |
| A drawing for the page "What remains": an empty camp | journal page | text only |
| Smoke over a camp, seen from far away | 30 m high | a line of text and the map mark |

## 5. Open

- The settlement screen does not show the matter yet; the lines for it are
  handed to the owner of that screen. The journal page has everything.
- The greeting at the gate of such a camp needs two small changes in the
  parley panel, handed over as well. Until then they speak like scavengers.
- Raiders from such a camp have strangers' faces.
- A player cannot invite them home at their gate. They come by themselves, and
  say at the gate what they would have to see.
- When there is no flat ground within 1.8 km, nobody learns where they went,
  and they do not come back.

## 6. Play test

`qr.Breakaway` in the console, host only, survival world. Without a word it
says what goes on. Use a camp of at least six people.

1. `qr.Breakaway talk`: after a few seconds a line names three or more people,
   the matter and the evening. The same stands top left and in the journal
   (K, Story, "People who break away").
2. Ask one of them to stay (F). Ask again: only once a day each.
3. Do so until fewer than three want to go: everybody unpacks.
4. `talk` again, then `qr.Breakaway go`: they walk out the same way, together.
   At least three people stay.
5. `qr.Breakaway camp`: smoke is reported, the map has the mark. Go there: a
   known face stands at the gate, the camp has their name.
6. Save, load: the camp stands where it stood, with the same people.
7. `qr.Breakaway home`, with beds, food and a fair mood at home: after four
   game hours they walk up. Take them in: same names, same skills.
8. Repeat and send them away: they go back to their camp.
9. `qr.Breakaway end`: everybody leaves. After a few seconds the colony is
   over and the journal has "What remains". Check it against what stands.
10. `qr.Breakaway come`: after four game hours somebody arrives. Say nothing
    for twelve hours: they move in, and the page gets its last line.
11. Three real raids with people running each time: the third time they name
    the raids when asked what is wrong.
12. A guest sees the same lines, the same journal pages and the same camp.
