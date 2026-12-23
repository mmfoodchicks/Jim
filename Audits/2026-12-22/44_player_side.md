# 44 — The player's side of the last sweep (9.1 to 9.8)

23 December 2026. Sources for every point: `38_last_sweep.md`. Checked with the
offline compile check and the standalone tests. Nothing here has been built in
Unreal or played.

## What changed

**9.1 Difficulty.** Easy, Normal and Hard, chosen in the main menu before a new
game, stored in the save, and the host can change it in the pause menu. It changes four things: blows players take, the
size and spacing of raids, hunters that come to the camp, and how much lies at
the wrecks. Keys and story parts are always there.
`QRDifficultyRules.h`, test `difficulty_rules.cpp`.

**9.2 Lying flat.** Z lies down and gets up in 0.9 s. You crawl at 0.9 m/s, are
harder to see and hear, and a gun climbs about half as much. A press on run or
jump gets you up first. Under something low you stay down and the game says so.
`QRProneRules.h`, `QRCharacterMotion.cpp`.

**9.3 Down in co-op.** Somebody who falls while another player is up lies there
bleeding for 180 s. Any player can kneel beside them and get them up in 12 s, or
faster with a bandage, a suture kit or a blood bag, which is used up. They stand
up with a quarter of their health or a little more. They can also give up and
wake at the start. When nobody is up any more, one or two days pass, the camp
eats from its stores and spirits drop. Alone it is the same with the first fall:
no waiting, a day and a half gone (half a day without a camp).
`QRDownedRules.h`, `QRFallenMark`, `AQRGameMode::HandlePlayerDied` and below it.

**9.4 Keys and controller.** All keys can be changed on the settings page. A key
that was taken changes places with the old one. Texts on the screen name the key
the player has. A pad works in the game and in the menus, the left stick moves a
pointer. `QRKeyRules.h`, `QRKeys`, `UQRPadSubsystem`, `QRPadInput.cpp`.

**9.5 The Director's guard.** Imrie's anger rises when his posts fall, when the
colony meddles at the Remnant sites and when it learns three of the Remnant
studies. He warns once, says it a last time, and ten hours later his guard sets
out: four to nine people who never turn back. Two quiet days and he cools down.
`QRImrieRules.h` (renamed later), `QRDaysPass`.

**9.6 Dangerous country.** Steam vents hiss and then blast on a fixed clock, the
same for everybody. It is cold round the Ice Tunnels, the air at the bottom of a
Flooded Sinkhole is bad, and iron ground makes the map and a red dot wander.
`QRLandRules.h`, `UQRLandDangers`.

**9.7 Wrecks picked clean.** After two days other people take what lies open at
wrecks far from the colony: half is gone after 20 days, or 8 near a camp that
lives from salvage. Locked rooms, keys, reference parts and story items stay.
Never within 600 m of the colony or while a player is near.
`QRScavengedRules.h`.

**9.8 Spare magazines.** Four new items: Pistol, SMG, Carbine and Marksman
Magazine. Fill them from the item menu ("Fill", "Fill up", "Take the rounds
out"), five rounds every 1.25 s; a shot or a reload stops it and what is in stays
in. R puts in the best spare in 1.2 to 2 s and the old rounds go into the spare.
Loose rounds take 0.15 s each on top of the old time. The kind of round (rough,
good, match, subsonic) goes with the magazine. Shotgun, bolt rifles and bows are
loaded as before; creative and colonists don't use them. They lie in gun lockers,
the Free Scavengers sell two of them, the Armory Bench makes them (research
"Magazines", like the extended one). A full one weighs more.
`QRMagazineRules.h`, `QRWeaponMagazines.cpp`, `qr_append_magazines.py`.

**Three small findings of the last review.** A roof far away reports the strain it
has by now and not what it was when somebody left (`AQRCave::StrainOf`). The
rock's collision is cooked beside the game while you walk up to a cave. Deleting
a game deletes its eight autosaves too.

## Open

- The four magazines share the body of the extended magazine, and a vent is only
  its steam (`ART_NEEDED.md`).
- No motion for going down, being helped up or changing a magazine.
- A pad has no vibration.

## Check in the editor

1. Main menu: change the difficulty, start a survival game, save, load. The pause
   menu still says the same difficulty.
2. Z in the open, under a wreck, on a slope, in shallow water. Crawl under
   something and try to stand up there.
3. Two players: one falls. The other gets them up with nothing, then with a
   suture kit. Then let the time run out, then give up, then let both fall.
4. Settings: put Use on E. Lean moves to F and every prompt says E. Set it back.
5. Plug in a pad: walk, aim, open the pack, move an item, close it with B.
6. `L_World`: find a Thermal Vent Field, stand by, count the hiss (2.6 s) before
   the blast.
7. Survival, carbine: shoot it half empty with loose rounds only (slow), then
   with a filled spare (fast). Watch the counts in the pack: no round may appear
   or vanish. Do the same as a guest.
8. Put the only filled spare deep in the backpack with raiders near: the hands go
   into the pack first.
9. Drop a half-full magazine, save, load, pick it up: the count is still right.
