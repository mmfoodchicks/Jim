# Art still needed (running list, started 22 December 2026)

Code comes first (user, 2026-12-22). This is where missing art is written down
until we come back to it. Every line has a working stand-in, so nothing here
stops the game from running. Add a line whenever code ships with a stand-in.

## Models: started, parked

| What | State | Where it plugs in |
|---|---|---|
| First-person gloves and sleeves | About 80 % done: sculpted glove and sleeve, leather and canvas textures, 14 grips tested on the real weapons. Left: five hand shapes, export, the C++ that places them. All files in `QuietRiftEnigma/Tools/BlenderScripts/wip_fp_hands/` | New mesh folder `fp_hands`, bucket `FPHands` |
| ATLAS terminal | Body modelled, textures unfinished | `qr_build_atlas_terminal.py` (parked) |

## Models: fixes

| What | Problem |
|---|---|
| Carbine and SMG iron sights | The rear sight is a solid block and sits 2 cm lower than the front post. Needs a ring to look through, both at the same height |
| Pump shotgun | Stock is 13 cm tall where the hand goes; needs a slim wrist of about 4.5 cm |
| Rifle scopes | Rear lens shows white speckle |
| Shortbow | Gap between the limbs and the grip |

## Models: missing (a stand-in shows today)

| What | Size | Stand-in today |
|---|---|---|
| `SM_PWR_FUEL_GEN` generator | 1.4 x 0.9 x 1.1 m, flue to 1.6 | existing station mesh |
| `SM_PWR_SOLAR_ARRAY` | 2.4 x 1.6 x 1.8 m, 30° tilt | existing mesh |
| `SM_PWR_WIND_SPIRE` | 1.2 x 1.2 x 6 m, turning rotor in the top 2 m | existing mesh |
| `SM_PWR_BATTERY_BANK` | 1.2 x 0.6 x 1 m | existing mesh |
| Gun nest: sandbags round a mounted rifle | 2.8 x 2.9 x 1 m | Vanguard barricades stretched, a pillar, the DMR at 1.9 m |
| Sentry turret, whole and wrecked | 0.9 x 0.9 x 1.6 m | floor plate, pillar, crate, the DMR at 1.5 m, a wall camera; a wreck looks like a whole one |
| Muzzle flash and tracer of mounted guns | small | nothing |
| `SM_PWR_RELAY` | 0.3 x 0.3 x 3.5 m pole | existing mesh |
| `SM_PWR_FLOODLIGHT_POST` | 0.4 x 0.4 x 3.4 m | existing mesh |
| `SM_PWR_HEATER` | 0.8 x 0.4 x 0.7 m | existing mesh |
| Potato plant and young crops | bed rows, three growth stages | wild plants, scaled |
| `SM_EQP_HAND_CART`: a hand cart with shafts, wheels as parts of their own | bed 1.4 x 0.9 m, wheels 0.8 m, shafts to 1.5 m before the axle | the drag sled, larger, on two flat cylinders |
| `SM_FLR_KNIFELEAF_FAN`: a fan of stiff glassy blades | 0.95 m high | `SM_Jungle_FinBush1` |
| `SM_FLR_SILK_CYST_VINE`: a creeping vine with smooth round cysts | 0.7 m high, 1.5 m wide | `SM_Swamp_Blop1` |
| `SM_FLR_THREADMOLD_SHEET`: matte black skin like painted cloth, lies on the floor | 2.6 m wide, 3 cm high | `SM_Jungle_Waterlily4`, tinted black |
| `SM_FLR_EMBER_LACE`: foil-thin sheets on a stone, orange veins | 0.35 m high | `SM_Jungle_PolypeLeaf1` |
| `SM_FLR_CRYSTAL_LICHEN`: angular plates, gel along the edges | 0.45 m high | `SM_Shroom_Plate1` |
| `SM_EQP_WORK_GLOVES`, `SM_FOD_EMBER_LACE`, `SM_FOD_LICHEN_GEL` | in the hand | cloth bundle, jerky strip, nullmint node |
| Abandoned camp: walls gone grey, a fallen roof, an open crate, a field locker | 8 x 5 m; locker 1 x 2 m | the build pieces for floors, walls and roof set askew, `POI_FoodCrate`; the locker is the wreck hatch |
| Remnant barrier, the top wall (`CODE_BACKLOG.md` 10.2); engine cart and a rover to drive (10.3) | wall 4 x 3 m; cart about 2 m, rover about 4 m | not in the game yet |
| Rover bay with a rover in it; relay mast on a slope; pod bank with frost and name tags | 18 m each | `SM_POI_RoverBayWreck`, `SM_POI_CommsRelayDebris`, `SM_POI_CryoPodCluster`, no frost, no tags |
| Plants on a bed of their own for reed grain, berries, meltpod, nullmint, mawcap, rustcap | as the wild ones, smaller | the shapes of `QRCrop::Plant` |
| Logs, stone chunks and planks lying on a sled | log 1.2 m, chunk 25 cm, plank 1.5 m | Fab logs and rocks, scaled; the item's own model or a hide roll for the rest |
| Velvetspine tree | 10 to 14 m | jungle trunk from a Fab pack |
| Bones left after butchering | small and large | the body disappears |
| Seven elite kinds: Pillarback Titan (12.5 x 6.9 m, glowing back cavities), Suture Wisp Prime (2.1 x 1.85 m, black oil sheen), Gale Ripper (1.55 x 1.2 m, longer dark vanes), Sapper (3.5 x 1.35 m, bigger tooth collars), Stormline Courser (2.95 x 2 m, longer vanes), Bastion Dray (5.9 x 3.55 m, deeper vaults), Mawcap Bloom Prime (1.9 m, concentric wet rings) | bodies and motions, or a second texture and a few added parts on the parent's rig | the parent's body, larger and in another colour |
| Filaments round the legs | first person and on an animal, 4 to 6 s | nothing is drawn |
| Tracks round the camp | ground decals of 10 to 25 cm: paw, claw and drag marks, three shapes, a trail of 5 m | nothing is drawn, a line of text says it |
| Spore cloud | burst of 3.5 m, standing fog of 6.5 m, yellow green | a yellow mist from a Fab pack |
| Cable between power pieces | sagging line | nothing |
| Lead and pack frame for the Tetherback | rope of 2.5 m from hand to neck; frame with bags 1.6 x 1.2 x 0.5 m, empty and loaded | nothing is drawn |
| Herdling milk in a skin | 12 x 12 x 20 cm | gourd pouch |
| Clips: Needle Maw strike, Silt Hound lying low and rising, Glassjaw bite | on the existing rigs | the whole body is moved up and down |
| Clips for the dog: bite, lie on its side, hurt, sit | on the shepherd's own skeleton | a short leap; the body tipped over |
| Trench Digger at a wall: collars turning, earth thrown up | loop, 1 to 2 s, and an effect | the pounce clip and a dust emitter |
| Locked room in a wreck | steel box 104 cm wide, 205 high, 44 deep, set into or against a hull; frame, dark inside, door on a hinge at the left (87 x 188 cm); looks: whole, pried, cut through | plain blocks with one Fab metal door |
| Warning plates for a door | 30 x 9 cm: no air, contaminated, freezing, radiation | coloured strips |
| Ladder and pole for a room 2.3 m up | rungs every 34 cm | plain blocks |
| Sealed suit and thermal underlayer, on the ground and worn | one size, light grey with taped seams; dark ribbed knit | the default item model, nothing shown on the body |
| Beacon array `SM_PWR_BEACON_ARRAY` | about 3 x 3 x 12 m, two dishes, blinking lamp | a pillar with a Fab antenna and two dishes |
| Capital tower | 36 m high, Concordat style | a 12 m outpost model, three times as large |
| Escape Craft, three looks: empty frame, with parts, finished | 4.2 x 4.2 m on the ground, 5.2 m high, 6.4 with the antenna | a Polar tank as hull, an engine sphere as nose, Fab scaffold, ladder, hatch and planks |
| Launch Drive, Guidance Core, Cryo Cradle | 45 x 33 x 33 cm; 34 x 28 x 19 cm; 80 x 35 x 20 cm folded | a Fab generator body, a device, an oxygen cylinder |
| Relay of a listening post, holding pen of a forward post, armory of a hardpoint, power tap of the inner sanctum | 180, 220, 200 and 300 cm | electronics bench, barricade, armory bench, power core |
| Watch post | deck of 3 x 3 m at 2.4 m, stairs of 2.64 m, about 3.5 m high | floor, pillars, half walls and stairs of the building set |
| Safe room | 3.7 x 3.2 x 2.5 m | stone walls, flat roof, reinforced door |
| Rally point | flag 3.4 m high and two supply boxes | a Fab flag and boxes |
| Ammunition locker | 0.7 x 1.2 x 0.85 m | a Fab crate |
| Timber gate that slides aside | 4 x 3 m | the wooden door, stretched |
| Stairs with a landing | flight 3.7 x 2 x 3.2 m rising along +X, landing 4 x 2 m level with the floor above | `SM_BLD_STAIRS` scaled, half an upper floor |
| Ladder for the outside of a wall | 0.56 x 4.4 m, rungs every 30 cm | a WinterTown ladder, scaled |
| Steel wall, window wall, door and gate | the timber sizes: 4 x 3 m, door 1.18 x 2.18 m | the timber shapes in the project's steel material |
| Composite wall | 4 x 3 m, ceramic tiles behind a polymer skin | the stone wall in dark steel |
| Stone half wall | 4 x 1.5 m | the timber one in stone |
| Broken wall, one per wall type | as the wall | the wall pressed to 12 % of its height |
| Raider's sack | 40 x 40 x 60 cm on the back | nothing, a laden raider only walks slower |
| Weapon in the hands of a villager or raider, muzzle flash, tracer | as the player's weapons | nothing in the hands, a shot sound and an arm swing |
| Nine looks for a depot: Log Yard, Fiber Rack, Stone Pile, Scrap Heap, Ore Bins, Pantry, Armory Locker, Medical Store, Research Store | about 2.4 m | the plain depot for all, told apart by the name |
| Corral with a gate that swings, chute gate, quarantine pen | 12 x 12 x 1.5 m, gate 3.4 m wide; 5 x 4.6 x 1.4 m; 6 x 6 x 1.9 m | beams and planks from a Fab pack |
| Water cask on a rack with a tap; rain catcher of canvas over a barrel | 1.0 x 0.9 x 1.3 m; 1.7 x 1.7 x 1.7 m | barrel, logs and flat boxes |
| Proper bed, broader than the bunk and with bedding | 1.0 x 2.05 x 0.7 m | the bunk's Fab bed |
| Latrine with a curtain, sickbed with a screen, mess table with two benches, memorial stone with room for names | 1.3 x 1.3 x 2.1 m; 2.1 x 1.0 x 1.6 m; 2.1 x 1.8 x 0.8 m; 0.7 x 0.8 x 1.6 m | wall boards, a Fab cot and table, a pillar |
| Stable | 9 x 6 x 3.3 m, gate 3.4 m wide | project walls and flat roof tiles |
| Feed trough (empty, half, full), waterer, sanitation pit | 2.4 x .8 x .6 m; 3 x .9 x .95 m; 3 x 3 x .7 m | floor boards, a Fab barrel, painted cubes |
| Saddle, pack frame, harness, reins, calm band, hoof pads, barding and respirator on the bodies of Courser, Dray and Tetherback; the same as things on the ground | fitted to the three bodies | straps, plates and beams made of boxes on the animal (`QRMountDress.cpp`); a leather vest, the travois, a sinew strand and a cloth bundle on the ground |
| Drifter egg, hobble kit | 9 cm; coil 30 cm | the nullmint node; a sinew strand |
| Drying rack | 70 x 190 x 165 cm, up to 12 strips on it | Fab poles, painted cubes as strips |
| Sealed food crate | 70 x 100 x 65 cm | a Fab crate |
| Seed vault: a steel chest on runners, two clasps, a yellow strip | 60 x 90 x 70 cm | painted boxes |
| Cold store | 75 x 80 x 175 cm | painted cubes |
| Antiparasitic bottle, bundle of dried slices | 8 cm; 15 cm | the threadlock vial; the jerky strip |
| Sample dish on the Research Bench while a test runs | 10 cm | nothing |
| Polymer Vat: a heated steel vat with a pouring lip, moulds beside it | 2.0 x 0.9 x 1.4 m | `SM_ST_CHEM_BENCH` |
| Remnant Printer: a dark frame with a printing bed and a bolted-in module on the side | 2.2 x 1.0 x 1.6 m | `SM_ST_MACHINE_BENCH` |
| Shell Vest: grey ceramic plates laced on hide | 45 x 30 x 50 cm | the scavenger composite vest |
| Ironstag Cuirass: one ribbed iron breast plate on dark hide | 45 x 32 x 52 cm | the composite vest |
| Wisp Cloak: long, of ribbons with an oily sheen | 60 x 15 x 110 cm | the field jacket |
| Shell Shield: two curved shell plates on a hide grip | 55 x 12 x 60 cm | the wooden shield |
| Nine kinds of hide, folded | 40 x 30 x 10 cm, the heavy one 60 x 45 x 15 | the raw hide |
| Filament Cord, Wisp Ribbon: coiled | 15 x 15 x 4 cm | the sinew strand |
| Tusk, bones, sac, plates, carapace, antler, horn, fang, membrane, crust, shard, tooth, vane blade and quill | 8 to 60 cm | the resin pouch |
| Smoke of an arrow: thick, grey-white, a ball | 9 m across | seven mist emitters of the Polar pack |
| EMP arrow: a ring of sparks; frost on a body | 6 m around; the size of the body | a blue light for a quarter of a second; a pale blue light |
| Keepsake: a watch, a harmonica, a photograph; a name tag on a chain | 16 cm | `SM_LDR_PROOF_TOKEN` |
| Engineer's tool case | 55 cm | `SM_Crate_01a` |
| Flight recorder | 40 cm | `SM_TEC_DATA_CORE` |
| Reading instrument on a steam vent | 70 cm | `SM_Device01` |
| Mouth of a steam vent: crusted mineral ring, dark hole | about 1.2 m across, 25 cm high | nothing, only the steam |
| Spare magazines for pistol, SMG, carbine and marksman's rifle, rounds showing at the lips when filled | 13, 19, 19 and 14 cm | the extended magazine for all four |
| Packed glass crate, half buried in sand | 80 cm | `SM_Crate_01a` |
| Cut cable or sawn plank | 30 cm | `SM_CON_FUSE_LINK` |
| Cryo pods with one green and one yellow lamp, and an open pod | 4.2 m | `SM_POI_CryoPodCluster`, no lamps |
| Nest with eggs at a vent; a single egg | 1.5 m; 45 cm | `SM_Jungle_Spore1` |
| Old animal tracks, sled track (better as decals) | 80 cm; 1.1 m | `SM_Debris_Dry_Rocks1` |
| Fittings of an enemy post: mast foot, racks | 1.4 m | `SM_antenna_01` |
| Stack of wood that can be lit | 2.2 m | `SingleLog1` with the medium fire |
| Vaultback Dray lying on one knee | a pose | the standing Dray |
| Smoke of a small fire seen from far away; a small camp fire beside a survivor | 30 m high; 0.5 m | nothing, a line of text and the tracker's marker |
| Box or mark for rough and for match rounds | as the good rounds | the good round; the word before the name tells them apart |
| Wash Stand with bowl and mirror | 88 x 50 x 184 cm | logs, planks, a grey cylinder and a plate |
| Map Eyepiece | 6 cm | the red dot sight |
| Resin Torch: a stick with fiber and resin wound round its end, also burnt down | 55 cm | the wooden club with the Fab camp fire on its end |
| Headlamp on a strap, in the hand and on a head | 7 cm lamp | the red dot sight; nothing on the head |
| Rock for caves: big overhanging slabs, a mouth, drip stones, a wet floor | rooms 6 to 16 m across | rock made in code with the scanned rock material |
| Mine timber: two posts and a beam, and the same broken | 2.6 m | `SingleLog1` three times |
| Fallen rock that fills a passage | 3 x 3 m | ScifiJungle boulders |
| Silted water intake; loose slope to shore up | 1.6 m; 2 m | `SM_Debris_Dry_Rocks1`; `SingleLog1` |
| Signal mast with a bell; boundary light on a pole, both also lying down | 2.4 m; 1.6 m | `SM_antenna_01` |
| Ammunition crate of the Concordat; raiders' crate and a store under a tarp | 0.9 m; 1.0 and 1.1 m | `SM_Crate_01a`, no tarp |
| Humming device, power feed box, bright lamp | 1.3 m, 0.9 m, 0.9 m | `SM_Device01` |
| Case of notes; isolator | 0.4 m; 0.5 m | `SM_TEC_DATA_CORE`; `SM_CON_FUSE_LINK` |
| Camp of a handful of people who left the colony: lean-tos, a fire, a rope with washing | about 10 m across | the forward post of the other camps, 16 m |
| Smoke over a camp of our own people, seen from far away | 30 m high | a line of text and the map mark |
| Drawing for the journal page "What remains": an empty camp | journal page | text only |

