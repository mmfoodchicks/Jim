# 19. Saving: review of 22 December

One Fable reviewer read the capture and apply paths, the v15 to v16 step and the backup
handling: eight findings, all real, all fixed (commit `84e12739`; the pack load came with
the mount work). Co-op and autosave timing are in report 29. Type-checked, not played.

| # | What went wrong | Now |
|---|---|---|
| 1 | The world clock was a 32-bit number. After about 109 days each frame's step was too small to count: the sun stood still for good, and the save carried it on | The clock is a double, also in the save |
| 2 | A file cut short (power cut, full disk) loaded as half a world, and the next autosave wrote that over the good backup | The last field of the file is a marker. Without it the `_bak` file is loaded instead |
| 3 | Things lying on a built floor came back under the house | They come back exactly where they lay |
| 4 | Weapon racks from older saves were empty | They keep two kits |
| 5 | Quitting on the death screen filled hunger and thirst to 80 % and kept wounds and low oxygen | The file holds what waking up would have given you |
| 6 | A pack animal's load lost wear, water, loaded rounds and fitted parts | Loads are kept like any other pack |
| 7 | Colonists were healed by every load | Health and wounds are saved |
| 8 | `QR_Load` in a running game counted the saved pack as freshly picked up, and gave guests a second starter kit | Neither |

**Still true:** a camp leader who died stays dead after `QR_Load` into an earlier save in
the same session. Only the console command can do that.

**Rules that came out of it** (also in CLAUDE.md): one capture and one apply for each
system, the end marker stays the last field, new fields of this batch go into the same
v15 to v16 step.

**To look at in the editor:** set the clock past day 110 (`QRAdvanceTime 2700`), wait a
minute, the sun moves. Cut the end off a copy of a save file: Continue loads the backup and
says so in the log. Drop something on a cabin floor, save, Continue. Quit on the death
screen, Continue.
