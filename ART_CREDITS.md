# Art credits — photoreal mesh pass (2026-12)

Every third-party source used by the `Tools/BlenderScripts/qr_build_photoreal_*.py`
builders is **CC0 (public domain)**, so no attribution is legally required. It is
listed here anyway so the provenance of each mesh stays traceable. The builders
download these on first run into `QuietRiftEnigma/Saved/QRArtCache/` (gitignored)
and bake them into the game's own `T_<Mesh>_{BC,N,ORM}` texture sets.

Per-mesh provenance (scan vs modelled, which finishes) is in the `source`
field of each record in `QuietRiftEnigma/Content/Meshes/QR_PBR_Manifest.json`.

## Poly Haven — https://polyhaven.com (CC0)

### Scanned models (used as-is, real scale)

| Scan | Used for |
|---|---|
| `service_pistol` | sidearm |
| `bolt_action_rifle_7_62` | bolt-action rifle |
| `hatchet`, `machete`, `wooden_axe`, `wooden_axe_02`, `wooden_axe_03`, `picke_dirty_01` | axes, hatchets, machete, picks |
| `ammo_box` | ammo cans, militia kit |
| `wooden_crate_01` | tuber crate body |
| `sweet_potato` | lattice tuber (and the tubers filling the crate) |
| `long_life_food` | field ration (beans can) |
| `lubricant_spray` | contact cleaner can |
| `multi_cleaner_bottle` | degreaser spray |
| `bleach_bottle` | solvent bottle |
| `cleaner_tin_01` | polish paste tin |
| `pliers` | multi-tool |
| `old_gas_mask` | respirator, beast respirator |
| `circuit_board` | intel fragment (snapped corner of the board) |
| `vintage_spacecraft_instrument` | remnant module |

### Scanned fabric textures

`brown_leather`, `cotton_jersey`, `denim_fabric`, `hessian_230`,
`knitted_fleece`, `rough_linen`, `terry_cloth`, `waffle_pique_cotton`

### Nature pass — flora, ground cover, rocks, ground (2026-12-11)

Listed in `Tools/BlenderScripts/qr_flora_catalog.py` (`SOURCES`), with what each is used for.
Scans are re-dyed to the moon's geology and flora palettes; nothing is used in its Earth colours.

| Scan (model) | Used for |
|---|---|
| `boulder_01`, `moon_rock_02`, `moon_rock_04`, `moon_rock_07`, `rock_07` | basalt and iron-basalt rocks; Meltpod Rind host rock; Crystal Lichen chip |
| `namaqualand_boulder_03` … `_06`, `namaqualand_stones_01` | jointed basalt block, iron-oxide boulder, sinter slab, tachylite boulder, pebbles |
| `namaqualand_cliff_02`, `rock_face_01`, `mountainside` | basalt shelf, stacked-flow outcrop, cliff landforms |
| `wild_rooibos_bush`, `searsia_lucida` | Cinder Thorn and dry shrub; Sour Lantern Berry |
| `cheiridopsis_succulent`, `crystalline_iceplant` | pebble-mimic succulent; bladder-cell crust plant |
| `tree_stump_01`, `tree_stump_02`, `dead_tree_trunk_02`, `dead_quiver_trunk` | Smokebark stump, Rustcap host stump, Glassbark deadfall and snag |
| `dry_branches_medium_01`, `bark_debris_01` | branch and bark litter; Silk Cyst Vine stems |
| `grass_medium_02`, `anthurium_botany_01`, `calathea_orbifolia_01` | textures only: grass blade atlas, leaf venation for the stained-glass leaves |

Scanned textures: `bark_platanus`, `bark_willow_02`, `chinese_cedar_bark`,
`japanese_hackberry_bark`, `pine_bark`, `palm_bark` (Rift timbers), `brown_mud_02`,
`brown_mud_03`, `brown_mud_rocks_01`, `burned_ground_01`, `clean_pebbles`, `damp_sand`,
`dark_rock`, `dark_rock_02`, `dry_ground_01`, `gray_rocks`, `lichen_rock`, `moon_01`,
`mossy_rock`, `mud_cracked_dry_riverbed_002`, `red_mud_stones`, `rock_boulder_cracked`,
`rock_boulder_dry`, `rock_ground`, `rock_ground_02`, `rust_coarse_01`, `snow_03`, `tiger_rock`
(biome ground families and plant parts). The ground-family sets live in
`Content/QuietRift/ScanTextures/<Id in CamelCase>/` (for example `RockGround02`), fetched
by `Tools/BlenderScripts/qr_fetch_ground_scans.py`.

## ambientCG — https://ambientcg.com (CC0)

Scanned / photogrammetry PBR materials:

`Cardboard002`, `Carpet016`, `CorrugatedSteel007A`, `Fabric030`, `Ground054`,
`Ice002`, `Ivory001A`, `Leather008`, `Leather014`, `Leather037`, `Metal027`,
`Metal038`, `Metal046B`, `Metal047A`, `Metal048A`, `Metal050B`, `Metal054A`,
`Moss001`, `PaintedMetal006`, `Plastic012B`, `Plastic018B`, `Rock030`,
`Rock035`, `Rope001`, `Rubber004`, `Rust009`, `Wood049`, `Wood051`, `Wood067`

Creature hides use `Leather037` for skin relief and pore colour, `Rock035` and
`Rock030` for chitin and shell, and `Ivory001A` for hooves.

The nature pass uses `Moss001` (photogrammetry) for the moss cushions and
Nullmint Nodes, and `Leather037` for fungal and membrane skin.

## Everything else

All other meshes were modelled procedurally in the builders (firearms, melee,
tools, ammo, attachments, clothing, rigs, food, creatures with their rigs and
animations). They are original work of this project.

## Jovian Dawn | Main menu and loading screen

`QuietRiftEnigma/Resources/UI/JovianDawn.jpg` is original AI-generated orbital artwork for Quiet Rift Enigma. It depicts the game's fictional moon. No NASA photograph or third-party texture was used. The game draws all lettering and progress indicators separately.