### Remnant sites (all of it is engine cubes in the `SM_REM_STR_*` materials today)

| What | Size |
|---|---|
| Bowed rib with a seam of light; a broken one | 7 to 12 m high, 1.5 to 2.3 m wide; 4.5 m |
| Court slab, cover slab | 0.7 x 5.4 x 6 to 8.4 m; 0.5 x 1.9 x 3.2 m |
| Climbing blocks and tower | blocks 1.76 m square in steps of 0.8 m; tower 2.5 m square, 6.4 m high |
| Small room with doorway, roof and ramp; the slab that closes it | inside 3.4 x 3 x 2.5 m, door 1.4 x 2.14 m; 0.28 x 1.48 x 2.2 m |
| Heart casket with lid, cache casket with lid | 0.92 m square, 0.84 high; 1.1 x 2 x 0.78 m |
| Glowing pit, steam vent | 6.6 m across; 0.84 m square |
| Low outer stone with a lit line | 0.5 x 0.7 x 1 to 1.5 m |
| The eye over the middle and its strike | 1.4 to 1.9 m across; the strike is a flash today, no beam |
| Burned-out site: split slabs, scorched ground | the whole 60 m |
| Language Fragment, Thermal Stabilizer, Remnant Power Core, hand size and set in a relay | other Remnant artifacts today |
| Relay: box with a tray, screen, mast | 105 cm; 120 cm; 430 cm; pack pieces today |
| Two Capacitor Banks, and two Heatsink Blocks, fitted into the relay | 36 cm; `SM_TEC_DATA_CORE` today |
| A site that is held: something between the relay and the middle that shows how firmly | whole site; only its lit or dark state today |
| A site after it was quieted for good | whole site; the same stones, dark and open, today |
| Somebody working at a relay (animation), with a weapon at hand | they stand there today |
| Garrison: paper chest, flags, barricades, a uniform of the capital's own | 78 cm; 320 cm; 220 cm; pack pieces and raider dress today |
| Map board | 1.8 x 2.1 m on two posts, pinned papers. The big sheet needs its own material slot with a texture parameter, so the real map can be drawn on it | planks and logs from a Fab pack, blank tan sheets |

