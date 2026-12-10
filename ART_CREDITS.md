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

## ambientCG — https://ambientcg.com (CC0)

Scanned / photogrammetry PBR materials:

`Cardboard002`, `Carpet016`, `CorrugatedSteel007A`, `Fabric030`, `Ground054`,
`Ice002`, `Ivory001A`, `Leather008`, `Leather014`, `Leather037`, `Metal027`,
`Metal038`, `Metal046B`, `Metal047A`, `Metal048A`, `Metal050B`, `Metal054A`,
`PaintedMetal006`, `Plastic012B`, `Plastic018B`, `Rock030`, `Rock035`,
`Rope001`, `Rubber004`, `Rust009`, `Wood049`, `Wood051`, `Wood067`

Creature hides use `Leather037` for skin relief and pore colour, `Rock035` and
`Rock030` for chitin and shell, and `Ivory001A` for hooves.

## Everything else

All other meshes were modelled procedurally in the builders (firearms, melee,
tools, ammo, attachments, clothing, rigs, food, creatures with their rigs and
animations). They are original work of this project.
