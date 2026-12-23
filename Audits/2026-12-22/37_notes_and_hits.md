# 37. Notes to find, and where a hit came from

23 December 2026. Rules tested (`Tools/Tests/paper_rules.cpp`, `hit_side.cpp`), type-checked
offline. Not built in Unreal, not played.

## Notes

The encyclopedia (18.10.3) wants recovered notes to appear as readable pages. There were
none: the journal had seven pages about the ship and its people with a title and no text,
and Director Voss, who leads the largest camp on the moon, was a comment in a header.

- **32 notes, logs and orders** (`QRPaperRules.h`): 12 in the wrecks of the ship, 3 from the
  old probes, 3 out in the land, 4 from a survey crew in the caves, 6 at the posts of the
  Concordat (four are standing orders of Voss), 4 at Remnant sites. The hints in them are true
  of the game: what holds a cave's roof, which water needs boiling, what wakes a site.
- **F reads one.** The journal opens on its page, unless another screen is open or somebody
  hit you in the last eight seconds; then K opens it there. Everybody in the game gets it, it is
  saved with the host's journal, and it is gone from the ground.
- The new section is called Recovered notes. Each page says who wrote it, where it lay and
  on what day, and how many of the 32 are found. Search looks through the texts.
- **The seven empty pages have their text**, and the first standing order opens a page about Voss.
- Places are dealt out by the world: the same note lies at the same place after every load
  (`UQRPaperDirector`), 1.5 to 45 m from the middle, never in water. They are laid out
  when a player comes within 140 m.
- Nothing says who of the crew lives, where the capital is, or anything about the Final Clan.

Fixed on the way: after studying a plant, K opened the journal on the animals and not on the plant.

## Where a hit came from

A red arc round the middle of the screen, on the side of whoever hit you. It turns with the
view, is thicker for a heavier blow, holds for 0.7 s and fades within 1.1 s. Six at most; blows
from the same side share one. A blow a shield takes shows too. Falls, hunger, cold and poison
have no side and show none. For the host and for guests.

## Check in the editor

1. Console `QRPapers`: a list of all 32 with their place; "no place" should not appear in a
   new world. `QRPapers 0` to `QRPapers 31` puts you beside one. Is it on the ground, easy to see
   and to aim at?
2. Read one as host and one as guest: both journals have both, the reader's opens by itself.
3. Save, load: read ones stay away, the pages are there.
4. Let a raider shoot you from behind, left and right; turn while the arc is up.

## Open

The sheet itself is the Intel Fragment's model (ART_NEEDED.md). No rustle of paper.