## Opening on the ship and the crash

Cradle 614 with a separate hinged lid (whole, cracked, wrecked; the inside is seen from
40 cm: 206 x 103 cm, 26 cm deep, window 87 x 79 cm in cracked glass with frost; plain
bars today), yellow and black release handle (12 x 4 x 4 cm, plain bars today), orange kit bag with strobe (45 x 25 x 20 cm),
signal flare (25 x 4 cm), scorch ring (6 m), ship exterior in two halves, ring
interior face, hull panels, trusses, cargo lander, seed tote and potato, pod
canopy, the moon and Jupiter as seen from orbit. Names and rules:
`Audits/2026-12-21/03_prologue_build.md` section 3 and `Art/Crash/Meridian.md`.

The ship scene shows all of these since report 46, as shapes made in memory (`QRSceneShapes`, `QRShipShapes`) or things the
project has:

| Needed | Size | Stand-in |
|---|---|---|
| Cradle for the ship's bay, whole: tub, pads, straps, stand, lid on its own hinge with a clear window from the chest up | 2.2 m long at 60 degrees, 0.93 m wide, eyes at the headrest | boxes, `QRCryoPodActor.cpp` |
| Your own body in the cradle, seen from its eyes; hands with frost | - | nothing |
| Lina's toy capybara | 15 cm | brown balls |
| Forward and aft half of the ship, torn at the frame; the ring ahead | ring 224 m across | pipes and boxes, `QRShipShapes.cpp` |
| Pod from outside with a green beacon; small chute; big canopy, torn | 2.7 m; 3.4 m; 20 m | boxes; a cone; nothing |
| Launch tube, inside | 2.3 x 1.4 x 3.4 m | a dark box with amber lamps |
| Seed tote with "ABREU / SEED STOCK / CERRADO", seed potato | 60 cm; 8 cm | `SM_Box01` with text; `SM_FOD_LATTICE_TUBER` |
| Hull panels, trusses, cargo lander, all torn | 4 m; 19 m; 13 m | `SM_wall_400_a_01` to `_03`; beams; `SM_Container_A01` |
| People in space, stiff and in jumpsuits | - | the mannequin, held in a pose |
| The stone | 2.5 m | `SM_Rock_01` |
| Window glass: cracked, teeth in the frame, flying pieces | 15 x 2.4 m | lines and triangles |
| Moon and Jupiter from orbit, the ground from 40 km down to 100 m, cloud decks | - | pictures worked out in memory |
| Fire past the glass on entry; air leaving the bay; ice venting from the wreck | - | three open cones; `P_Steam`, `P_Snow_Burst` |

In the Well, for the fourteen stations: a pop-up range target (0.5 x 0.9 m plate on a hinge), the door panel that is struck
(0.6 x 0.6 m, dents), a red glass box with the crash axe in it (0.5 x 1.0 x 0.25 m), a gun rack, a thumb plate for the locker,
a number board on a post (0.6 x 1.9 m), three signal lamps. Plain boxes, the lab rack and a wall panel stand in for them.

## People

| What | Note |
|---|---|
| Feminine villager bodies and clothes | none exist; every villager is masculine |
| More heads and faces | few variants |
| Hunter's clothes | the scout's today |
| Game carried home over the shoulder, a pack on somebody who leaves | about 0.8 x 0.4 x 0.3 m; 0.5 x 0.35 x 0.6 m; the satchel today |
| Motions: aim and draw for bow, crossbow and rifle, cutting up a kill, stirring a pot, mending at a bench | the melee swing and the standing pose today |
| Feminine kit as pieces `SKM_QRF_*` for the 169 cm body; `SKM_QRM_Head_02..`, `SKM_QRM_Hair_01..`, `SKM_QRM_Beard_01..` for the masculine one | the creator lists them by itself once files with these names exist |
| Director Imrie: about sixty-four, thin, a coat over an old ship's uniform | a stock villager body with a fixed face |
| Poses: hands raised, sitting guarded, walking with bound hands | standing and walking as everybody does |
| People at other camps: clothes that show which camp they belong to | the villagers' clothes; the raiders' dark kit at Splinter camps and the capital |
| Courier of the Concordat | the raiders' dark kit today |
| Lying down, asleep, getting up (third person) | the standing body laid on its back today |
| Medic's bag, and hands at work on somebody (loop of about 3 s) | 0.3 x 0.2 x 0.2 m; nothing in the hands and the standing pose today |
| Hanging food on the rack and taking it down (2 s); climbing up and down a watch post | they stand still, or step up, today |
| Going down, lying hurt, being helped up; crawling flat (third person) | the standing body laid down |
| Changing a magazine, and pressing rounds into one (first person) | the weapon stays still |
| A hand in the pack (first person), 2 to 3 seconds | a bar and a line on the HUD today |

## Weather

| What | Stand-in today |
|---|---|
| Dust storm, ash fall, ice fog as particles that fill the view | a jungle dust emitter and floating motes around the player |
| **The wall of dust round the world**, seen from afar: a ring about 300 m high that moves (31.96 km out, 3.96 km on the test map) | fog and the dust storm close round the player |
| Frost on the ground and on glass | nothing |
| Aurora and flicker in a magnetic storm, ash glow over the vents | nothing |
| Beaten-down plants for a bed after a storm | the plants are missing from the row |

## Sound

| What | Stand-in today |
|---|---|
| Dust storm, vent rumble, magnetic hum, ice fog, the wind before a storm | one wind loop for all; heat has none |
| A bell for a drill, about 1 s | the raid alarm |
| A cave: dripping water, a roof that creaks, stones, the fall | a door creak, one rock, large debris and an explosion, pitched down; no dripping |
| Taking up and unfolding a sheet of paper (0.5 s) | nothing |
| A torch: catching fire, crackling, going out | one whoosh; no crackle |
| Burst of a mounted gun; motor of a sentry turret | one ordinary shot for each burst; no motor |
| A call for each animal, warning sounds for hunters | shared pack sounds |
| Dog: bark, growl, whine | one creature call at a higher pitch |
| A whistle, a trough being filled, a wooden gate swinging, the voices of penned animals | pack sounds pitched, or nothing |
| A hunter's long call at night, and its answer from farther off | shared pack sound, pitched down |
| Sled or travois dragging over the ground | nothing |
| Prologue ship and pod sounds | synthesised by `qr_synth_prologue_sfx.py` |
| Alarm bell or gong | a shield blow from a pack |
| Blows on a wall, a wall giving way, a gate sliding | wood chops and a slowed wood creak; the gate is silent |
| Bow and crossbow of a villager | nothing |
| A cough, a retch, a shaky breath (0.5 to 2 s) for somebody who is ill; the hum of a cold store | nothing |
| Bolting a ship part in, fuelling the craft, the voice that answers the beacon | nothing |
| Prying, cutting, feeding power, a steel door breaking open | shared pack sounds in beats; the torch needs a loop that can be stopped |
| Taking a thing apart at a bench, the grinder, the vat pouring | the crafting sounds of the panel |
| Smoke arrow hissing, an EMP pulse with a falling hum, frost cracking | a whoosh; a menu sound slowed down; nothing |
| A quiet drone for each Remnant site, its change of state, the eye's strike, the heart being cut out | sounds from the free pack |
| Relay hum, a report coming in | nothing |
| A held site pushing back, the answer, taking hold of the sites, all sites ending at once (1 to 6 s) | `Magical_Interface_8-1` for the push; only the sound of a changed state for the others |
| A bell on a mast, somebody at the gate, a rustle of cloth in a pack, falling asleep and waking | text only, or nothing |
| Voices for the story | text only |
