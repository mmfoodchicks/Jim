"""
Quiet Rift: Enigma -- flora, ground cover, rock and ground catalog (data only).

Single source of truth for the photoreal planet-native nature pass
(2026-12-10): the 17 harvestable flora species, the non-harvestable
ground-cover and rock meshes, the 14 biome profiles' ground textures and
their scatter palettes. Pure data: no bpy, no unreal. Both the Blender
builders (qr_build_photoreal_flora.py ...) and the UE editor scripts
(qr_seed_biome_profiles.py, qr_import_scan_textures.py,
qr_world_dressing.py) import it:

    import sys; sys.path.insert(0, r"<repo>/QuietRiftEnigma/Tools/BlenderScripts")
    import qr_flora_catalog as FC

Canon it follows (do not invent around it):
  * Visual World and Ecology Bible v1.5 -- s2 terrain language, s3 biome
    visual table, s5 flora table (quoted in each species' "canon").
  * PLANET_MATERIALS_SCIENCE.md (repo root) -- s1 silica premise,
    s4 gloss scale S0-S3, s6 glow, s7b flora tissue map.
  * Project "World canon": leaves are prismatic cellulose with
    crystalline light-pipe veins -- they look like stained glass and work
    like normal leaves (LEAF_GLASS below).
  * Real elements and minerals only; invented organisms only from
    chemistry that works. Photoreal: real scanned micro-detail, real-world
    scale, nothing toy-smooth or stylised.

Units and conventions
  * Metres in Blender (UE imports cm 1:1). +Z up. Origin at the base
    centre, on the ground plane (z = 0 where the plant leaves the soil;
    rocks: z = 0 at their resting plane, with "bury_m" of the mesh below
    it so no rock sits on the ground like a marble).
  * Colours are sRGB 0-1 (convert with qr_rift_materials.lin).
  * Emissive is cd/m2 ("nits"), the manifest "e_nits" value (s6: 30 nits
    reads at night and vanishes at noon).
  * Gloss stops S0-S3 are PLANET_MATERIALS_SCIENCE s4 (GLOSS below).
    "coat" = (Principled Coat Weight, Coat Roughness); it bakes to ORM
    alpha and the slot's "coat" key -> M_QR_PBR_Coat in UE.
  * Folders: plants -> disk folder "Flora" (UE /Game/Meshes/Flora/<Mesh>);
    rocks and landforms -> disk folder "nature_rocks", UE bucket "Rocks"
    (/Game/Meshes/Rocks/<Mesh>). qr_apply_pbr_manifest.py imports these
    meshes itself, so:
      - add 'nature_rocks': 'Rocks' to FOLDER_TO_BUCKET in
        qr_pbr_pipeline.py and EditorScripts/qr_apply_pbr_manifest.py
        only. Do NOT add it to EditorScripts/qr_seed_items.py.
      - qr_seed_items.py makes an item definition for every SM_*.fbx in
        a folder it maps, and "Flora" is mapped. Unknown prefixes become
        'Resource' items, so SM_FLR_* / SM_NAT_* would turn into floating
        FLR_* / NAT_* items with no recipe or research node. Before the
        first export, its discovery loop must skip NON_ITEM_PREFIXES.
  * C++: every species' DefaultMesh becomes cpp_default_mesh(SpeciesId)
    (the SM_FLR_* asset). Change TargetHeightCm / TargetWidthCm only where
    "cpp_change" says so.
  * Scans: "scan_node" names the object inside a multi-object Poly Haven
    glTF that the builder keeps (sizes, triangle counts and alpha modes
    were read from the 2k glTF, 2026-12-11). Never keep a node or material
    with alphaMode MASK / BLEND: the PBR masters are opaque.
  * Texture budget (Git LFS): 1024 px per texture set; 2048 only where
    "tex_res" says so (trees, large outcrops and cliffs).

Source references (keys of SOURCES)
  "ph:<id>"   Poly Haven model, fetched by qr_pbr_pipeline.polyhaven_model
  "pht:<id>"  Poly Haven texture set, qr_pbr_pipeline.polyhaven_texture
  "acg:<id>"  ambientCG material, qr_pbr_pipeline.ambientcg (photographed
              sets only: ambientCG's procedural sets, e.g. Rock035 and
              Rust009, are not real micro-detail and are not used here)
Material references (not downloads)
  "rm:<fn>"   a qr_rift_materials function (shared native look library)
  "item:<k>"  qr_build_photoreal_items.mat(<k>) -- the harvested item's own
              material, reused so the plant matches what the player carries
  "log:<sp>"  the bark-on log in qr_build_photoreal_materials (WOODS[sp]);
              the standing tree uses the same rm:native_bark(sp) and
              rm:native_wood(sp) so felled logs match (read-only reuse)

Module-level names
  GLOSS            silica gloss stops S0-S3 (coat, base roughness)
  LEAF_GLASS       the shared Rift leaf recipe (stained-glass panes + opal
                   light-pipe veins); species give only their pane palette
  SPECIES          SpeciesId (exactly as in the C++ class) -> species dict:
      mesh, display, cpp, depth, approach ('scan_mod' | 'proc_scan'),
      height_m, target_height_cm (current C++), cpp_change (None or the
      UPROPERTY values to set so the mesh lands at real scale),
      canon, biomes_bible, biomes_profiles (BP_ names the resource streamer
      spawns it in), sources, silhouette, parts (list of material recipes,
      see PART KEYS), variants, tri_budget, tex_res, collision, notes
  COVER            SM_NAT_* ground cover (non-harvestable): same keys as a
                   species minus the C++ fields, plus "role"
  ROCKS            SM_NAT_* rocks and landforms: source, size_m, bury_m,
                   geology, parts, tri_budget, tex_res, nanite, collision
  GROUND_FAMILIES  ground texture families: "soil" (flat) and "slope"
                   (rock) layers, each a scan set + dye + tile size in
                   metres, plus optional "soil_b" / "overlay" layers and the
                   world-aligned ground material they assume (GROUND_MASTER)
  BIOME_GROUND     biome profile name (BP_*) -> GROUND_FAMILIES key
  GROUND_PROFILE_TWEAKS  per-profile adjustments on top of the family
                   (tint multiply, brightness, wetness, layer mixes)
  FIXED_YAW_MESHES meshes that must not get a random yaw (wind-combed)
  BIOME_PALETTES   biome profile name -> scatter palette, a list of
                   (mesh_name, weight, min_scale, max_scale, z_offset_cm,
                   align_to_surface) -- the QRScatterEntry fields that
                   qr_seed_biome_profiles._build_palette writes
  GROUND_MASTER    the world-aligned ground material the families assume
  SOURCES          every external asset id -> site, kind, licence, url,
                   use, capture ("scan" for every source used here), and
                   what was verified (glTF 2k / map set at 2k)
  NON_ITEM_PREFIXES  dressing prefixes qr_seed_items.py must skip
  ue_path(mesh), built_meshes(), all_meshes(), harvestable_meshes(),
  palette_paths(profile), cpp_default_mesh(species_id),
  ground_layers(profile)   helpers (no engine imports)

Where the editor scripts plug in
  qr_seed_biome_profiles.py   BIOMES[p]["Palette"] = palette_paths(p)
                              (drops today's harvestable TRE_/PLT_ meshes
                              from the scatter); BIOMES[p]["Landscape"] =
                              the M_QR_Ground MI built for BIOME_GROUND[p]
  qr_import_scan_textures.py  its BIOME_GROUND keyword list is replaced by
                              BIOME_GROUND + ground_layers(p)
  qr_world_dressing.py        SOIL_MTL / ROCK_MTL (ScifiJungle) -> the
                              M_QR_Ground MIs; per-biome scatter from
                              palette_paths(p)
  qr_create_proc_world_map.py SCATTER_PALETTE -> palette_paths("BP_BasaltShelf")
  _build_palette              random_yaw False for FIXED_YAW_MESHES

PART KEYS (one dict per material slot)
  part      slot name ("bark", "leaf", "bulb_skin", ...)
  base      what supplies colour and relief: a SOURCES key (scan, dyed),
            an "rm:", "item:" or "log:" reference, or "proc" (procedural
            colour; then "relief" must name a scan for the micro-detail)
  relief    optional (SOURCES key, strength 0-1, tile_m): scanned normal /
            roughness layered under the base for real micro-detail
  tint      sRGB colour, or a list of (position, sRGB) ramp stops; scans
            are converted to luminance and re-dyed with it (canon colour,
            scan detail)
  gloss     "S0".."S3"; "coat" overrides the stop's default
  rough     (lo, hi) base roughness range
  metal     metallic (only magnetite laminae and native metal are > 0)
  emissive  None or {"rgb", "nits", "where"}
  features  list of (name, params) for the procedural overlays the
            builder adds -- names match qr_rift_materials helpers where
            one exists (sparkle, edge_tint, glaze, iron_flecks, rust_edges,
            evaporite, resin, biolum, membrane, opal, magnetite, goethite)
"""

CATALOG_VERSION = "2026-12-10"

FOLDER_FLORA = "Flora"
FOLDER_ROCKS = "nature_rocks"
BUCKETS = {FOLDER_FLORA: "Flora", FOLDER_ROCKS: "Rocks"}

# Mesh-name prefixes that are world dressing, never inventory items
# (qr_seed_items.py must skip them; see "Folders" above).
NON_ITEM_PREFIXES = ("SM_FLR_", "SM_NAT_")


# ─── Silica gloss scale (PLANET_MATERIALS_SCIENCE s4) ───────────────

GLOSS = {
    # stop: coat (weight, roughness) and base roughness range
    "S0": {"coat": None, "rough": None,
           "what": "basalt, soil, salvage, most soft tissue"},
    "S1": {"coat": (0.15, 0.3), "rough": (0.5, 0.8),
           "what": "wood, fibre, stems, moss tips, fungal skin: micro-sparkle only"},
    "S2": {"coat": (0.6, 0.12), "rough": (0.35, 0.6),
           "what": "raw bark cuticle, leaf panes, silica stems, ceramic rind, bone"},
    "S3": {"coat": (1.0, 0.05), "rough": (0.05, 0.2),
           "what": "Glassbark bark, resin, brine, tachylite, gel, Knifeleaf glass"},
}


# ─── Rift leaves: prismatic cellulose, opal light-pipe veins ─────────
# World canon + PLANET_MATERIALS_SCIENCE s7b. A leaf blade is a
# mosaic of panes (the areoles between veins): each pane is cellulose
# walled with thin opal, its colour set by a pigment at its own depth, so
# neighbouring panes differ in hue the way stained glass does. The veins
# are clear opal light-pipes: they read darker and greyer than the
# frosted panes (less scatter), glossier, and the finest vein ends carry
# a little light (s6 exception). Leaves are real opaque GEOMETRY (no alpha
# cards: the pipeline has no masked master), two-sided by thickness.

LEAF_GLASS = {
    "venation_scan": "ph:anthurium_botany_01",    # real areole network: take the
                                                  # leaf normal / diffuse luminance,
                                                  # threshold it into vein lines
    "venation_alt": "ph:calathea_orbifolia_01",
    "pane_cells": "areoles of the scanned venation; fall back to Voronoi cells "
                  "4-12 mm across where the scan has no fine veins",
    "pane_facet_tilt_deg": (2.0, 6.0),    # each pane a flat facet, tilted -> mosaic glints
    "pane_rough": (0.32, 0.45),           # frosted pane body
    "pane_gloss": "S2",                   # coat 0.6 / 0.12: the opal cell walls
    "vein": {"tint_mul": 0.62, "desat": 0.5, "rough": 0.12, "width_mm": (0.4, 1.2),
             "relief": 0.25},             # light-pipes: darker, greyer, glossier, raised
    "vein_tip_emissive": {"rgb": (0.78, 0.92, 0.95), "nits": 6.0,
                          "where": "last 3 mm of the finest vein ends and the leaf margin "
                                   "only; under 2% of leaf area (a tree must not glow)"},
    "margin": "edge_tint 0.4 toward the pane colour x1.25 (thin opal reads paler)",
    "thickness_mm": (0.6, 1.2),
    "sparkle": {"cell_m": 0.0004, "density": 0.06, "gloss": 0.3, "strength": 0.15},
    "underside": "same panes, 0.8 brightness, coat 0.3 (the cuticle is on top)",
}


def _rgb(*c):
    return tuple(round(x, 3) for x in c)


# ─── The 17 harvestable species ──────────────────────────────────────
# Keyed by the SpeciesId the C++ class sets (Source/QuietRiftEnigma/
# Private/Flora/QRFlora_*.cpp). AQRHarvestableBase::ApplyBodyMesh scales
# the mesh uniformly to TargetHeightCm (or TargetWidthCm for flat meshes)
# and sits its bounds-bottom on the ground, so the C++ value must equal
# the mesh's real height -- "cpp_change" lists the edits where it does not.
# Variant "A" is the harvestable mesh. Other variants are scatter dressing
# (built only where "build" is True, under their own mesh name) and are
# deliberately readable as NOT harvestable -- saplings, snags -- so the
# player never meets an identical plant that refuses to be picked.

SPECIES = {
    # ── Surface band: pale frost, slate grey, matte black, dry muted reeds
    "PLT_LATTICE_BULB": {
        "mesh": "SM_FLR_LATTICE_BULB",
        "display": "Lattice Bulb",
        "cpp": "QRFlora_LatticeBulb.cpp",
        "depth": "Surface",
        "approach": "proc_scan",
        "height_m": 0.7,
        "target_height_cm": 70.0,
        "cpp_change": None,
        "canon": "Waist-high clusters of hollow polygon bulbs with dark interior ribs; clicks "
                 "softly in the wind. Frosted glass white, smoky grey, black ribbing (VB s5, XL).",
        "biomes_bible": ["BasaltShelf", "MeltlineEdges"],
        "biomes_profiles": ["BP_BasaltShelf", "BP_MeltlineEdges", "BP_GlassDunes"],
        "sources": ["ph:cheiridopsis_succulent", "ph:grass_medium_02", "pht:rock_ground"],
        "silhouette": "A loose patch 0.8-1.0 m across: 14-22 hollow faceted bulbs, 7-16 cm, "
                      "carried on wiry branching stalks 15-70 cm high from a half-buried knobbly "
                      "crown (25 cm), so bulbs hang at every height like a cluster of lanterns. "
                      "Most bulbs harvest-size (~9 cm, the SM_FOD_LATTICE_TUBER bulb); 2-3 old "
                      "bulbs split open showing the hollow and the dark ribs; a litter ring of "
                      "broken papery husks on the soil.",
        "parts": [
            {"part": "bulb_skin", "base": "item:lattice_skin",
             "relief": ("ph:cheiridopsis_succulent", 0.3, 0.05),   # waxy papillate epidermis
             "gloss": "S2", "coat": (0.6, 0.12),
             "features": [("geometry", "reuse qr_build_photoreal_items._lattice_bulb(): "
                                       "icosahedron facets pillowed, bevel strips = ribs"),
                          ("sparkle", {"cell_m": 0.0018, "density": 0.08})]},
            {"part": "bulb_rib", "base": "item:lattice_rib", "gloss": "S2"},
            {"part": "stalk", "base": "item:lattice_root",
             "tint": _rgb(0.30, 0.31, 0.28), "gloss": "S1",
             "relief": ("ph:grass_medium_02", 0.4, 0.2)},
            {"part": "crown", "base": "item:lattice_root",
             "relief": ("ph:cheiridopsis_succulent", 0.5, 0.15), "gloss": "S1"},
            {"part": "husk_litter", "base": "item:lattice_skin",
             "tint": _rgb(0.55, 0.55, 0.52), "gloss": "S1",
             "features": [("broken_shells", "curved facet fragments 2-6 cm, papery, dull")]},
            {"part": "soil_collar", "base": "pht:rock_ground",
             "tint": _rgb(0.16, 0.16, 0.155), "gloss": "S0",
             "features": [("cavity_dust", {"rgb": _rgb(0.62, 0.62, 0.6), "amount": 0.5})]},
        ],
        "variants": [
            {"key": "A", "mesh": "SM_FLR_LATTICE_BULB", "height_m": 0.7, "seed": 11,
             "shape": "18 bulbs, full patch", "role": "harvestable", "build": True},
            {"key": "B", "height_m": 0.5, "seed": 12, "shape": "low spreading, 24 bulbs, wind-flattened",
             "role": "harvestable", "build": False},
            {"key": "C", "height_m": 0.35, "seed": 13, "shape": "young, 6 bulbs",
             "role": "harvestable", "build": False},
        ],
        "tri_budget": 18000, "tex_res": 1024, "collision": "none",
        "notes": "Bulbs MUST share geometry and materials with SM_FOD_LATTICE_TUBER (import "
                 "qr_build_photoreal_items as IT; IT._lattice_bulb, IT.mat). Sound cue: hollow "
                 "silica shells click in wind (VB s2 Audio) -- leave bulbs loose for a wind WPO.",
    },
    "PLT_SPIRAL_REED": {
        "mesh": "SM_FLR_SPIRAL_REED",
        "display": "Spiral Reed",
        "cpp": "QRFlora_SpiralReed.cpp",
        "depth": "Surface",
        "approach": "proc_scan",
        "height_m": 1.6,
        "target_height_cm": 160.0,
        "cpp_change": None,
        "canon": "Low corkscrew reeds with banded fibres and faintly luminous tips; large "
                 "patches show the wind direction. Muted straw, soft teal glow, damp brown "
                 "root beds (VB s5, XL). Silica-banded stems, luciferin tips (s7b).",
        "biomes_bible": ["WindPlains", "ShallowFens"],
        "biomes_profiles": ["BP_WindPlains", "BP_ShallowFens", "BP_GlassDunes"],
        "sources": ["ph:grass_medium_02", "pht:brown_mud_02"],
        "silhouette": "A tussock 0.5 m across at the base flaring to 1.1 m: 30-45 stalks, each a "
                      "flattened elliptic section (6 x 3 mm) twisted into a corkscrew of 3-5 "
                      "turns, most 1.0-1.6 m; every stalk leans 10-20 deg the same way (+X, the "
                      "prevailing wind), so a patch reads as combed. Older outer stalks dry and "
                      "kinked; the tips taper over the last 5 cm.",
        "parts": [
            {"part": "stalk", "base": "ph:grass_medium_02",          # real blade fibre striation
             "tint": [(0.0, _rgb(0.42, 0.37, 0.27)), (0.5, _rgb(0.62, 0.56, 0.40)),
                      (1.0, _rgb(0.70, 0.65, 0.50))],
             "gloss": "S1", "coat": (0.25, 0.3), "rough": (0.45, 0.6),
             "features": [("bands", {"period_m": (0.02, 0.04), "rgb": _rgb(0.40, 0.35, 0.25),
                                     "note": "silica bands: darker, glossier rings"}),
                          ("sparkle", {"cell_m": 0.0006, "density": 0.04})]},
            {"part": "tip", "base": "proc", "relief": ("ph:grass_medium_02", 0.3, 0.1),
             "tint": _rgb(0.70, 0.74, 0.66), "gloss": "S2",
             "emissive": {"rgb": _rgb(0.30, 0.85, 0.78), "nits": 30.0,
                          "where": "last 3-5 cm of each live stalk (luciferin, ~490 nm teal)"}},
            {"part": "root_bed", "base": "pht:brown_mud_02",
             "tint": _rgb(0.18, 0.13, 0.09), "gloss": "S0", "rough": (0.35, 0.55),
             "features": [("wet", {"amount": 0.5})]},
        ],
        "variants": [
            {"key": "A", "mesh": "SM_FLR_SPIRAL_REED", "height_m": 1.6, "seed": 21,
             "shape": "full tussock, 40 stalks", "role": "harvestable", "build": True},
            {"key": "B", "height_m": 1.1, "seed": 22, "shape": "sparse windblown, 20 stalks",
             "role": "harvestable", "build": False},
            {"key": "C", "height_m": 1.4, "seed": 23, "shape": "fen form standing in silt, more "
             "teal-glowing tips", "role": "harvestable", "build": False},
        ],
        "tri_budget": 16000, "tex_res": 1024, "collision": "none",
        "notes": "Canon says 'low'; 1.6 m is kept because the C++ height and fiber yield are "
                 "tuned to it -- the B variant is the low form if the user wants it. Emissive "
                 "stays on the tips only; the stalks must not glow.",
    },
    "TRE_GLASSBARK": {
        "mesh": "SM_FLR_GLASSBARK",
        "display": "Glassbark",
        "cpp": "QRFlora_GlasbarkTree.cpp",
        "depth": "Surface",
        "approach": "proc_scan",
        "height_m": 8.0,
        "target_height_cm": 800.0,
        "cpp_change": None,
        "canon": "Pale-trunked tree with frosted translucent bark and visible internal rib "
                 "structure; sheds small glassy flakes when struck. Milky white, pale cyan, grey "
                 "wood core (VB s5, ENC TRE-01, XL). Phytolith-packed epidermis, opal "
                 "light-pipe ribs, ordinary grey carbon wood inside (s3.2).",
        "biomes_bible": ["BasaltShelf", "MeltlineEdges"],
        "biomes_profiles": ["BP_BasaltShelf", "BP_MeltlineEdges"],
        "sources": ["pht:bark_platanus", "ph:anthurium_botany_01"],
        "silhouette": "Clean pale bole 0.34 m at the base (slight root flare to 0.55 m), straight "
                      "with a gentle lean, unbranched to ~3.5 m; 3-4 ascending limbs then an open "
                      "rounded crown 5.5 m wide whose leaf masses leave sky gaps. Fresh flake "
                      "scars on the lower bole (grey wood showing) and a scatter of tiny glassy "
                      "flakes on the soil at its foot.",
        "parts": [
            {"part": "bark", "base": "rm:native_bark('glassbark', axis='Z')",
             "relief": ("pht:bark_platanus", 0.35, 1.2),   # real smooth/peeling bark macro relief
             "gloss": "S3",
             "features": [("match", "same material as log:glassbark (SM_MAT_GLASSBARK_LOG)"),
                          ("flake_scars", "lower 2.5 m denser")]},
            {"part": "wood", "base": "rm:native_wood('glassbark')", "gloss": "S1",
             "features": [("where", "branch-stub end grain and flake scars")]},
            {"part": "leaf", "base": "LEAF_GLASS",
             "tint": [(0.0, _rgb(0.78, 0.84, 0.82)), (0.4, _rgb(0.62, 0.78, 0.80)),
                      (0.75, _rgb(0.52, 0.60, 0.55)), (1.0, _rgb(0.86, 0.88, 0.86))],
             "gloss": "S2",
             "features": [("leaf_shape", "rounded-ovate 6-10 cm, entire margin, on twig sprays")]},
            {"part": "flakes", "base": "rm:opal", "tint": _rgb(0.80, 0.86, 0.87), "gloss": "S3",
             "features": [("geometry", "40-80 curved flakes 5-20 mm on the soil disc")]},
        ],
        "variants": [
            {"key": "A", "mesh": "SM_FLR_GLASSBARK", "height_m": 8.0, "seed": 31,
             "shape": "mature, open crown", "role": "harvestable", "build": True},
            {"key": "B", "height_m": 6.0, "seed": 32, "shape": "younger, narrower crown",
             "role": "harvestable", "build": False},
            {"key": "S", "mesh": "SM_FLR_GLASSBARK_SAPLING", "height_m": 2.4, "seed": 33,
             "shape": "whip sapling, trunk 5 cm, 8 small sprays -- plainly too young to fell",
             "role": "dressing", "build": True},
        ],
        "tri_budget": 60000, "tex_res": 2048, "collision": "hull",
        "notes": "Trees are procedural (branch skeleton by space colonisation / L-system) because "
                 "no CC0 scan has canon architecture, and a scaled Earth tree breaks real scale. "
                 "The micro-detail is real: scanned bark relief under rm:native_bark, scanned "
                 "venation in the leaves. Enable Nanite on import (leaves are geometry).",
    },
    "PLT_SmokebarkTree": {
        "mesh": "SM_FLR_SMOKEBARK",
        "display": "Smokebark Tree",
        "cpp": "QRFlora_SmokebarkTree.cpp",
        "depth": "Surface",
        "approach": "proc_scan",
        "height_m": 10.0,
        "target_height_cm": 1000.0,
        "cpp_change": None,
        "canon": "Project species (DT_Species_Flora, no bible card): the core lumber/resin tree, "
                 "forest / foothill / town edge. Built on the bible's surface palette: slate grey, "
                 "matte black, dry muted tones; resin is terpenoid (s3.2).",
        "biomes_bible": [],
        "biomes_profiles": ["BP_BasaltShelf", "BP_WindPlains", "BP_MeltlineEdges",
                            "BP_CraterFloors", "BP_RidgeShadows"],
        "sources": ["pht:bark_willow_02", "ph:anthurium_botany_01"],
        "silhouette": "The lumber tree: a tall straight bole 0.45 m at the base, clear of branches "
                      "to ~5 m, then short level limbs and a narrow oval crown 4.5-5 m wide. "
                      "Smoke-grey furrowed bark with amber resin weeping from old wounds and "
                      "branch scars in beads and runs.",
        "parts": [
            {"part": "bark", "base": "pht:bark_willow_02",
             "tint": [(0.0, _rgb(0.13, 0.125, 0.12)), (0.5, _rgb(0.27, 0.265, 0.26)),
                      (1.0, _rgb(0.42, 0.41, 0.40))],
             "gloss": "S1", "rough": (0.6, 0.85),
             "features": [("sparkle", {"cell_m": 0.0015, "density": 0.03, "note": "phytolith glints"}),
                          ("resin_weeps", {"material": "rm:resin(tint=(0.55,0.30,0.07))",
                                           "where": "wound and branch-scar sources, runs 5-40 cm "
                                                    "downward, beads 3-10 mm", "gloss": "S3"})]},
            {"part": "wood", "base": "proc", "relief": ("pht:bark_willow_02", 0.2, 0.5),
             "tint": _rgb(0.58, 0.52, 0.44), "gloss": "S1",
             "features": [("where", "branch-stub end grain")]},
            {"part": "leaf", "base": "LEAF_GLASS",
             "tint": [(0.0, _rgb(0.36, 0.44, 0.42)), (0.45, _rgb(0.40, 0.42, 0.33)),
                      (0.8, _rgb(0.30, 0.33, 0.31)), (1.0, _rgb(0.66, 0.70, 0.68))],
             "gloss": "S2",
             "features": [("leaf_shape", "narrow lanceolate 8-12 cm in drooping sprays")]},
        ],
        "variants": [
            {"key": "A", "mesh": "SM_FLR_SMOKEBARK", "height_m": 10.0, "seed": 41,
             "shape": "mature lumber tree", "role": "harvestable", "build": True},
            {"key": "B", "height_m": 7.0, "seed": 42, "shape": "pole-stage, crown lower",
             "role": "harvestable", "build": False},
            {"key": "S", "mesh": "SM_FLR_SMOKEBARK_SAPLING", "height_m": 2.6, "seed": 43,
             "shape": "sapling, finger-thick stem", "role": "dressing", "build": True},
        ],
        "tri_budget": 60000, "tex_res": 2048, "collision": "hull",
        "notes": "The commonest tree in play (every Surface roster + starter cluster): give it the "
                 "most care. No photoreal Smokebark log exists yet; if one is built, it reuses this "
                 "bark recipe.",
    },
    "TRE_VELVETSPINE": {
        "mesh": "SM_FLR_VELVETSPINE",
        "display": "Velvetspine",
        "cpp": "QRFlora_VelvetspineTree.cpp",
        "depth": "Surface",
        "approach": "proc_scan",
        "height_m": 8.0,
        "target_height_cm": 800.0,
        "cpp_change": None,
        "canon": "Tall trunk with soft-looking vertical ribs hiding stiff spines; the grain pulls "
                 "into long tough ribbons. Deep brown, dusty mauve, pale ridges (VB s5, ENC TRE-03, "
                 "XL). Spines are opal needles, nettle-hair precedent (s3.2).",
        "biomes_bible": ["WindPlains", "RidgeShadows"],
        "biomes_profiles": ["BP_WindPlains", "BP_HighRims", "BP_CanyonWebs", "BP_RidgeShadows"],
        "sources": ["pht:chinese_cedar_bark", "ph:anthurium_botany_01"],
        "silhouette": "Tall slim column: trunk 0.4 m with 10-14 rounded vertical ribs running the "
                      "whole bole (fluted like a ribbed column), few short branches, and a high "
                      "narrow crown of long strap leaves in the top third (3.5-4.5 m wide). Pale "
                      "opal needle clusters (2-6 cm) hide in every groove between ribs.",
        "parts": [
            {"part": "bark", "base": "rm:native_bark('velvetspine', axis='Z')",
             "relief": ("pht:chinese_cedar_bark", 0.3, 1.0),   # stringy fibre ribbons
             "gloss": "S1",
             "features": [("match", "same material as log:velvetspine")]},
            {"part": "spines", "base": "rm:opal", "tint": _rgb(0.86, 0.84, 0.80), "gloss": "S2",
             "features": [("geometry", "needle clusters of 5-12, 2-6 cm, set deep in the grooves "
                                       "so the ribs look soft from 3 m and dangerous from 1 m")]},
            {"part": "wood", "base": "rm:native_wood('velvetspine')", "gloss": "S1"},
            {"part": "leaf", "base": "LEAF_GLASS",
             "tint": [(0.0, _rgb(0.36, 0.25, 0.22)), (0.4, _rgb(0.55, 0.45, 0.48)),
                      (0.75, _rgb(0.42, 0.35, 0.32)), (1.0, _rgb(0.70, 0.66, 0.62))],
             "gloss": "S2",
             "features": [("leaf_shape", "strap leaves 25-40 cm x 3 cm, arching")]},
        ],
        "variants": [
            {"key": "A", "mesh": "SM_FLR_VELVETSPINE", "height_m": 8.0, "seed": 51,
             "shape": "mature column", "role": "harvestable", "build": True},
            {"key": "B", "height_m": 6.0, "seed": 52, "shape": "wind-leaning, thinner",
             "role": "harvestable", "build": False},
            {"key": "C", "height_m": 2.5, "seed": 53, "shape": "juvenile ribbed stem, no crown",
             "role": "dressing", "build": False},
        ],
        "tri_budget": 50000, "tex_res": 2048, "collision": "hull",
        "notes": "",
    },
}

SPECIES.update({
    # ── Mid band: warm rusts, sulfur yellow, teal moss, amber vent glow
    "PLT_MELTPOD_RIND": {
        "mesh": "SM_FLR_MELTPOD_RIND",
        "display": "Meltpod Rind",
        "cpp": "QRFlora_MeltpodRind.cpp",
        "depth": "Mid",
        "approach": "proc_scan",
        "height_m": 1.0,
        "target_height_cm": 100.0,
        "cpp_change": None,
        "canon": "Flat ceramic-looking pods fused to warm rock, with seam lines that part at dusk "
                 "and expose wet gel interiors. Warm beige, ember-orange seams, wet amber gel "
                 "(VB s5, XL). Opal-protein rind like Shardback plate; carbohydrate gel (s7b).",
        "biomes_bible": ["ThermalCracks", "SteamVents"],
        "biomes_profiles": ["BP_ThermalCracks"],
        "sources": ["ph:boulder_01", "pht:rock_boulder_cracked"],
        "scan_node": {"ph:boulder_01": "boulder_01", "size_m": (1.27, 1.83, 1.0),
                      "scan_tris": 66122, "decimate_to": 8000,
                      "note": "same scan as SM_NAT_BOULDER_BASALT; re-toned, pods added"},
        "silhouette": "A warm vent boulder (the boulder_01 scan, 1.0 m, re-toned to vent-stained "
                      "basalt) with 5-7 flat ovoid pods fused to its flanks and top: pods 22-38 cm "
                      "long, 14-24 cm wide, only 7-11 cm high, each welded to the rock by a "
                      "flanged ceramic foot that follows the rock surface. 1-2 pods have their "
                      "seams parted 1-2 cm showing glistening gel.",
        "parts": [
            {"part": "rind", "base": "rm:ceramic_plate", "tint": _rgb(0.74, 0.64, 0.50),
             "relief": ("pht:rock_boulder_cracked", 0.25, 0.3), "gloss": "S2", "coat": (0.5, 0.15),
             "features": [("growth_seams", {"rgb": _rgb(0.85, 0.38, 0.12), "width_mm": (2, 4),
                                            "note": "ember-orange pigment line, NOT emissive"}),
                          ("crazing", "fine hexagonal craze over the rind, darker"),
                          ("edge_tint", {"rgb": _rgb(0.86, 0.78, 0.64), "amount": 0.4})]},
            {"part": "gel", "base": "proc", "tint": [(0.0, _rgb(0.55, 0.28, 0.05)),
                                                     (1.0, _rgb(0.80, 0.52, 0.14))],
             "gloss": "S3", "coat": (1.0, 0.03), "rough": (0.05, 0.1),
             "features": [("wet", {"amount": 1.0}), ("note", "carbohydrate gel, IOR 1.36")]},
            {"part": "rock", "base": "ph:boulder_01", "tint": _rgb(0.20, 0.19, 0.18), "gloss": "S0",
             "features": [("rm_basalt_detail", "rm:basalt groundmass salt + vesicles over the scan relief"),
                          ("vent_stain", {"sulfur": _rgb(0.80, 0.70, 0.26), "chalk": _rgb(0.82, 0.80, 0.74),
                                          "where": "bands and drip fans below the pods; black glaze "
                                                   "(S2) in a 5 cm halo around each pod foot"})]},
        ],
        "variants": [
            {"key": "A", "mesh": "SM_FLR_MELTPOD_RIND", "height_m": 1.0, "seed": 61,
             "shape": "6 pods on the boulder", "role": "harvestable", "build": True},
            {"key": "B", "height_m": 0.5, "seed": 62, "shape": "3 pods on a low crack-lip slab",
             "role": "harvestable", "build": False},
            {"key": "C", "height_m": 0.35, "seed": 63, "shape": "one big pod (45 cm) on a ledge",
             "role": "harvestable", "build": False},
        ],
        "tri_budget": 14000, "tex_res": 1024, "collision": "hull",
        "notes": "Seam opening at dusk is gameplay (bSeamsOpen) -- a later morph target or a second "
                 "mesh can show it; the base mesh has 1-2 pods already parted.",
    },
    "PLT_RESIN_CHIMNEY": {
        "mesh": "SM_FLR_RESIN_CHIMNEY",
        "display": "Resin Chimney",
        "cpp": "QRFlora_ResinChimney.cpp",
        "depth": "Mid",
        "approach": "proc_scan",
        "height_m": 1.4,
        "target_height_cm": 140.0,
        "cpp_change": None,
        "canon": "Stubby chimney stalks that vent warm resin mist and build layered resin collars "
                 "around themselves over time. Tar brown, amber resin, sulfur-yellow accents "
                 "(VB s5, XL). Resin is terpenoid; collars harden in rings (s3.2).",
        "biomes_bible": ["VentRims", "SulfurRock"],
        "biomes_profiles": ["BP_ThermalCracks"],
        "sources": ["pht:palm_bark", "pht:burned_ground_01"],
        "silhouette": "2-4 stout hollow stalks (14-22 cm thick, 0.6-1.4 m) leaning slightly apart "
                      "from a crusted mound, each open at the top in a 6 cm vent throat with a lip. "
                      "Every stalk wears 4-9 stacked resin collars 1.5-4 cm thick: old lower "
                      "collars broad, dull and dark; the newest near the throat bright amber and "
                      "glassy, with drips frozen mid-run.",
        "parts": [
            {"part": "stalk", "base": "pht:palm_bark",                 # coarse fibrous real texture
             "tint": [(0.0, _rgb(0.10, 0.07, 0.045)), (1.0, _rgb(0.22, 0.15, 0.09))],
             "gloss": "S1", "rough": (0.55, 0.8)},
            {"part": "collar_new", "base": "rm:resin(tint=(0.60,0.33,0.07))", "gloss": "S3",
             "features": [("bubbles", "rare trapped gas bubbles"), ("drips", "frozen runs 2-8 cm")]},
            {"part": "collar_old", "base": "rm:resin(tint=(0.30,0.15,0.05))", "gloss": "S2",
             "coat": (0.7, 0.18),
             "features": [("dust", "ash and sulfur dust caught in the top faces")]},
            {"part": "throat", "base": "rm:tar('Pitch')", "gloss": "S3",
             "features": [("soot", "black glaze 3 cm inside the vent")]},
            {"part": "crust_mound", "base": "pht:burned_ground_01", "tint": _rgb(0.16, 0.14, 0.12),
             "gloss": "S0",
             "features": [("sulfur_bloom", {"rgb": _rgb(0.86, 0.78, 0.30), "amount": 0.35,
                                            "note": "powdery native sulfur, matte, in crust cracks"})]},
        ],
        "variants": [
            {"key": "A", "mesh": "SM_FLR_RESIN_CHIMNEY", "height_m": 1.4, "seed": 71,
             "shape": "3 stalks", "role": "harvestable", "build": True},
            {"key": "B", "height_m": 1.1, "seed": 72, "shape": "single stout stalk, heavy collars",
             "role": "harvestable", "build": False},
            {"key": "C", "height_m": 0.6, "seed": 73, "shape": "young cluster, thin collars",
             "role": "harvestable", "build": False},
        ],
        "tri_budget": 12000, "tex_res": 1024, "collision": "hull",
        "notes": "Warm mist is VFX. CollarThickness [0,1] could drive a collar scale in a later pass.",
    },
    "PLT_CINDER_THORN": {
        "mesh": "SM_FLR_CINDER_THORN",
        "display": "Cinder Thorn",
        "cpp": "QRFlora_CinderThorn.cpp",
        "depth": "Mid",
        "approach": "scan_mod",
        "height_m": 0.55,
        "target_height_cm": 120.0,
        "cpp_change": {"TargetHeightCm": 55.0,
                       "why": "the tallest wild_rooibos_bush in the scan is 0.54 m; 120 cm would "
                              "blow it up 2.2x (stems, bark texels and thorns all 2.2x). Canon "
                              "says 'Low black shrub clusters', so the cluster stays at real size"},
        "canon": "Low black shrub clusters with ember-red thorn clusters and tiny ash pods; "
                 "heat-baked and aggressively defensive. Charcoal black, ember red, ash grey "
                 "(VB s5, XL). Thorns are opal-capped needles; red is pigment, not iron.",
        "biomes_bible": ["VentRims", "CraterWalls"],
        "biomes_profiles": ["BP_CraterFloors", "BP_ThermalCracks"],
        "sources": ["ph:wild_rooibos_bush", "pht:burned_ground_01"],
        "scan_node": {"ph:wild_rooibos_bush": ["wild_rooibos_bush_a", "wild_rooibos_bush_b",
                                               "wild_rooibos_bush_c"],
                      "size_m": "a 0.70 x 0.84 x 0.54, b 0.52 x 0.47 x 0.54, c 0.43 x 0.47 x 0.45",
                      "scan_tris": "13151 + 6287 + 4204",
                      "keep_material": "wild_rooibos_bush (opaque stems)",
                      "replace": "materials wild_rooibos_bush_leaves and _twigs are alpha-BLEND "
                                 "cards: delete them and grow geometry thorns / twigs along each "
                                 "card's long axis (same count, same transforms)"},
        "silhouette": "A low cluster ~1.2 m across: three wild_rooibos_bush scans (a, b, c) at real "
                      "size, set 0.3-0.4 m apart with their stems interleaving. Stems become "
                      "charcoal-black heat-baked wood; the needle cards become ember-red geometry "
                      "thorns (8-14 mm, 1.5 mm at the base) in whorls of 5-9 at every node; tiny "
                      "grey ash pods (6-10 mm) bunch at the branch tips. Dead lower stems, "
                      "char-crackled.",
        "parts": [
            {"part": "stems", "base": "ph:wild_rooibos_bush", "tint": _rgb(0.055, 0.05, 0.045),
             "gloss": "S1", "coat": (0.2, 0.3),
             "features": [("char_crackle", "fine alligator crackle, slightly glossy char (S1)")]},
            {"part": "thorns", "base": "proc", "relief": ("ph:wild_rooibos_bush", 0.2, 0.02),
             "tint": [(0.0, _rgb(0.07, 0.03, 0.02)), (0.6, _rgb(0.62, 0.12, 0.05)),
                      (1.0, _rgb(0.80, 0.25, 0.10))],
             "gloss": "S2", "coat": (0.6, 0.1),
             "features": [("tip_cap", "last 2 mm pale opal (S2): the silica cap"),
                          ("note", "geometry cones; the colour ramp runs base to tip")]},
            {"part": "ash_pods", "base": "proc", "relief": ("pht:burned_ground_01", 0.4, 0.05),
             "tint": _rgb(0.55, 0.53, 0.50), "gloss": "S0", "rough": (0.85, 0.95)},
        ],
        "variants": [
            {"key": "A", "mesh": "SM_FLR_CINDER_THORN", "height_m": 0.55, "seed": 81,
             "shape": "cluster of nodes a + b + c", "role": "harvestable", "build": True},
            {"key": "B", "height_m": 0.54, "seed": 82, "shape": "single bush (node a)",
             "role": "harvestable", "build": False},
            {"key": "C", "height_m": 0.45, "seed": 83, "shape": "sprawling c + d + e, 1.4 m wide, "
             "half dead", "role": "harvestable", "build": False},
        ],
        "tri_budget": 20000, "tex_res": 1024, "collision": "none",
        "notes": "Nodes d and e are left for SM_NAT_SHRUB_DRY. Thorns are opaque geometry "
                 "(the masters have no alpha).",
    },
    "TRE_SLAGROOT": {
        "mesh": "SM_FLR_SLAGROOT",
        "display": "Slagroot",
        "cpp": "QRFlora_SlagrootTree.cpp",
        "depth": "Mid",
        "approach": "proc_scan",
        "height_m": 7.0,
        "target_height_cm": 700.0,
        "cpp_change": None,
        "canon": "Squat heat-scarred tree with a fused root pedestal and dark bark crazed by "
                 "thermal stress; smells faintly mineral. Dark brown, black, rust orange (VB s5, "
                 "ENC TRE-02, XL). Rootwood iron-stained by goethite (s3.2).",
        "biomes_bible": ["ThermalCracks", "CraterFloors"],
        "biomes_profiles": ["BP_CraterFloors", "BP_ThermalCracks"],
        "sources": ["pht:pine_bark", "ph:tree_stump_01", "ph:anthurium_botany_01"],
        "silhouette": "A fused root pedestal 2.2 m wide and 1 m high -- roots merged into a flared, "
                      "knuckled mass gripping a basalt block -- a short massive trunk (0.65 m) to "
                      "2.6 m, then limbs fanning out into a dense flat-topped umbrella crown 7 m "
                      "wide (dragon's-blood-tree silhouette: real arid architecture). Squat, "
                      "heavy, wider than tall.",
        "parts": [
            {"part": "bark", "base": "rm:native_bark('slagroot', axis='Z')",
             "relief": ("pht:pine_bark", 0.35, 1.0),       # blocky real plates under the crazing
             "gloss": "S2",
             "features": [("match", "same material as log:slagroot"),
                          ("heat_scar", "sooty black patches with rust bleed on the pedestal")]},
            {"part": "pedestal", "base": "rm:native_bark('slagroot', axis='Z')",
             "relief": ("ph:tree_stump_01", 0.6, 1.0),     # real root-flare geometry detail
             "gloss": "S2",
             "features": [("rust", {"rgb": _rgb(0.46, 0.20, 0.07), "where": "cracks and soil line"})]},
            {"part": "wood", "base": "rm:native_wood('slagroot')", "gloss": "S1"},
            {"part": "leaf", "base": "LEAF_GLASS",
             "tint": [(0.0, _rgb(0.32, 0.20, 0.12)), (0.4, _rgb(0.24, 0.22, 0.12)),
                      (0.75, _rgb(0.42, 0.27, 0.12)), (1.0, _rgb(0.18, 0.15, 0.10))],
             "gloss": "S2",
             "features": [("leaf_shape", "thick leathery obovate 5-8 cm, tight rosettes at twig ends")]},
        ],
        "variants": [
            {"key": "A", "mesh": "SM_FLR_SLAGROOT", "height_m": 7.0, "seed": 91,
             "shape": "mature umbrella", "role": "harvestable", "build": True},
            {"key": "B", "height_m": 4.5, "seed": 92, "shape": "young, crown 4 m",
             "role": "harvestable", "build": False},
            {"key": "D", "height_m": 5.0, "seed": 93, "shape": "fire-killed snag: pedestal + bare "
             "limbs", "role": "dressing", "build": False},
        ],
        "tri_budget": 60000, "tex_res": 2048, "collision": "hull",
        "notes": "Optionally graft the tree_stump_01 scan (x1.4) as the pedestal mesh itself; "
                 "otherwise model it and use the scan only as relief.",
    },
    "PLT_MAWCAP_BLOOM": {
        "mesh": "SM_FLR_MAWCAP_BLOOM",
        "display": "Mawcap Bloom",
        "cpp": "QRFlora_MawcapBloom.cpp",
        "depth": "Mid",
        "approach": "proc_scan",
        "height_m": 0.9,
        "target_height_cm": 90.0,
        "cpp_change": None,
        "canon": "Heavy stalk fungus with a lip-like cap aperture; coughs thick spore bursts when "
                 "disturbed. Rot green, fleshy beige, bruised purple underside (VB s5, XL). Fungal "
                 "tissue is chitin and protein: no glass.",
        "biomes_bible": ["WetBasins", "ShadowFens"],
        "biomes_profiles": ["BP_WetBasins", "BP_ShallowFens"],
        "sources": ["acg:Leather037", "pht:brown_mud_03"],
        "silhouette": "One heavy stalk (15-18 cm thick, bulbous foot with rhizomorph cords into "
                      "the mud) carrying a 45 cm domed cap whose crown is a puckered lip-mouth "
                      "(iris, 7 folds, 12 cm, slightly parted); 2-4 small bud caps (12-15 cm, "
                      "exactly the SM_FOD_MAWCAP_CAP form) sprouting from the stalk foot -- the "
                      "harvest. A pale ochre spore dusting fans out around the mouth.",
        "parts": [
            {"part": "cap_top", "base": "item:mawcap_top", "relief": ("acg:Leather037", 0.25, 0.08),
             "gloss": "S1", "features": [("rings", "concentric growth rings, 2-4 cm apart")]},
            {"part": "lips", "base": "item:mawcap_lip", "gloss": "S2"},
            {"part": "under", "base": "item:mawcap_under", "gloss": "S0"},
            {"part": "stalk", "base": "item:mawcap_stalk", "relief": ("acg:Leather037", 0.3, 0.1),
             "gloss": "S1"},
            {"part": "spore_dust", "base": "proc", "tint": _rgb(0.70, 0.60, 0.38), "gloss": "S0",
             "features": [("where", "fan on the cap top and a ring on the mud")]},
            {"part": "mud", "base": "pht:brown_mud_03", "tint": _rgb(0.07, 0.065, 0.06),
             "gloss": "S0", "rough": (0.2, 0.45), "features": [("wet", {"amount": 0.8})]},
        ],
        "variants": [
            {"key": "A", "mesh": "SM_FLR_MAWCAP_BLOOM", "height_m": 0.9, "seed": 101,
             "shape": "one bloom + 3 buds", "role": "harvestable", "build": True},
            {"key": "B", "height_m": 0.6, "seed": 102, "shape": "cluster of three blooms",
             "role": "harvestable", "build": False},
            {"key": "P", "height_m": 1.1, "seed": 103, "shape": "PLT_MAWCAP_BLOOM_PRIME (elite): "
             "thicker, wetter, heavy concentric flesh rings, sick green / bruise purple",
             "role": "harvestable", "build": False},
        ],
        "tri_budget": 12000, "tex_res": 1024, "collision": "none",
        "notes": "Reuse IT.mat('mawcap_*') so the plant and the harvested cap are one organism. "
                 "The lip-mouth comes from IT.mushroom(): pucker() is nested inside it, so either "
                 "build the bud caps by calling IT.mushroom() and copying its cap, or copy the "
                 "pucker() logic into the flora builder (do not edit the items builder).",
    },
    "PLT_IRONBRINE_CUPS": {
        "mesh": "SM_FLR_IRONBRINE_CUPS",
        "display": "Ironbrine Cups",
        "cpp": "QRFlora_IronbrineCups.cpp",
        "depth": "Mid",
        "approach": "proc_scan",
        "height_m": 0.6,
        "target_height_cm": 60.0,
        "cpp_change": None,
        "canon": "Cup-shaped saline growths that collect rust-coloured mineral brine; rims gleam "
                 "with wet salt crystals and drip slowly. Oxide red, brine green, white salt bloom "
                 "(VB s5, XL). Fe3+ sulfate brine with alum / epsomite rim crystals (s7b). "
                 "Earth-mass moon: drips fall at 1 g (ignore VB 'low gravity').",
        "biomes_bible": ["WetBasins", "IronBasalt"],
        "biomes_profiles": ["BP_WetBasins"],
        "sources": ["pht:rust_coarse_01", "pht:dark_rock_02", "pht:brown_mud_03"],
        "silhouette": "A clump of 5-9 thick-walled cups (lathe; 12-35 cm across, 10-45 cm tall, "
                      "walls 1-2 cm, flared rims) packed together on a wet black silt / basalt "
                      "base, each filled 70-85 % with brine. Rust streaks run down the outer walls "
                      "from every rim; a few drops hang under the lowest rims.",
        "parts": [
            {"part": "cup_wall", "base": "proc", "relief": ("pht:dark_rock_02", 0.25, 0.25),
             "tint": _rgb(0.55, 0.50, 0.45), "gloss": "S2", "coat": (0.45, 0.15),
             "features": [("rust_streaks", {"scan": "pht:rust_coarse_01", "rgb": _rgb(0.48, 0.18, 0.08),
                                             "where": "vertical drip streaks from the rim"}),
                          ("goethite", "rm:goethite on the stain bands (metal 0)")]},
            {"part": "brine", "base": "proc",
             "tint": [(0.0, _rgb(0.55, 0.28, 0.08)), (1.0, _rgb(0.42, 0.45, 0.22))],
             "gloss": "S3", "rough": (0.02, 0.04),
             "features": [("note", "deep rust where the cup is deep, brine green at the meniscus; "
                                   "IOR 1.36; same build as qr_build_photoreal_materials._liquid")]},
            {"part": "salt_rim", "base": "rm:evaporite(kind='alum')", "gloss": "S2",
             "features": [("crystals", "octahedral alum + fibrous epsomite beads 1-4 mm on rims, "
                                       "wet sparkle"), ("drips", "4-8 hanging drops, S3")]},
            {"part": "base", "base": "pht:brown_mud_03", "tint": _rgb(0.08, 0.07, 0.065),
             "gloss": "S0", "rough": (0.2, 0.4), "features": [("wet", {"amount": 0.9})]},
        ],
        "variants": [
            {"key": "A", "mesh": "SM_FLR_IRONBRINE_CUPS", "height_m": 0.6, "seed": 111,
             "shape": "7 cups", "role": "harvestable", "build": True},
            {"key": "B", "height_m": 0.35, "seed": 112, "shape": "3 cups on an iron-basalt stone",
             "role": "harvestable", "build": False},
            {"key": "C", "height_m": 0.45, "seed": 113, "shape": "single great cup with satellites",
             "role": "harvestable", "build": False},
        ],
        "tri_budget": 10000, "tex_res": 1024, "collision": "none",
        "notes": "",
    },
    "PLT_BlackstemReed": {
        "mesh": "SM_FLR_BLACKSTEM_REED",
        "display": "Blackstem Reed",
        "cpp": "QRFlora_BlackstemReed.cpp",
        "depth": "Mid",
        "approach": "proc_scan",
        "height_m": 1.4,
        "target_height_cm": 140.0,
        "cpp_change": None,
        "canon": "Project species (DT_Species_Flora): basic fibre / thatch reed of riverbank and "
                 "marsh edge, edible pith. Built on a real silica plant: scouring rush "
                 "(Equisetum hyemale) -- up to ~25 % silica by dry weight (s1 precedent table).",
        "biomes_bible": [],
        "biomes_profiles": ["BP_WetBasins", "BP_ShallowFens"],
        "sources": ["ph:grass_medium_02", "pht:brown_mud_03", "acg:Leather037"],
        "silhouette": "A dense stand 0.6 m across of 50-70 straight hollow jointed stems (6-12 mm), "
                      "1.0-1.4 m, unbranched; 18-30 fine longitudinal ridges; a pale sheath band "
                      "with a black rim at every node (6-10 cm apart); a few stems tipped by small "
                      "dark cones. Old stems snapped and bleached at the edges.",
        "parts": [
            {"part": "stem", "base": "proc", "relief": ("ph:grass_medium_02", 0.35, 0.15),
             "tint": [(0.0, _rgb(0.04, 0.05, 0.045)), (1.0, _rgb(0.10, 0.13, 0.10))],
             "gloss": "S2", "coat": (0.5, 0.15), "rough": (0.35, 0.5),
             "features": [("ridges", "18-30 ridges in the normal"),
                          ("node_bands", {"rgb": _rgb(0.62, 0.60, 0.55), "rim": _rgb(0.03, 0.03, 0.03),
                                          "height_mm": (4, 7)}),
                          ("sparkle", {"cell_m": 0.0005, "density": 0.06})]},
            {"part": "cone", "base": "proc", "relief": ("acg:Leather037", 0.3, 0.03),
             "tint": _rgb(0.12, 0.10, 0.07), "gloss": "S1"},
            {"part": "dead_stem", "base": "proc", "relief": ("ph:grass_medium_02", 0.4, 0.15),
             "tint": _rgb(0.52, 0.50, 0.44), "gloss": "S1"},
            {"part": "silt", "base": "pht:brown_mud_03", "tint": _rgb(0.07, 0.065, 0.06),
             "gloss": "S0", "rough": (0.15, 0.35), "features": [("wet", {"amount": 1.0})]},
        ],
        "variants": [
            {"key": "A", "mesh": "SM_FLR_BLACKSTEM_REED", "height_m": 1.4, "seed": 121,
             "shape": "dense stand", "role": "harvestable", "build": True},
            {"key": "B", "height_m": 0.9, "seed": 122, "shape": "sparse young stand",
             "role": "harvestable", "build": False},
            {"key": "C", "height_m": 1.2, "seed": 123, "shape": "half-dead, many bleached stems",
             "role": "harvestable", "build": False},
        ],
        "tri_budget": 16000, "tex_res": 1024, "collision": "none",
        "notes": "Clearly distinct from Spiral Reed: straight, black, jointed, no glow.",
    },
    "PLT_NULLMINT_NODES": {
        "mesh": "SM_FLR_NULLMINT_NODES",
        "display": "Nullmint Nodes",
        "cpp": "QRFlora_NullmintNodes.cpp",
        "depth": "Mid",
        "approach": "proc_scan",
        "height_m": 0.18,
        "target_height_cm": 80.0,
        "cpp_change": {"TargetWidthCm": 100.0,
                       "why": "a moss mat is flat: scaling it to 80 cm HEIGHT would make it 5 m "
                              "wide; width-scaling keeps it at real size"},
        "canon": "Pebble-like nodules embedded in dark moss mats; crushing releases a clear "
                 "cooling vapour. Black moss, pale mint vapour, grey nodules (VB s5, XL).",
        "biomes_bible": ["MossFields", "ColdBasins"],
        "biomes_profiles": ["BP_MossFields", "BP_ColdBasins"],
        "sources": ["acg:Moss001", "pht:clean_pebbles"],
        "silhouette": "A low cushion mat ~1.0 x 0.8 m, 10-18 cm high: 4-6 merged domes whose "
                      "surface is displaced by the Moss001 scan's height map (real moss relief, "
                      "~8k tris), edges tucked below z = 0; 10-16 grey pebble-like nodules "
                      "(3-6 cm, knobbly ovoids) half sunk into it in a loose cluster.",
        "parts": [
            {"part": "moss", "base": "acg:Moss001", "tint": _rgb(0.05, 0.065, 0.045), "gloss": "S0",
             "rough": (0.8, 0.95),
             "features": [("match", "same hue as item:moss (SM_FOD_NULLMINT_NODE bed)"),
                          ("displace", "Moss001 displacement, 6-10 mm, before the bake"),
                          ("tips", "sparse paler tips 0.09,0.11,0.08")]},
            {"part": "nodule", "base": "item:mint_node", "relief": ("pht:clean_pebbles", 0.4, 0.06),
             "gloss": "S1", "coat": (0.35, 0.25),
             "features": [("sparkle", {"cell_m": 0.0012, "density": 0.05})]},
        ],
        "variants": [
            {"key": "A", "mesh": "SM_FLR_NULLMINT_NODES", "height_m": 0.18, "width_m": 1.0,
             "seed": 131, "shape": "12 nodules", "role": "harvestable", "build": True},
            {"key": "B", "height_m": 0.12, "width_m": 0.6, "seed": 132, "shape": "6 nodules",
             "role": "harvestable", "build": False},
            {"key": "C", "height_m": 0.15, "width_m": 1.0, "seed": 133,
             "shape": "ColdBasins: hoarfrost needles on the moss tips", "role": "harvestable",
             "build": False},
        ],
        "tri_budget": 9000, "tex_res": 1024, "collision": "none",
        "notes": "The only species whose C++ size must change (TargetWidthCm).",
    },
    "PLT_RustcapFungus": {
        "mesh": "SM_FLR_RUSTCAP_FUNGUS",
        "display": "Rustcap Fungus",
        "cpp": "QRFlora_RustcapFungus.cpp",
        "depth": "Mid",
        "approach": "scan_mod",
        "height_m": 0.7,
        "target_height_cm": 70.0,
        "cpp_change": None,
        "canon": "Project species (DT_Species_Flora): food / medicine / risk fungus on rotting "
                 "logs, damp caves, old wood. Cap colour matches item:rustcap (the stew pieces). "
                 "Toxic variants look identical (ENC s4.1: no colour-coded danger).",
        "biomes_bible": [],
        "biomes_profiles": ["BP_MossFields", "BP_CanyonWebs"],
        "sources": ["ph:tree_stump_02", "acg:Leather037"],
        "scan_node": {"ph:tree_stump_02": "tree_stump_02", "size_m": (1.52, 1.39, 0.52),
                      "scan_tris": 62345, "decimate_to": 10000},
        "silhouette": "A rotting Smokebark stump (the tree_stump_02 scan, 0.52 m, re-materialled: "
                      "grey furrowed bark half sloughed, soft dark punky wood at the top) carrying "
                      "12-25 rust caps in overlapping tiers, 4-14 cm across, convex with paler "
                      "margins and cream-ochre gills; the biggest at the top lift it to 0.7 m.",
        "parts": [
            {"part": "stump_bark", "base": "ph:tree_stump_02",
             "tint": [(0.0, _rgb(0.12, 0.115, 0.11)), (1.0, _rgb(0.36, 0.35, 0.34))],
             "gloss": "S0", "features": [("match", "Smokebark bark dye; moss and rot in the "
                                                   "furrows")]},
            {"part": "rot_wood", "base": "ph:tree_stump_02", "tint": _rgb(0.16, 0.11, 0.07),
             "gloss": "S0", "rough": (0.7, 0.9)},
            {"part": "cap", "base": "item:rustcap", "relief": ("acg:Leather037", 0.2, 0.06),
             "gloss": "S1", "coat": (0.15, 0.3),
             "features": [("margin", "paler 8 mm rim 0.50,0.26,0.12"), ("wet", {"amount": 0.3})]},
            {"part": "gills", "base": "proc", "tint": _rgb(0.70, 0.60, 0.42), "gloss": "S0",
             "features": [("gills", "radial lamellae in the normal map")]},
        ],
        "variants": [
            {"key": "A", "mesh": "SM_FLR_RUSTCAP_FUNGUS", "height_m": 0.7, "seed": 141,
             "shape": "stump with tiers", "role": "harvestable", "build": True},
            {"key": "B", "height_m": 0.35, "seed": 142, "shape": "caps along a fallen log section",
             "role": "harvestable", "build": False},
            {"key": "C", "height_m": 0.3, "seed": 143, "shape": "cave cluster on a wet rock",
             "role": "harvestable", "build": False},
        ],
        "tri_budget": 14000, "tex_res": 1024, "collision": "hull",
        "notes": "",
    },
    "PLT_SourLanternBerry": {
        "mesh": "SM_FLR_SOUR_LANTERN_BERRY",
        "display": "Sour Lantern Berry",
        "cpp": "QRFlora_SourLanternBerry.cpp",
        "depth": "Mid",
        "approach": "scan_mod",
        "height_m": 1.5,
        "target_height_cm": 150.0,
        "cpp_change": None,
        "canon": "Project species (DT_Species_Flora): early food shrub with a ripeness risk, forest "
                 "edge / shaded clearing. The canon leaf rule (stained glass) gets its clearest "
                 "showcase here; the berries ride in papery lantern husks (Physalis precedent).",
        "biomes_bible": [],
        "biomes_profiles": ["BP_MossFields", "BP_RidgeShadows"],
        "sources": ["ph:searsia_lucida", "ph:anthurium_botany_01"],
        "scan_node": {"ph:searsia_lucida": "searsia_lucida_d_LOD0",
                      "size_m": (1.10, 0.95, 1.42), "scan_tris": 56320, "scale": 1.056,
                      "keep_material": "searsia_lucida (opaque branches)",
                      "replace": "searsia_lucida_leaves / _twigs are alpha-BLEND cards: delete "
                                 "them; grow geometry twigs along each card's axis and LEAF_GLASS "
                                 "leaves (3-5 cm) at the card's leaf positions",
                      "why": "node d is the one nearest the C++ 150 cm; x1.056 is natural "
                             "variation (node e, 1.02 m, is variant B)"},
        "silhouette": "A searsia_lucida scan (a dense, rounded shrub, node d) at real size: its "
                      "branching kept, its leaves re-made as stained-glass leaves; 25-40 hanging "
                      "five-ribbed lantern husks (4-6 cm, inflated, papery membrane veined with "
                      "opal) each holding one 1.5-2 cm translucent berry, a few husks split.",
        "parts": [
            {"part": "stems", "base": "ph:searsia_lucida", "tint": _rgb(0.25, 0.22, 0.19),
             "gloss": "S1"},
            {"part": "leaf", "base": "LEAF_GLASS",
             "tint": [(0.0, _rgb(0.30, 0.38, 0.26)), (0.4, _rgb(0.42, 0.44, 0.28)),
                      (0.75, _rgb(0.55, 0.45, 0.22)), (1.0, _rgb(0.25, 0.32, 0.30))],
             "gloss": "S2",
             "features": [("geometry", "keep the scan's leaf placement; swap leaf material")]},
            {"part": "husk", "base": "rm:membrane", "tint": _rgb(0.78, 0.66, 0.42), "gloss": "S1",
             "features": [("veins", "5 main ribs + net, opal, slightly glossier"),
                          ("note", "unripe state = 0.55,0.62,0.40 husk (later swap)")]},
            {"part": "berry", "base": "proc", "tint": _rgb(0.86, 0.48, 0.14), "gloss": "S2",
             "coat": (0.8, 0.08), "features": [("note", "no emissive: the name is the husk shape")]},
        ],
        "variants": [
            {"key": "A", "mesh": "SM_FLR_SOUR_LANTERN_BERRY", "height_m": 1.5, "seed": 151,
             "shape": "laden, 35 lanterns", "role": "harvestable", "build": True},
            {"key": "B", "height_m": 1.0, "seed": 152, "shape": "smaller searsia variant, 12 lanterns",
             "role": "harvestable", "build": False},
            {"key": "C", "height_m": 1.5, "seed": 151, "shape": "unripe husk colours (ripeness swap)",
             "role": "harvestable", "build": False},
        ],
        "tri_budget": 30000, "tex_res": 1024, "collision": "none",
        "notes": "Leaves are geometry (Nanite on); the scan's own leaf cards are discarded.",
    },

    # ── Deep band: wet obsidian, magnetic red, bruise violet, cold blue
    "PLT_FERRIC_BLOOM": {
        "mesh": "SM_FLR_FERRIC_BLOOM",
        "display": "Ferric Bloom",
        "cpp": "QRFlora_FerricBloom.cpp",
        "depth": "Deep",
        "approach": "proc_scan",
        "height_m": 0.9,
        "target_height_cm": 90.0,
        "cpp_change": {"streamer_yaw": "AQRResourceStreamer gives every flora a random yaw "
                                       "(FRandRange 0-360). For AQRFlora_FerricBloom use one field "
                                       "yaw per tile (from the tile seed) +/- 15 deg instead",
                       "why": "the mesh tilts every bloom toward +X; a random yaw per plant "
                              "destroys the canon 'orient toward local fields' read"},
        "canon": "Metallic petal forms with a dull red magnetic sheen that subtly orient toward "
                 "local fields. Dark iron red, gunmetal, black stems (VB s5, XL). Petals are thin "
                 "magnetite-goethite laminae on cellulose; the dust needs a NonSparkTool (s7b).",
        "biomes_bible": ["IronBasalt", "MagneticRidges"],
        "biomes_profiles": ["BP_MagneticRidges"],
        "sources": ["pht:rust_coarse_01", "pht:red_mud_stones", "ph:grass_medium_02",
                    "ph:anthurium_botany_01"],
        "silhouette": "3-5 wiry black stems (1-1.5 cm) from a rosette of narrow gunmetal leaves, "
                      "each ending in a cupped bloom of 6-9 rigid petals (12-20 cm long, 1.5 mm "
                      "thick, gently curved). Every bloom axis tilts ~25 deg toward the SAME "
                      "direction (+X, the local field) -- a whole patch faces one way like "
                      "compass needles.",
        "parts": [
            {"part": "petal", "base": "rm:goethite", "relief": ("pht:rust_coarse_01", 0.3, 0.1),
             "tint": _rgb(0.36, 0.13, 0.08), "gloss": "S2", "coat": (0.4, 0.25),
             "features": [("magnetite_lamina", {"material": "rm:magnetite", "metal": 1.0,
                                                "where": "petal margins (3-5 mm) and fine "
                                                         "parallel laminae lines"}),
                          ("lamination", "growth banding parallel to the petal edge")]},
            {"part": "stem", "base": "proc", "relief": ("ph:grass_medium_02", 0.3, 0.1),
             "tint": _rgb(0.04, 0.04, 0.04), "gloss": "S1"},
            {"part": "leaf", "base": "LEAF_GLASS",
             "tint": [(0.0, _rgb(0.22, 0.23, 0.25)), (0.5, _rgb(0.30, 0.16, 0.12)),
                      (1.0, _rgb(0.18, 0.18, 0.20))], "gloss": "S2",
             "features": [("leaf_shape", "narrow 15-25 cm rosette leaves")]},
            {"part": "soil", "base": "pht:red_mud_stones", "tint": _rgb(0.24, 0.12, 0.08),
             "gloss": "S0", "features": [("iron_flecks", {"density": 0.08})]},
        ],
        "variants": [
            {"key": "A", "mesh": "SM_FLR_FERRIC_BLOOM", "height_m": 0.9, "seed": 161,
             "shape": "4 blooms", "role": "harvestable", "build": True},
            {"key": "B", "height_m": 0.6, "seed": 162, "shape": "single bloom",
             "role": "harvestable", "build": False},
            {"key": "C", "height_m": 0.4, "seed": 163, "shape": "closed buds",
             "role": "harvestable", "build": False},
        ],
        "tri_budget": 9000, "tex_res": 1024, "collision": "none",
        "notes": "Keep +X as the field direction in every variant. The actors come from the "
                 "resource streamer, not a scatter palette, so the yaw rule is the cpp_change.",
    },
    "TRE_ASTERBARK": {
        "mesh": "SM_FLR_ASTERBARK",
        "display": "Asterbark",
        "cpp": "QRFlora_AsterbarkTree.cpp",
        "depth": "Deep",
        "approach": "proc_scan",
        "height_m": 9.0,
        "target_height_cm": 900.0,
        "cpp_change": None,
        "canon": "Dark hardwood tree with star-like mineral flecks in its bark that glitter under "
                 "moving light; reads rare and valuable. Black-brown, silver sparkle, iron-red "
                 "undertones (VB s5, ENC TRE-04, XL). Flecks are specular haematite (s3.2).",
        "biomes_bible": ["MagneticRidges", "HighRims"],
        "biomes_profiles": ["BP_MagneticRidges", "BP_HighRims"],
        "sources": ["pht:japanese_hackberry_bark", "ph:anthurium_botany_01"],
        "silhouette": "A stout wind-shaped hardwood: trunk 0.55 m, short (2 m) before it splits "
                      "into 3-4 heavy twisting limbs; irregular, sparse crown 6.5 m wide, leaning "
                      "away from the prevailing wind. Deeply fissured black-brown bark.",
        "parts": [
            {"part": "bark", "base": "rm:native_bark('asterbark', axis='Z')",
             "relief": ("pht:japanese_hackberry_bark", 0.35, 1.0),
             "gloss": "S1",
             "features": [("match", "same material as log:asterbark"),
                          ("flecks", "specular haematite stars already in rm:native_bark")]},
            {"part": "wood", "base": "rm:native_wood('asterbark')", "gloss": "S1"},
            {"part": "leaf", "base": "LEAF_GLASS",
             "tint": [(0.0, _rgb(0.22, 0.23, 0.25)), (0.35, _rgb(0.38, 0.12, 0.08)),
                      (0.7, _rgb(0.24, 0.17, 0.30)), (1.0, _rgb(0.14, 0.12, 0.12))],
             "gloss": "S2",
             "features": [("leaf_shape", "small elliptic 4-7 cm, stiff, dense on short shoots")]},
        ],
        "variants": [
            {"key": "A", "mesh": "SM_FLR_ASTERBARK", "height_m": 9.0, "seed": 171,
             "shape": "mature", "role": "harvestable", "build": True},
            {"key": "B", "height_m": 6.0, "seed": 172, "shape": "wind-bent HighRims form",
             "role": "harvestable", "build": False},
            {"key": "C", "height_m": 3.0, "seed": 173, "shape": "stunted krummholz",
             "role": "dressing", "build": False},
        ],
        "tri_budget": 60000, "tex_res": 2048, "collision": "hull",
        "notes": "",
    },
})


# ─── Ground cover (non-harvestable dressing) ─────────────────────────
# What makes ground read as ground at 1-30 m: low clumps, moss, lichen,
# pebbles, litter, deadfall. All scan-based where Earth has a real
# analogue (grasses and horsetails ARE silica plants; succulent bladder
# cells really glitter), procedural on scanned textures where it has none.

COVER = {
    "SM_NAT_WINDGRASS": {
        "display": "Wind-combed grass growth",
        "role": "ground cover", "approach": "proc_scan", "folder": FOLDER_FLORA,
        "canon": "WindPlains: 'low grass-like alien growths bend in parallel bands' (VB s3); "
                 "surface palette 'dry muted reeds' (VB s2). Grass blades are phytolith-rich on "
                 "Earth too -- the Rift form only has more silica.",
        "sources": ["ph:grass_medium_02"],
        "height_m": 0.4,
        "silhouette": "A tuft 0.35 m across of 60-90 blade ribbons (3-6 mm wide, 0.15-0.40 m, the "
                      "size range of the grass_medium_02 tufts), all combed 25-40 deg toward +X so "
                      "scattered tufts line up into parallel wind bands; outer blades dry and kinked.",
        "scan_node": {"texture_only": "ph:grass_medium_02",
                      "why": "its 5 tufts (0.16-0.40 m, 0.7-2.5k tris) are alpha-BLEND blade cards; "
                             "the masters are opaque, so blades are real ribbon geometry and each "
                             "blade's UV strip is mapped onto one blade of the scan's atlas"},
        "parts": [
            {"part": "blades", "base": "ph:grass_medium_02",
             "tint": [(0.0, _rgb(0.30, 0.31, 0.28)), (0.4, _rgb(0.48, 0.45, 0.36)),
                      (0.75, _rgb(0.56, 0.52, 0.40)), (1.0, _rgb(0.40, 0.48, 0.46))],
             "gloss": "S1", "coat": (0.2, 0.3),
             "features": [("silica_edge", "blade margins 0.5 mm paler, glossier"),
                          ("teal_cast", "10 % of blades soft teal 0.40,0.48,0.46")]},
        ],
        "biomes": ["BP_WindPlains", "BP_BasaltShelf", "BP_CraterFloors", "BP_MeltlineEdges"],
        "tri_budget": 9000, "tex_res": 1024, "collision": "none",
        "notes": "Use random_yaw OFF (or +-20 deg) so the combing stays parallel "
                 "(FIXED_YAW_MESHES). Same blade builder as Spiral Reed's stalks.",
    },
    "SM_NAT_MOSS_DARK": {
        "display": "Black-green moss cushion",
        "role": "ground cover", "approach": "proc_scan", "folder": FOLDER_FLORA,
        "canon": "MossFields: 'low spongey expanses of dark moss, nodule growths'; deep "
                 "green-black (VB s3).",
        "sources": ["acg:Moss001"],
        "height_m": 0.14,
        "silhouette": "A spongy cushion 0.8 x 0.6 m, 0.14 m high: 3-5 merged domes displaced by the "
                      "Moss001 height map (6-10 mm of real moss relief), edges tucked below z = 0. "
                      "(Poly Haven moss_01 is 1-4 cm alpha-BLEND sprig cards, not a cushion.)",
        "parts": [
            {"part": "moss", "base": "acg:Moss001", "tint": _rgb(0.06, 0.08, 0.055), "gloss": "S0",
             "rough": (0.8, 0.95), "features": [("tips", "paler mineral-grey tips 0.20,0.23,0.21")]},
        ],
        "biomes": ["BP_MossFields", "BP_WetBasins", "BP_ColdBasins", "BP_ShallowFens"],
        "tri_budget": 6000, "tex_res": 1024, "collision": "none",
        "notes": "Same build as the Nullmint bed, darker and without nodules. Mask the scan's "
                 "few needle-litter specks to moss colour.",
    },
    "SM_NAT_MOSS_TEAL": {
        "display": "Teal moss mat",
        "role": "ground cover", "approach": "proc_scan", "folder": FOLDER_FLORA,
        "canon": "Mid-depth 'teal moss' (VB s2 colour script); MeltlineEdges 'damp teal'; "
                 "CanyonWebs 'damp green'.",
        "sources": ["acg:Moss001"],
        "height_m": 0.06,
        "silhouette": "A thin creeping mat 1.2 x 0.7 m, 3-6 cm high, irregular lobed outline, "
                      "displaced by the Moss001 height map; drapes over a ground edge.",
        "parts": [
            {"part": "moss", "base": "acg:Moss001",
             "tint": [(0.0, _rgb(0.10, 0.20, 0.19)), (1.0, _rgb(0.22, 0.36, 0.33))],
             "gloss": "S0", "rough": (0.7, 0.9), "features": [("wet", {"amount": 0.35})]},
        ],
        "biomes": ["BP_MeltlineEdges", "BP_ShallowFens", "BP_CanyonWebs",
                   "BP_WetBasins", "BP_MossFields"],
        "tri_budget": 6000, "tex_res": 1024, "collision": "none",
        "notes": "",
    },
    "SM_NAT_CRYSTAL_LICHEN": {
        "display": "Crystal Lichen on rock",
        "role": "ground cover", "approach": "proc_scan", "folder": FOLDER_FLORA,
        "canon": "Crystal Lichen (VB s5, IceCaves / HighRims): angular crystalline plates that look "
                 "like mineral growth until gel beads form at the edges. Blue-white, clear crystal, "
                 "cold grey rock (XL). Opal laid down from a silica-gel front (s7b).",
        "sources": ["ph:moon_rock_04"],
        "height_m": 0.25,
        "silhouette": "A cold-grey rock chip (moon_rock_04 scan, ~0.18 m) encrusted on its upper "
                      "faces with overlapping angular plates 2-15 mm, stepped like frost feathers; "
                      "tiny clear gel beads (0.5-1.5 mm) along the plate edges.",
        "parts": [
            {"part": "rock", "base": "ph:moon_rock_04", "tint": _rgb(0.34, 0.35, 0.36), "gloss": "S0"},
            {"part": "plates", "base": "rm:opal", "tint": _rgb(0.80, 0.86, 0.90), "gloss": "S3",
             "features": [("edge_tint", {"rgb": _rgb(0.92, 0.96, 0.98), "amount": 0.5})]},
            {"part": "gel_beads", "base": "proc", "tint": _rgb(0.85, 0.90, 0.92), "gloss": "S3",
             "coat": (1.0, 0.02), "features": [("wet", {"amount": 1.0})]},
        ],
        "biomes": ["BP_HighRims", "BP_ColdBasins"],
        "tri_budget": 5000, "tex_res": 1024, "collision": "none",
        "notes": "No emissive: the cold sparkle is specular (s6).",
    },
    "SM_NAT_KNIFELEAF_FAN": {
        "display": "Knifeleaf Fan",
        "role": "hazard dressing", "approach": "proc_scan", "folder": FOLDER_FLORA,
        "canon": "Knifeleaf Fan (VB s5, GlassDunes / WindCuts): radial fans of rigid translucent "
                 "leaves with silica-sharp edges, 'a hazard sign made out of foliage'. Clear smoky "
                 "glass, silver edge light (XL). The one canon clear silica (s7b).",
        "sources": ["ph:anthurium_botany_01", "pht:dark_rock"],
        "height_m": 0.65,
        "silhouette": "9-15 stiff blade leaves (30-60 cm, 4-6 cm wide, 2 mm thick, pointed) "
                      "radiating from a buried crown like an open hand of knives; continuous opal "
                      "band 1-2 mm along both margins.",
        "parts": [
            {"part": "blade", "base": "rm:smoked_glass", "tint": _rgb(0.30, 0.31, 0.32),
             "gloss": "S3", "relief": ("ph:anthurium_botany_01", 0.2, 0.2),
             "features": [("venation", "faint parallel veins from the scan"),
                          ("edge_band", {"rgb": _rgb(0.82, 0.84, 0.86), "width_mm": (1, 2)})]},
            {"part": "crown", "base": "pht:dark_rock", "tint": _rgb(0.10, 0.10, 0.10), "gloss": "S1"},
        ],
        "biomes": ["BP_GlassDunes"],
        "tri_budget": 3000, "tex_res": 1024, "collision": "none",
        "notes": "Bible species with no harvest actor yet -- dressing only.",
    },
    "SM_NAT_PEBBLE_SUCCULENT": {
        "display": "Pebble-mimic succulent",
        "role": "ground cover", "approach": "scan_mod", "folder": FOLDER_FLORA,
        "canon": "Unnamed glass-adapted flora (MG GlassDunes 'sparse glass-adapted shrubs'; thermal "
                 "'mineral crust flora'). Real precedent: Karoo quartz-field succulents that mimic "
                 "pebbles; the scan is one.",
        "sources": ["ph:cheiridopsis_succulent"],
        "height_m": 0.23,
        "scan_node": {"ph:cheiridopsis_succulent": "cheiridopsis_succulent_f_LOD0",
                      "size_m": (0.45, 0.40, 0.23), "scan_tris": 10128,
                      "why": "largest clump without the alpha-BLEND flower material "
                             "(nodes d, e, g, h, i carry flowers)"},
        "silhouette": "One cheiridopsis_succulent clump at real size: paired fleshy leaves in tight "
                      "mounds that read as pebbles until you are close.",
        "parts": [
            {"part": "leaves", "base": "ph:cheiridopsis_succulent",
             "tint": [(0.0, _rgb(0.36, 0.38, 0.37)), (1.0, _rgb(0.62, 0.65, 0.63))],
             "gloss": "S2", "coat": (0.45, 0.2),
             "features": [("sparkle", {"cell_m": 0.0005, "density": 0.08, "note": "phytolith skin"})]},
        ],
        "biomes": ["BP_BasaltShelf", "BP_CraterFloors", "BP_GlassDunes", "BP_HighRims"],
        "tri_budget": 4000, "tex_res": 1024, "collision": "none",
        "notes": "",
    },
    "SM_NAT_ICEPLANT": {
        "display": "Bladder-cell crust plant",
        "role": "ground cover", "approach": "scan_mod", "folder": FOLDER_FLORA,
        "canon": "'mineral crust flora' (MG thermal); GlassDunes reflective ground. Real precedent: "
                 "crystalline ice plant, whose epidermal bladder cells glitter like glass beads.",
        "sources": ["ph:crystalline_iceplant"],
        "height_m": 0.08,
        "scan_node": {"ph:crystalline_iceplant": "crystalline_iceplant_a_LOD0",
                      "size_m": (0.28, 0.32, 0.08), "scan_tris": 3076,
                      "alpha_cut": "the material is alphaMode MASK: subdivide, delete faces whose "
                                   "UV alpha < 0.5, then bake opaque"},
        "silhouette": "A crystalline_iceplant rosette mat at real size (8-20 cm rosettes); "
                      "bladder cells become clear glass beads over a smoky body.",
        "parts": [
            {"part": "plant", "base": "ph:crystalline_iceplant",
             "tint": [(0.0, _rgb(0.25, 0.30, 0.29)), (1.0, _rgb(0.50, 0.56, 0.55))],
             "gloss": "S2", "coat": (0.7, 0.08),
             "features": [("bladder_beads", "papillae -> S3 beads, edge_tint pale")]},
        ],
        "biomes": ["BP_GlassDunes", "BP_ThermalCracks", "BP_ColdBasins"],
        "tri_budget": 3000, "tex_res": 1024, "collision": "none",
        "notes": "",
    },
    "SM_NAT_SHRUB_DRY": {
        "display": "Dry wire shrub",
        "role": "shrub layer", "approach": "scan_mod", "folder": FOLDER_FLORA,
        "canon": "Surface 'dry muted reeds' (VB s2); WindPlains slate / muted tan; CraterFloors dust "
                 "grey, rusty brown (VB s3).",
        "sources": ["ph:wild_rooibos_bush"],
        "height_m": 0.42,
        "scan_node": {"ph:wild_rooibos_bush": "wild_rooibos_bush_d",
                      "size_m": (0.33, 0.38, 0.42), "scan_tris": 2684,
                      "keep_material": "wild_rooibos_bush (opaque stems)",
                      "replace": "needle and twig cards (alpha-BLEND) -> geometry needles"},
        "silhouette": "The wild_rooibos_bush node d (Cinder Thorn uses a, b, c) at real size: wiry "
                      "stems, fine geometry needle leaves.",
        "parts": [
            {"part": "stems", "base": "ph:wild_rooibos_bush", "tint": _rgb(0.30, 0.27, 0.24),
             "gloss": "S1"},
            {"part": "needles", "base": "ph:wild_rooibos_bush",
             "tint": [(0.0, _rgb(0.42, 0.40, 0.33)), (1.0, _rgb(0.60, 0.58, 0.50))],
             "gloss": "S1", "coat": (0.25, 0.3)},
        ],
        "biomes": ["BP_WindPlains", "BP_CraterFloors", "BP_RidgeShadows", "BP_HighRims",
                   "BP_MagneticRidges"],
        "tri_budget": 9000, "tex_res": 1024, "collision": "none",
        "notes": "Must not read as Cinder Thorn: no black, no red, no pods, single bush.",
    },
    "SM_NAT_SILKCYST_VINE": {
        "display": "Silk Cyst Vine mass",
        "role": "creeper", "approach": "proc_scan", "folder": FOLDER_FLORA,
        "canon": "Silk Cyst Vine (VB s5, CanyonWebs / ShadeGullies): creeping vine masses with "
                 "smooth tear-drop cysts that unspool pale filaments when cut. Wet olive, pearl "
                 "white filaments, dark stems (XL).",
        "sources": ["ph:dry_branches_medium_01", "acg:Leather037"],
        "height_m": 0.35,
        "silhouette": "A 1.5 x 1.0 m creeping tangle of dark 5-12 mm stems over a rock edge, with "
                      "12-20 smooth tear-drop cysts (4-10 cm) and a few loose pearl filament "
                      "strands draped from split cysts.",
        "parts": [
            {"part": "stems", "base": "ph:dry_branches_medium_01", "tint": _rgb(0.08, 0.07, 0.05),
             "gloss": "S1"},
            {"part": "cyst", "base": "rm:membrane", "tint": _rgb(0.38, 0.40, 0.22), "gloss": "S2",
             "relief": ("acg:Leather037", 0.15, 0.05), "features": [("wet", {"amount": 0.5})]},
            {"part": "filament", "base": "proc", "tint": _rgb(0.86, 0.84, 0.78), "gloss": "S2",
             "features": [("strands", "bundles of 0.3 mm tubes, guanine-like satin")]},
        ],
        "biomes": ["BP_CanyonWebs", "BP_RidgeShadows"],
        "tri_budget": 8000, "tex_res": 1024, "collision": "none",
        "notes": "Bible species with no harvest actor yet -- dressing only.",
    },
    "SM_NAT_AMBER_FUNGUS": {
        "display": "Amber fungal bloom",
        "role": "ground cover", "approach": "proc_scan", "folder": FOLDER_FLORA,
        "canon": "WetBasins 'moss mats, and fungal blooms'; palette 'amber fungus' (VB s3).",
        "sources": ["acg:Leather037", "pht:brown_mud_03"],
        "height_m": 0.15,
        "silhouette": "A cluster of 15-30 small amber fungal fruiting bodies (1-5 cm, cup and "
                      "button forms) erupting from a wet silt patch 0.4 m across.",
        "parts": [
            {"part": "fruit", "base": "proc", "relief": ("acg:Leather037", 0.2, 0.03),
             "tint": [(0.0, _rgb(0.42, 0.24, 0.07)), (1.0, _rgb(0.78, 0.52, 0.18))],
             "gloss": "S1", "coat": (0.2, 0.25), "features": [("wet", {"amount": 0.4})]},
            {"part": "silt", "base": "pht:brown_mud_03", "tint": _rgb(0.07, 0.065, 0.06),
             "gloss": "S0", "features": [("wet", {"amount": 0.9})]},
        ],
        "biomes": ["BP_WetBasins", "BP_ShallowFens", "BP_MossFields"],
        "tri_budget": 4000, "tex_res": 1024, "collision": "none",
        "notes": "Amber is pigment (carotenoid-like polyenes), not glow.",
    },
    "SM_NAT_DEADFALL_GLASSBARK": {
        "display": "Glassbark deadfall",
        "role": "deadfall", "approach": "scan_mod", "folder": FOLDER_FLORA,
        "canon": "Glassbark bark sheds flakes; grey wood core (ENC TRE-01). Deadfall is the "
                 "surface biomes' most common litter.",
        "sources": ["ph:dead_tree_trunk_02"],
        "height_m": 1.05,
        "scan_node": {"ph:dead_tree_trunk_02": "dead_tree_trunk_02",
                      "size_m": (4.05, 1.06, 1.06), "scan_tris": 83128,
                      "decimate_to": 12000},
        "silhouette": "The dead_tree_trunk_02 scan (a ~4 m forked log, bark peeling in patches) at "
                      "real size: intact bark patches become weathered Glassbark cuticle, the "
                      "peeled areas silver-grey weathered wood.",
        "parts": [
            {"part": "bark", "base": "rm:native_bark('glassbark', axis='X')",
             "relief": ("ph:dead_tree_trunk_02", 0.6, 1.0), "gloss": "S2", "coat": (0.5, 0.15),
             "features": [("weather", "dulled: coat 0.5, dust in ribs, frost-cracked")]},
            {"part": "wood", "base": "ph:dead_tree_trunk_02", "tint": _rgb(0.55, 0.55, 0.53),
             "gloss": "S0", "features": [("note", "silver-grey weathered grey core wood")]},
        ],
        "biomes": ["BP_BasaltShelf", "BP_MeltlineEdges"],
        "tri_budget": 9000, "tex_res": 1024, "collision": "hull",
        "notes": "Mask the scan's bark vs wood regions from its own diffuse (bark darker).",
    },
    "SM_NAT_GLASSBARK_SNAG": {
        "display": "Standing dead Glassbark",
        "role": "deadfall", "approach": "scan_mod", "folder": FOLDER_FLORA,
        "canon": "Pale trunk, frosted bark (ENC TRE-01).",
        "sources": ["ph:dead_quiver_trunk"],
        "height_m": 2.0,
        "scan_node": {"ph:dead_quiver_trunk": "dead_quiver_trunk_LOD0",
                      "size_m": (0.31, 0.27, 1.99), "scan_tris": 17978},
        "silhouette": "The dead_quiver_trunk scan: a 2 m pale broken-topped trunk, scarred; "
                      "re-materialled as a dead Glassbark stub.",
        "parts": [
            {"part": "bark", "base": "rm:native_bark('glassbark', axis='Z')",
             "relief": ("ph:dead_quiver_trunk", 0.7, 1.0), "gloss": "S2", "coat": (0.45, 0.18)},
        ],
        "biomes": ["BP_BasaltShelf", "BP_MeltlineEdges", "BP_GlassDunes"],
        "tri_budget": 5000, "tex_res": 1024, "collision": "hull",
        "notes": "",
    },
    "SM_NAT_STUMP_SMOKEBARK": {
        "display": "Felled Smokebark stump",
        "role": "deadfall", "approach": "scan_mod", "folder": FOLDER_FLORA,
        "canon": "Project Smokebark (the common lumber tree); stumps tell the player trees are "
                 "felled here.",
        "sources": ["ph:tree_stump_01"],
        "height_m": 0.57,
        "scan_node": {"ph:tree_stump_01": "tree_stump_01", "size_m": (1.43, 1.59, 0.57),
                      "scan_tris": 41046, "decimate_to": 6000},
        "silhouette": "The tree_stump_01 scan (root-flared stump) at real size, bark dyed Smokebark "
                      "smoke grey with old resin beads; the top re-cut flat with axe facets.",
        "parts": [
            {"part": "bark", "base": "ph:tree_stump_01",
             "tint": [(0.0, _rgb(0.12, 0.115, 0.11)), (1.0, _rgb(0.36, 0.35, 0.34))],
             "gloss": "S1",
             "features": [("resin_weeps", {"material": "rm:resin(tint=(0.45,0.24,0.06))", "gloss": "S2"})]},
            {"part": "cut_top", "base": "proc", "relief": ("ph:tree_stump_01", 0.3, 0.5),
             "tint": _rgb(0.50, 0.45, 0.38), "gloss": "S0",
             "features": [("rings", "growth rings + axe facets, weathered grey")]},
        ],
        "biomes": ["BP_BasaltShelf", "BP_WindPlains", "BP_CraterFloors"],
        "tri_budget": 6000, "tex_res": 1024, "collision": "hull",
        "notes": "",
    },
    "SM_NAT_LITTER_BRANCHES": {
        "display": "Branch and bark litter",
        "role": "litter", "approach": "scan_mod", "folder": FOLDER_FLORA,
        "canon": "Ground under trees: fallen twigs and shed bark (generic; dyed per surface timber).",
        "sources": ["ph:dry_branches_medium_01", "ph:bark_debris_01"],
        "height_m": 0.15,
        "scan_node": {"ph:dry_branches_medium_01": ["dry_branches_medium_01_b",
                                                    "dry_branches_medium_01_c"],
                      "ph:bark_debris_01": ["bark_debris_01_a", "bark_debris_01_b",
                                            "bark_debris_01_c", "bark_debris_01_d"],
                      "size_m": "branches 1.04 and 0.78 m long, 0.14 m high; bark chunks "
                                 "0.40-0.61 m, 0.07-0.11 m high",
                      "scan_tris": "branches ~5.5k each; bark chunks 38-65k each",
                      "decimate_to": "1200 per bark chunk, 1500 per branch"},
        "silhouette": "A 1.5 m litter patch: 2 dry branches + 4 bark chunks from the scans, laid flat.",
        "parts": [
            {"part": "branches", "base": "ph:dry_branches_medium_01", "tint": _rgb(0.38, 0.37, 0.35),
             "gloss": "S0"},
            {"part": "bark", "base": "ph:bark_debris_01", "tint": _rgb(0.25, 0.24, 0.23), "gloss": "S1"},
        ],
        "biomes": ["BP_BasaltShelf", "BP_MeltlineEdges", "BP_WindPlains",
                   "BP_RidgeShadows", "BP_WetBasins", "BP_ShallowFens", "BP_MossFields",
                   "BP_CanyonWebs"],
        "tri_budget": 5000, "tex_res": 1024, "collision": "none",
        "notes": "",
    },
    "SM_NAT_PEBBLES_BASALT": {
        "display": "Basalt pebble spread",
        "role": "gravel patch", "approach": "scan_mod", "folder": FOLDER_ROCKS,
        "canon": "'black basalts, pale mineral dust' (VB s2); BasaltShelf 'pale dust trapped in "
                 "cracks'.",
        "sources": ["ph:namaqualand_stones_01"],
        "height_m": 0.06,
        "scan_node": {"ph:namaqualand_stones_01": ["namaqualand_stones_01_a", "namaqualand_stones_01_b",
                                                   "namaqualand_stones_01_c", "namaqualand_stones_01_d",
                                                   "namaqualand_stones_01_e"],
                      "size_m": "0.08-0.15 m long, 0.04-0.08 m high",
                      "scan_tris": "5.9k-24k each", "decimate_to": "500 per pebble before instancing"},
        "silhouette": "The namaqualand_stones_01 set (5 pebbles 4-15 cm) re-laid as a loose spread "
                      "1.2 m across, half sunk, plus 20 instanced copies at 30-60 %.",
        "parts": [
            {"part": "pebbles", "base": "ph:namaqualand_stones_01", "tint": _rgb(0.18, 0.18, 0.175),
             "gloss": "S0",
             "features": [("rm_basalt_detail", "plagioclase salt"),
                          ("cavity_dust", {"rgb": _rgb(0.62, 0.61, 0.58), "amount": 0.4})]},
        ],
        "biomes": ["BP_BasaltShelf", "BP_CraterFloors", "BP_WindPlains", "BP_HighRims",
                   "BP_RidgeShadows", "BP_MagneticRidges", "BP_ThermalCracks"],
        "tri_budget": 4000, "tex_res": 1024, "collision": "none",
        "notes": "Folder nature_rocks (bucket Rocks).",
    },
}


# ─── Rocks and landforms ─────────────────────────────────────────────
# Real scans, re-toned to canon geology. Rule: keep the scan's own
# normal map and relief (that is the real micro-detail), convert its
# colour to luminance, re-dye it with the geology's colour and add the
# canon overlays. The base rock of the moon is iron-rich BASALT (VB s2,
# s3.1): matte charcoal, S0, plagioclase salt, gas vesicles, pale dust
# in every crack. Angular, fractured, jointed scans were chosen over
# rounded granite boulders, which would read as black granite.
# "bury_m": sink the mesh this far below z = 0 (origin at the resting
# plane). Large pieces: Nanite on, collision from a decimated hull.

ROCKS = {
    "SM_NAT_ROCK_BASALT_A": {
        "display": "Basalt cobble", "geology": "basalt", "approach": "scan_mod",
        "folder": FOLDER_ROCKS, "source": "ph:moon_rock_02", "size_m": 0.25, "bury_m": 0.04,
        "scan_node": {"ph:moon_rock_02": "moon_rock_02_LOD0",
                      "size_m": (0.25, 0.25, 0.2), "scan_tris": 3304},
        "parts": [{"part": "rock", "base": "ph:moon_rock_02", "gloss": "S0",
                   "tint": [(0.0, _rgb(0.11, 0.11, 0.105)), (1.0, _rgb(0.27, 0.265, 0.26))],
                   "features": [("rm_basalt_detail", "rm:basalt groundmass salt over the scan"),
                                ("cavity_dust", {"rgb": _rgb(0.62, 0.61, 0.58), "amount": 0.45})]}],
        "biomes": ["BP_BasaltShelf", "BP_WindPlains", "BP_CraterFloors",
                   "BP_RidgeShadows", "BP_HighRims", "BP_CanyonWebs",
                   "BP_MeltlineEdges", "BP_ShallowFens", "BP_MossFields",
                   "BP_ColdBasins"],
        "tri_budget": 1500, "tex_res": 1024, "nanite": False, "collision": "none",
    },
    "SM_NAT_ROCK_BASALT_B": {
        "display": "Vesicular basalt stone", "geology": "basalt", "approach": "scan_mod",
        "folder": FOLDER_ROCKS, "source": "ph:moon_rock_07", "size_m": 0.10, "bury_m": 0.015,
        "scan_node": {"ph:moon_rock_07": "moon_rock_07_LOD0",
                      "size_m": (0.1, 0.07, 0.06), "scan_tris": 6820, "decimate_to": 1200},
        "parts": [{"part": "rock", "base": "ph:moon_rock_07", "gloss": "S0",
                   "tint": [(0.0, _rgb(0.09, 0.09, 0.088)), (1.0, _rgb(0.24, 0.235, 0.23))],
                   "features": [("vesicles", "keep the scan's gas holes; add rm:basalt vesicles 5 %"),
                                ("cavity_dust", {"rgb": _rgb(0.60, 0.59, 0.56), "amount": 0.35})]}],
        "biomes": ["BP_BasaltShelf", "BP_CraterFloors", "BP_ThermalCracks", "BP_GlassDunes"],
        "tri_budget": 1200, "tex_res": 1024, "nanite": False, "collision": "none",
    },
    "SM_NAT_ROCK_IRON": {
        "display": "Iron-weathered basalt block", "geology": "iron_basalt", "approach": "scan_mod",
        "folder": FOLDER_ROCKS, "source": "ph:rock_07", "size_m": 0.32, "bury_m": 0.05,
        "scan_node": {"ph:rock_07": "rock_07",
                      "size_m": (0.17, 0.32, 0.14), "scan_tris": 14844, "decimate_to": 1500},
        "parts": [{"part": "rock", "base": "ph:rock_07", "gloss": "S0",
                   "tint": [(0.0, _rgb(0.07, 0.065, 0.06)), (1.0, _rgb(0.20, 0.18, 0.17))],
                   "features": [("keep_scan_oxide", "the scan's real rust-brown weathering rind is "
                                                    "kept (hue mask) and pushed to 0.42,0.20,0.10"),
                                ("iron_flecks", {"cell_m": 0.003, "density": 0.06,
                                                 "note": "magnetite glints, metallic"})]}],
        "biomes": ["BP_MagneticRidges", "BP_WetBasins", "BP_CraterFloors"],
        "tri_budget": 1500, "tex_res": 1024, "nanite": False, "collision": "none",
    },
    "SM_NAT_BOULDER_BASALT": {
        "display": "Fractured basalt boulder", "geology": "basalt", "approach": "scan_mod",
        "folder": FOLDER_ROCKS, "source": "ph:boulder_01", "size_m": 1.8, "bury_m": 0.25,
        "scan_node": {"ph:boulder_01": "boulder_01",
                      "size_m": (1.27, 1.83, 1.0), "scan_tris": 66122, "decimate_to": 8000},
        "parts": [{"part": "rock", "base": "ph:boulder_01", "gloss": "S0",
                   "tint": [(0.0, _rgb(0.09, 0.09, 0.088)), (1.0, _rgb(0.28, 0.275, 0.27))],
                   "features": [("rm_basalt_detail", "groundmass salt + 4 % vesicles"),
                                ("lichen_to_dust", "the scan's lichen patches become pale mineral "
                                                   "dust 0.58,0.57,0.54 (S0)"),
                                ("cavity_dust", {"rgb": _rgb(0.62, 0.61, 0.58), "amount": 0.5})]}],
        "biomes": ["BP_BasaltShelf", "BP_WindPlains", "BP_MeltlineEdges",
                   "BP_CraterFloors", "BP_RidgeShadows", "BP_HighRims", "BP_ColdBasins",
                   "BP_CanyonWebs", "BP_WetBasins", "BP_MossFields"],
        "tri_budget": 8000, "tex_res": 1024, "nanite": True, "collision": "hull",
        "notes": "Same geometry carries the Meltpod Rind pods (SM_FLR_MELTPOD_RIND); keep "
                 "them apart in scatter (Meltpod only spawns in ThermalCracks).",
    },
    "SM_NAT_BLOCK_BASALT": {
        "display": "Jointed basalt block", "geology": "basalt", "approach": "scan_mod",
        "folder": FOLDER_ROCKS, "source": "ph:namaqualand_boulder_03", "size_m": 3.1, "bury_m": 0.35,
        "scan_node": {"ph:namaqualand_boulder_03": "boulder_03_LOD0",
                      "size_m": (2.41, 3.07, 1.47), "scan_tris": 64826, "decimate_to": 10000},
        "parts": [{"part": "rock", "base": "ph:namaqualand_boulder_03", "gloss": "S0",
                   "tint": [(0.0, _rgb(0.08, 0.08, 0.078)), (1.0, _rgb(0.26, 0.255, 0.25))],
                   "features": [("joint_faces", "flat joint faces slightly smoother, darker"),
                                ("cavity_dust", {"rgb": _rgb(0.62, 0.61, 0.58), "amount": 0.5})]}],
        "biomes": ["BP_BasaltShelf", "BP_CraterFloors", "BP_RidgeShadows",
                   "BP_HighRims", "BP_CanyonWebs", "BP_WindPlains", "BP_ThermalCracks",
                   "BP_MagneticRidges"],
        "tri_budget": 10000, "tex_res": 2048, "nanite": True, "collision": "hull",
    },
    "SM_NAT_BOULDER_IRON": {
        "display": "Iron-oxide basalt boulder", "geology": "iron_basalt", "approach": "scan_mod",
        "folder": FOLDER_ROCKS, "source": "ph:namaqualand_boulder_04", "size_m": 2.5, "bury_m": 0.3,
        "scan_node": {"ph:namaqualand_boulder_04": "boulder_04",
                      "size_m": (2.52, 2.5, 1.9), "scan_tris": 59066, "decimate_to": 9000},
        "parts": [{"part": "rock", "base": "ph:namaqualand_boulder_04", "gloss": "S0",
                   "tint": [(0.0, _rgb(0.07, 0.06, 0.055)), (1.0, _rgb(0.22, 0.19, 0.17))],
                   "features": [("scan_orange_to_oxide", "the scan's orange lichen mask becomes "
                                                         "haematite/goethite weathering 0.45,0.18,0.08"),
                                ("rm_basalt_weather", "rm:basalt(weather=0.8) overlay"),
                                ("iron_flecks", {"cell_m": 0.004, "density": 0.05})]}],
        "biomes": ["BP_MagneticRidges", "BP_CraterFloors", "BP_ThermalCracks"],
        "tri_budget": 9000, "tex_res": 1024, "nanite": True, "collision": "hull",
    },
    "SM_NAT_SLAB_SINTER": {
        "display": "Sinter crust slab", "geology": "sinter", "approach": "scan_mod",
        "folder": FOLDER_ROCKS, "source": "ph:namaqualand_boulder_05", "size_m": 1.4, "bury_m": 0.2,
        "scan_node": {"ph:namaqualand_boulder_05": "namaqualand_boulder_05",
                      "size_m": (1.36, 0.75, 0.54), "scan_tris": 89618, "decimate_to": 6000},
        "parts": [{"part": "rock", "base": "ph:namaqualand_boulder_05", "gloss": "S1",
                   "coat": (0.2, 0.3),
                   "tint": [(0.0, _rgb(0.46, 0.44, 0.40)), (0.6, _rgb(0.70, 0.68, 0.63)),
                            (1.0, _rgb(0.82, 0.80, 0.75))],
                   "features": [("laminae", "fine horizontal growth laminae (opaline sinter)"),
                                ("stain", "sulfur yellow 0.78,0.68,0.26 and rust 0.48,0.24,0.10 "
                                          "seep stains on the lower third"),
                                ("sparkle", {"cell_m": 0.0008, "density": 0.05})]}],
        "biomes": ["BP_ThermalCracks", "BP_CraterFloors", "BP_GlassDunes"],
        "tri_budget": 6000, "tex_res": 1024, "nanite": True, "collision": "hull",
        "notes": "'sintered crater floors', 'ceramic crust', 'broken mineral plates' (VB s2, s3): "
                 "hot-spring opaline sinter is the clear-grit source rock (s3.1 Clear Grit).",
    },
    "SM_NAT_BOULDER_GLASS": {
        "display": "Wind-polished tachylite boulder", "geology": "glass", "approach": "scan_mod",
        "folder": FOLDER_ROCKS, "source": "ph:namaqualand_boulder_06", "size_m": 1.2, "bury_m": 0.2,
        "scan_node": {"ph:namaqualand_boulder_06": "namaqualand_boulder_06",
                      "size_m": (0.67, 1.21, 0.65), "scan_tris": 109114, "decimate_to": 6000},
        "parts": [{"part": "rock", "base": "rm:tachylite('Darkglass', knapped=False)",
                   "relief": ("ph:namaqualand_boulder_06", 0.35, 1.0), "gloss": "S3",
                   "features": [("polish", "windward faces (+X) polished rough 0.05; lee faces "
                                           "frosted by sand-blast rough 0.35"),
                                ("conchoidal_chips", "3-6 fresh chip scars with ripple rings"),
                                ("thin_edges", "brown-black, never clear (s3.1)")]}],
        "biomes": ["BP_GlassDunes", "BP_HighRims"],
        "tri_budget": 6000, "tex_res": 1024, "nanite": True, "collision": "hull",
        "notes": "GlassDunes 'polished wave ridges ... catches hard highlights' (VB s3).",
    },
    "SM_NAT_OUTCROP_STRATA": {
        "display": "Stacked basalt-flow outcrop", "geology": "basalt", "approach": "scan_mod",
        "folder": FOLDER_ROCKS, "source": "ph:rock_face_01", "size_m": 4.95, "bury_m": 0.6,
        "scan_node": {"ph:rock_face_01": "rock_face_01",
                      "size_m": (4.95, 3.83, 3.56), "scan_tris": 20174},
        "parts": [{"part": "rock", "base": "ph:rock_face_01", "gloss": "S0",
                   "tint": [(0.0, _rgb(0.07, 0.07, 0.068)), (1.0, _rgb(0.25, 0.245, 0.24))],
                   "features": [("strata", "keep the scan's layering: alternate flows charcoal / "
                                           "slate; 1-2 thin iron-red 'bole' layers 0.42,0.18,0.10 "
                                           "between flows (real weathered flow tops)"),
                                ("cavity_dust", {"rgb": _rgb(0.60, 0.59, 0.56), "amount": 0.4}),
                                ("drip_stains", "dark wet streaks under ledges")]}],
        "biomes": ["BP_RidgeShadows", "BP_CanyonWebs", "BP_HighRims", "BP_CraterFloors",
                   "BP_MeltlineEdges"],
        "tri_budget": 30000, "tex_res": 2048, "nanite": True, "collision": "hull",
        "notes": "VB s2: 'terrain strata, crack directionality ... mineral banding'. The Poly "
                 "Haven listing says 7.1 m but the 2k glTF's accessor bounds are 4.95 x 3.83 x "
                 "3.56 m (no node transform): build at what the file gives, and measure after "
                 "import.",
    },
    "SM_NAT_SHELF_BASALT": {
        "display": "Fractured basalt shelf", "geology": "basalt", "approach": "scan_mod",
        "folder": FOLDER_ROCKS, "source": "ph:namaqualand_cliff_02", "size_m": 20.0, "bury_m": 1.0,
        "scan_node": {"ph:namaqualand_cliff_02": "drone_rock_02_LOD0",
                      "size_m": (20.23, 6.59, 7.18), "scan_tris": 194080, "decimate_to": 40000},
        "parts": [{"part": "rock", "base": "ph:namaqualand_cliff_02", "gloss": "S0",
                   "tint": [(0.0, _rgb(0.06, 0.06, 0.058)), (1.0, _rgb(0.23, 0.225, 0.22))],
                   "features": [("joint_cracks", "the scan's joint network keeps its depth; pale "
                                                 "dust packed into every crack (canon BasaltShelf)"),
                                ("cavity_dust", {"rgb": _rgb(0.64, 0.63, 0.60), "amount": 0.6})]}],
        "biomes": ["BP_BasaltShelf", "BP_WindPlains", "BP_CraterFloors", "BP_RidgeShadows"],
        "tri_budget": 40000, "tex_res": 2048, "nanite": True, "collision": "hull",
        "notes": "The landform that gives the flat dev map 'shelf edges' (VB s3 BasaltShelf). "
                 "Collision: 3-4 convex hulls, not one.",
    },
    "SM_NAT_CLIFF_BASALT": {
        "display": "Craggy basalt cliff", "geology": "basalt", "approach": "scan_mod",
        "folder": FOLDER_ROCKS, "source": "ph:mountainside", "size_m": 10.5, "bury_m": 1.0,
        "scan_node": {"ph:mountainside": "mountainside",
                      "size_m": (10.21, 5.25, 10.52), "scan_tris": 153472, "decimate_to": 40000},
        "parts": [{"part": "rock", "base": "ph:mountainside", "gloss": "S0",
                   "tint": [(0.0, _rgb(0.06, 0.06, 0.06)), (1.0, _rgb(0.24, 0.235, 0.23))],
                   "features": [("moss_to_lichen", "the scan's green moss (hue mask) is dyed "
                                                   "pale mineral grey 0.50,0.52,0.52 with "
                                                   "rm:sparkle, so it reads as crust lichen in "
                                                   "every biome; one texture set only"),
                                ("cavity_dust", {"rgb": _rgb(0.58, 0.58, 0.56), "amount": 0.4}),
                                ("iron_seep", "sparse rust seep streaks 0.40,0.20,0.10")]}],
        "biomes": ["BP_RidgeShadows", "BP_HighRims", "BP_CanyonWebs", "BP_MagneticRidges",
                   "BP_ColdBasins"],
        "tri_budget": 40000, "tex_res": 2048, "nanite": True, "collision": "hull",
        "notes": "CraterWalls / RidgeShadows 'steep exposed walls with ledges ... visible "
                 "geological history' (VB s3).",
    },
}


# ─── Biome scatter palettes ──────────────────────────────────────────
# One list per BP_* profile in Tools/EditorScripts/qr_seed_biome_profiles.py,
# in that script's tuple shape:
#     (mesh_name, weight, min_scale, max_scale, z_offset_cm, align_to_surface)
# mesh_name is a bare SM_ name; ue_path(mesh_name) gives the asset path.
# Meshes are built at REAL scale, so scales stay near 1.0 (rocks have no
# canonical size and range wider).
#
# HARVESTABLE RULE: the harvestable species meshes (the SPECIES "mesh"
# names, variant role "harvestable") are NEVER in a palette. They are
# placed only by AQRResourceStreamer as AQRHarvestable* actors, so every
# copy the player sees can be harvested. A palette may carry a species
# only through a built NON-harvestable dressing variant (role
# "dressing": SM_FLR_GLASSBARK_SAPLING, SM_FLR_SMOKEBARK_SAPLING), which
# looks like a young plant and yields nothing. Cover and rocks never
# yield anything either; ore nodes stay with AQRMineralNode.
#
# align_to_surface: True for things that lie on the ground (rocks,
# moss, lichen, pebbles, litter, deadfall); False for things that grow
# up against gravity (grass, shrubs, saplings, snags).
#
# FIXED_YAW_MESHES: built with a lean or comb along +X (the prevailing
# wind, PLANET canon). _build_palette sets random_yaw=True for every
# entry today; for these the editor step must set random_yaw False (or
# jitter yaw by at most +/-15 deg) so a field reads as wind-combed.
FIXED_YAW_MESHES = ("SM_NAT_WINDGRASS",)

BIOME_PALETTES = {
    # Surface ----------------------------------------------------------
    "BP_BasaltShelf": [   # charcoal shelves, pale dust in cracks, clean sightlines
        ("SM_NAT_SHELF_BASALT",        0.4, 0.7, 1.2, -40.0, True),
        ("SM_NAT_BLOCK_BASALT",        1.0, 0.6, 1.3, -15.0, True),
        ("SM_NAT_BOULDER_BASALT",      1.5, 0.6, 1.4, -10.0, True),
        ("SM_NAT_ROCK_BASALT_A",       4.0, 0.7, 1.6,   0.0, True),
        ("SM_NAT_PEBBLES_BASALT",      4.0, 0.8, 1.3,   0.0, True),
        ("SM_NAT_PEBBLE_SUCCULENT",    2.5, 0.8, 1.3,   0.0, True),
        ("SM_NAT_WINDGRASS",           3.0, 0.7, 1.2,   0.0, False),
        ("SM_FLR_GLASSBARK_SAPLING",   0.8, 0.8, 1.2,   0.0, False),
        ("SM_NAT_GLASSBARK_SNAG",      0.4, 0.8, 1.2,  -5.0, False),
        ("SM_NAT_DEADFALL_GLASSBARK",  0.4, 0.8, 1.2,  -5.0, True),
        ("SM_NAT_STUMP_SMOKEBARK",     0.4, 0.8, 1.2,  -3.0, True),
        ("SM_NAT_LITTER_BRANCHES",     1.0, 0.8, 1.2,   0.0, True),
    ],
    "BP_WindPlains": [    # hardpan, low growth in parallel wind bands
        ("SM_NAT_WINDGRASS",           8.0, 0.7, 1.3,   0.0, False),
        ("SM_NAT_SHRUB_DRY",           2.0, 0.7, 1.2,   0.0, False),
        ("SM_FLR_SMOKEBARK_SAPLING",   0.6, 0.8, 1.2,   0.0, False),
        ("SM_NAT_STUMP_SMOKEBARK",     0.4, 0.8, 1.2,  -3.0, True),
        ("SM_NAT_LITTER_BRANCHES",     0.8, 0.8, 1.2,   0.0, True),
        ("SM_NAT_ROCK_BASALT_A",       2.0, 0.6, 1.4,   0.0, True),
        ("SM_NAT_PEBBLES_BASALT",      2.0, 0.8, 1.3,   0.0, True),
        ("SM_NAT_BOULDER_BASALT",      0.5, 0.6, 1.2, -10.0, True),
        ("SM_NAT_BLOCK_BASALT",        0.2, 0.6, 1.1, -15.0, True),
        ("SM_NAT_SHELF_BASALT",        0.1, 0.6, 1.0, -40.0, True),
    ],
    "BP_MeltlineEdges": [  # wet stone, drip lines, mixed plant life
        ("SM_NAT_MOSS_TEAL",           4.0, 0.8, 1.4,   0.0, True),
        ("SM_NAT_WINDGRASS",           2.0, 0.7, 1.1,   0.0, False),
        ("SM_FLR_GLASSBARK_SAPLING",   1.0, 0.8, 1.2,   0.0, False),
        ("SM_FLR_SMOKEBARK_SAPLING",   0.8, 0.8, 1.2,   0.0, False),
        ("SM_NAT_GLASSBARK_SNAG",      0.3, 0.8, 1.2,  -5.0, False),
        ("SM_NAT_DEADFALL_GLASSBARK",  0.5, 0.8, 1.2,  -5.0, True),
        ("SM_NAT_LITTER_BRANCHES",     1.2, 0.8, 1.2,   0.0, True),
        ("SM_NAT_BOULDER_BASALT",      1.5, 0.6, 1.4, -10.0, True),
        ("SM_NAT_ROCK_BASALT_A",       2.5, 0.6, 1.5,   0.0, True),
        ("SM_NAT_OUTCROP_STRATA",      0.2, 0.6, 1.1, -60.0, True),
    ],
    "BP_CraterFloors": [   # compacted dust, debris fans, broken mineral plates
        ("SM_NAT_SLAB_SINTER",         1.0, 0.6, 1.4, -10.0, True),
        ("SM_NAT_ROCK_BASALT_A",       4.0, 0.6, 1.6,   0.0, True),
        ("SM_NAT_ROCK_BASALT_B",       3.0, 0.8, 1.6,   0.0, True),
        ("SM_NAT_ROCK_IRON",           1.0, 0.7, 1.4,   0.0, True),
        ("SM_NAT_PEBBLES_BASALT",      4.0, 0.8, 1.3,   0.0, True),
        ("SM_NAT_BOULDER_BASALT",      1.0, 0.6, 1.4, -10.0, True),
        ("SM_NAT_BLOCK_BASALT",        0.6, 0.6, 1.3, -15.0, True),
        ("SM_NAT_BOULDER_IRON",        0.3, 0.6, 1.2, -15.0, True),
        ("SM_NAT_SHRUB_DRY",           1.2, 0.6, 1.0,   0.0, False),
        ("SM_NAT_PEBBLE_SUCCULENT",    1.5, 0.8, 1.3,   0.0, True),
        ("SM_NAT_WINDGRASS",           1.0, 0.6, 0.9,   0.0, False),
        ("SM_NAT_STUMP_SMOKEBARK",     0.2, 0.8, 1.1,  -3.0, True),
        ("SM_NAT_OUTCROP_STRATA",      0.1, 0.6, 1.0, -60.0, True),
    ],
    # Mid --------------------------------------------------------------
    "BP_WetBasins": [      # damp, stained, olive-teal moss mats, amber fungus
        ("SM_NAT_MOSS_DARK",           5.0, 0.8, 1.5,   0.0, True),
        ("SM_NAT_MOSS_TEAL",           3.0, 0.8, 1.4,   0.0, True),
        ("SM_NAT_AMBER_FUNGUS",        2.5, 0.7, 1.3,   0.0, True),
        ("SM_NAT_ROCK_IRON",           1.0, 0.7, 1.3,   0.0, True),
        ("SM_NAT_BOULDER_BASALT",      0.8, 0.6, 1.2, -15.0, True),
        ("SM_NAT_LITTER_BRANCHES",     0.6, 0.8, 1.2,   0.0, True),
    ],
    "BP_ShallowFens": [    # ink-black flats, reeds come from the streamer
        ("SM_NAT_MOSS_TEAL",           4.0, 0.8, 1.5,   0.0, True),
        ("SM_NAT_MOSS_DARK",           3.0, 0.8, 1.4,   0.0, True),
        ("SM_NAT_AMBER_FUNGUS",        1.5, 0.7, 1.2,   0.0, True),
        ("SM_NAT_LITTER_BRANCHES",     0.5, 0.8, 1.2,   0.0, True),
        ("SM_NAT_ROCK_BASALT_A",       0.8, 0.6, 1.2,  -3.0, True),
    ],
    "BP_ThermalCracks": [  # ceramic crust, sulfur runoff, black rock
        ("SM_NAT_SLAB_SINTER",         2.5, 0.6, 1.5, -10.0, True),
        ("SM_NAT_ROCK_BASALT_B",       4.0, 0.8, 1.8,   0.0, True),
        ("SM_NAT_BOULDER_IRON",        0.6, 0.6, 1.2, -15.0, True),
        # no SM_NAT_BOULDER_BASALT here: it shares the boulder_01 scan with
        # the harvestable Meltpod Rind, which lives only in this biome.
        ("SM_NAT_BLOCK_BASALT",        0.5, 0.6, 1.2, -15.0, True),
        ("SM_NAT_ICEPLANT",            1.5, 0.8, 1.3,   0.0, True),
        ("SM_NAT_PEBBLES_BASALT",      2.0, 0.8, 1.3,   0.0, True),
    ],
    "BP_GlassDunes": [     # smoke-black glass sand, polished wave ridges
        ("SM_NAT_BOULDER_GLASS",       1.0, 0.6, 1.6, -15.0, True),
        ("SM_NAT_ROCK_BASALT_B",       1.5, 0.8, 1.6,   0.0, True),
        ("SM_NAT_KNIFELEAF_FAN",       2.5, 0.7, 1.3,   0.0, False),
        ("SM_NAT_PEBBLE_SUCCULENT",    1.5, 0.8, 1.3,   0.0, True),
        ("SM_NAT_ICEPLANT",            2.0, 0.8, 1.3,   0.0, True),
        ("SM_NAT_GLASSBARK_SNAG",      0.3, 0.8, 1.2, -10.0, False),
        ("SM_NAT_SLAB_SINTER",         0.4, 0.6, 1.2, -10.0, True),
    ],
    "BP_MossFields": [     # spongey dark moss, nodule growths, soft depressions
        ("SM_NAT_MOSS_DARK",           8.0, 0.8, 1.6,   0.0, True),
        ("SM_NAT_MOSS_TEAL",           3.0, 0.8, 1.4,   0.0, True),
        ("SM_NAT_AMBER_FUNGUS",        1.5, 0.7, 1.3,   0.0, True),
        ("SM_NAT_ROCK_BASALT_A",       1.0, 0.6, 1.3,  -3.0, True),
        ("SM_NAT_BOULDER_BASALT",      0.3, 0.6, 1.1, -15.0, True),
        ("SM_NAT_LITTER_BRANCHES",     0.5, 0.8, 1.2,   0.0, True),
    ],
    # Deep -------------------------------------------------------------
    "BP_MagneticRidges": [  # iron red, gunmetal, stone fins, ferric blooms (streamer)
        ("SM_NAT_BOULDER_IRON",        1.5, 0.6, 1.4, -15.0, True),
        ("SM_NAT_ROCK_IRON",           4.0, 0.6, 1.6,   0.0, True),
        ("SM_NAT_BLOCK_BASALT",        0.8, 0.6, 1.3, -15.0, True),
        ("SM_NAT_CLIFF_BASALT",        0.2, 0.6, 1.1, -80.0, True),
        ("SM_NAT_PEBBLES_BASALT",      2.0, 0.8, 1.3,   0.0, True),
        ("SM_NAT_SHRUB_DRY",           0.6, 0.6, 1.0,   0.0, False),
    ],
    "BP_HighRims": [       # frost grey, hard black, white edge light
        ("SM_NAT_CRYSTAL_LICHEN",      4.0, 0.8, 1.4,   0.0, True),
        ("SM_NAT_BLOCK_BASALT",        1.2, 0.6, 1.4, -15.0, True),
        ("SM_NAT_BOULDER_BASALT",      1.2, 0.6, 1.4, -10.0, True),
        ("SM_NAT_BOULDER_GLASS",       0.4, 0.6, 1.2, -15.0, True),
        ("SM_NAT_CLIFF_BASALT",        0.3, 0.6, 1.1, -80.0, True),
        ("SM_NAT_OUTCROP_STRATA",      0.3, 0.6, 1.1, -60.0, True),
        ("SM_NAT_ROCK_BASALT_A",       3.0, 0.6, 1.5,   0.0, True),
        ("SM_NAT_PEBBLES_BASALT",      2.0, 0.8, 1.3,   0.0, True),
        ("SM_NAT_PEBBLE_SUCCULENT",    1.0, 0.8, 1.2,   0.0, True),
        ("SM_NAT_SHRUB_DRY",           0.6, 0.6, 0.9,   0.0, False),
    ],
    "BP_ColdBasins": [     # frost crust, mineral ponds, black basalt
        ("SM_NAT_CRYSTAL_LICHEN",      3.0, 0.8, 1.5,   0.0, True),
        ("SM_NAT_MOSS_DARK",           2.0, 0.7, 1.2,   0.0, True),
        ("SM_NAT_ICEPLANT",            1.0, 0.8, 1.2,   0.0, True),
        ("SM_NAT_BOULDER_BASALT",      1.0, 0.6, 1.3, -15.0, True),
        ("SM_NAT_ROCK_BASALT_A",       2.0, 0.6, 1.4,   0.0, True),
        ("SM_NAT_CLIFF_BASALT",        0.1, 0.6, 1.0, -80.0, True),
    ],
    "BP_CanyonWebs": [     # ravines, hanging fibre, damp green, web ivory
        ("SM_NAT_SILKCYST_VINE",       4.0, 0.7, 1.4,   0.0, True),
        ("SM_NAT_MOSS_TEAL",           2.5, 0.8, 1.4,   0.0, True),
        ("SM_NAT_OUTCROP_STRATA",      0.6, 0.6, 1.2, -60.0, True),
        ("SM_NAT_CLIFF_BASALT",        0.4, 0.6, 1.1, -80.0, True),
        ("SM_NAT_BLOCK_BASALT",        0.8, 0.6, 1.3, -15.0, True),
        ("SM_NAT_BOULDER_BASALT",      1.0, 0.6, 1.3, -10.0, True),
        ("SM_NAT_ROCK_BASALT_A",       2.0, 0.6, 1.4,   0.0, True),
        ("SM_NAT_LITTER_BRANCHES",     0.6, 0.8, 1.2,   0.0, True),
    ],
    "BP_RidgeShadows": [   # cobalt shadow corridors under broken ridges
        ("SM_NAT_CLIFF_BASALT",        0.5, 0.6, 1.2, -80.0, True),
        ("SM_NAT_OUTCROP_STRATA",      0.6, 0.6, 1.2, -60.0, True),
        ("SM_NAT_SHELF_BASALT",        0.2, 0.6, 1.0, -40.0, True),
        ("SM_NAT_BLOCK_BASALT",        1.0, 0.6, 1.3, -15.0, True),
        ("SM_NAT_BOULDER_BASALT",      1.2, 0.6, 1.4, -10.0, True),
        ("SM_NAT_ROCK_BASALT_A",       2.5, 0.6, 1.5,   0.0, True),
        ("SM_NAT_PEBBLES_BASALT",      1.5, 0.8, 1.3,   0.0, True),
        ("SM_NAT_SILKCYST_VINE",       1.0, 0.7, 1.2,   0.0, True),
        ("SM_NAT_SHRUB_DRY",           1.0, 0.6, 1.1,   0.0, False),
        ("SM_FLR_SMOKEBARK_SAPLING",   0.5, 0.8, 1.2,   0.0, False),
        ("SM_NAT_LITTER_BRANCHES",     0.8, 0.8, 1.2,   0.0, True),
    ],
}


# ─── Helpers (pure Python; safe in Blender and in the UE editor) ─────

def _entry(mesh):
    """Return (catalog entry, folder) for any built mesh name, or (None, None)."""
    for v in SPECIES.values():
        for var in v["variants"]:
            if var.get("mesh") == mesh:
                return v, FOLDER_FLORA
    if mesh in COVER:
        return COVER[mesh], COVER[mesh].get("folder", FOLDER_FLORA)
    if mesh in ROCKS:
        return ROCKS[mesh], ROCKS[mesh].get("folder", FOLDER_ROCKS)
    return None, None


def ue_path(mesh):
    """'/Game/Meshes/<Bucket>/<Mesh>.<Mesh>' for a built mesh name."""
    _, folder = _entry(mesh)
    if folder is None:
        raise KeyError("not a catalog mesh: %s" % mesh)
    bucket = BUCKETS[folder]
    return "/Game/Meshes/%s/%s.%s" % (bucket, mesh, mesh)


def built_meshes():
    """Every mesh this pass builds, in build order: species primaries and
    their built variants, then cover, then rocks."""
    out = []
    for v in SPECIES.values():
        for var in v["variants"]:
            if var.get("build") and var.get("mesh"):
                out.append(var["mesh"])
    out.extend(COVER)
    out.extend(ROCKS)
    return out


def harvestable_meshes():
    """The species primaries (placed only by AQRResourceStreamer)."""
    return [v["mesh"] for v in SPECIES.values()]


def all_meshes():
    """Alias kept for the editor scripts: same as built_meshes()."""
    return built_meshes()


def palette_paths(profile):
    """BIOME_PALETTES[profile] with mesh names turned into UE asset paths,
    in qr_seed_biome_profiles.py's tuple shape."""
    return [(ue_path(m), w, mn, mx, z, al)
            for (m, w, mn, mx, z, al) in BIOME_PALETTES[profile]]


# ─── Ground: texture families per biome ──────────────────────────────
# What the floor is made of. Every layer is a real Poly Haven ground or
# rock scan. Its colour map is turned to luminance and re-dyed to the
# biome's canon colour script (VB s3), so the scan supplies the real
# relief, roughness and grain while canon supplies the colour.
#
# GROUND_MASTER is the material every family assumes. The existing
# M_QR_Scan uses TexCoord x UVTiling, so on the 8 km dev-map cube one
# texture tile stretches across kilometres. That is the main reason the
# ground does not read as ground. The ground material must:
#   * use world-aligned UVs: tile_m is the real size of one repeat, in
#     metres, on the world XY plane;
#   * blend soil -> slope by the world normal (slope_deg_start/_end), with
#     the slope layer projected triplanar so cliffs do not stretch;
#   * break repetition with two macro passes: a low-frequency world noise
#     (macro_m) that varies brightness and hue by macro_var, and the same
#     soil texture sampled again at 0.37x scale and rotated, lerped in by
#     that noise;
#   * add an optional overlay (dust streaks, frost, sulfur, sparkle)
#     driven by world noise or the soil's cavity (AO) channel.
#
# Layer keys
#   src        SOURCES key ("pht:<id>"). Download at 1k (budget); 2k only
#              where tex_res says so.
#   tile_m     metres per repeat (about the scan's real captured size)
#   desat      0..1 colour removed before the dye (1 = pure luminance)
#   tint       sRGB multiply applied after desaturation
#   brightness extra multiply on the dyed albedo
#   rough_mul  multiply on the scan's roughness (<1 = wetter, glossier)
#   cavity     None or (sRGB, amount): colour pushed into the scan's AO
#              cavities (pale dust in cracks, sulfur in seams)
#   gloss      silica gloss stop for the layer (GLOSS); S0 unless stated
#   notes      art intent

GROUND_MASTER = {
    "name": "M_QR_Ground",
    "uv": "world_aligned_xy",
    "slope_projection": "triplanar",
    "slope_deg_start": 28.0,
    "slope_deg_end": 42.0,
    "macro_m": 37.0,
    "macro_second_scale": 0.37,
    "macro_var": 0.18,
    "replaces": "MI_QR_Scan_GroundForest_x1p0 on the L_DevTest floor; the "
                "keyword BIOME_GROUND list in qr_import_scan_textures.py",
}

_BASALT_DUST = _rgb(0.60, 0.59, 0.56)   # pale mineral dust in basalt cracks

GROUND_FAMILIES = {
    "GroundBasalt": {
        "display": "Fractured basalt shelf",
        "canon": "BasaltShelf: 'matte charcoal with pale dust trapped in cracks'; "
                 "charcoal, ash grey, pale frost (VB s3).",
        "soil": {"src": "pht:rock_ground_02", "tile_m": 3.0, "desat": 0.9,
                 "tint": _rgb(0.30, 0.30, 0.29), "brightness": 0.85, "rough_mul": 1.0,
                 "cavity": (_BASALT_DUST, 0.55),
                 "notes": "fine gravelly soil reads as weathered basalt grit"},
        "slope": {"src": "pht:dark_rock_02", "tile_m": 4.0, "desat": 0.6,
                  "tint": _rgb(0.32, 0.32, 0.31), "brightness": 1.0, "rough_mul": 1.0,
                  "cavity": (_BASALT_DUST, 0.45),
                  "notes": "already black and jointed: the shelf edges"},
        "overlay": None,
    },
    "GroundHardpan": {
        "display": "Wind-scoured hardpan",
        "canon": "WindPlains: 'open hardpan plains carved by steady crosswinds ... "
                 "dust streamers run along the ground'; slate, muted tan (VB s3).",
        "soil": {"src": "pht:dry_ground_01", "tile_m": 4.0, "desat": 0.7,
                 "tint": _rgb(0.52, 0.50, 0.46), "brightness": 0.9, "rough_mul": 1.0,
                 "cavity": None,
                 "notes": "pale cracked crust; slate-tan, never Earth beige"},
        "soil_b": {"src": "pht:mud_cracked_dry_riverbed_002", "tile_m": 2.0, "desat": 0.8,
                   "tint": _rgb(0.44, 0.42, 0.39), "brightness": 0.9, "rough_mul": 1.0,
                   "mix": 0.3, "notes": "deeper polygon cracks in macro-noise patches"},
        "slope": {"src": "pht:dark_rock_02", "tile_m": 4.0, "desat": 0.6,
                  "tint": _rgb(0.34, 0.34, 0.33), "brightness": 1.0, "rough_mul": 1.0,
                  "cavity": (_BASALT_DUST, 0.4)},
        "overlay": {"kind": "dust_streaks", "axis": "+X", "stretch": 12.0,
                    "rgb": _rgb(0.62, 0.60, 0.55), "amount": 0.35,
                    "notes": "streamers stretched along the prevailing wind"},
    },
    "GroundCraterDust": {
        "display": "Compacted crater dust",
        "canon": "CraterFloors: 'layered debris fans, compacted dust, broken mineral "
                 "plates'; dust grey, rusty brown, dull black (VB s3).",
        "soil": {"src": "pht:moon_01", "tile_m": 3.1, "desat": 0.85,
                 "tint": _rgb(0.46, 0.45, 0.43), "brightness": 0.85, "rough_mul": 1.0,
                 "cavity": None, "notes": "fine regolith with small impact pits"},
        "soil_b": {"src": "pht:gray_rocks", "tile_m": 1.8, "desat": 0.9,
                   "tint": _rgb(0.26, 0.25, 0.24), "brightness": 1.0, "rough_mul": 1.0,
                   "mix": 0.25, "notes": "angular debris fans, in macro-noise bands"},
        "slope": {"src": "pht:dark_rock", "tile_m": 4.0, "desat": 0.6,
                  "tint": _rgb(0.30, 0.29, 0.28), "brightness": 1.0, "rough_mul": 1.0,
                  "cavity": (_BASALT_DUST, 0.35)},
        "overlay": {"kind": "macro_tint", "rgb": _rgb(0.46, 0.32, 0.22), "amount": 0.25,
                    "notes": "rusty-brown patches at macro scale"},
    },
    "GroundWetSilt": {
        "display": "Wet black silt",
        "canon": "WetBasins: 'mineral water, silt, moss mats ... damp, stained, slightly "
                 "reflective'; ShallowFens 'ink black, hidden mud shelves'; MeltlineEdges "
                 "'wet stone, drip lines'; CanyonWebs 'dark brown-black, damp green' (VB s3).",
        "soil": {"src": "pht:brown_mud_03", "tile_m": 1.3, "desat": 0.7,
                 "tint": _rgb(0.20, 0.18, 0.16), "brightness": 0.8, "rough_mul": 0.55,
                 "cavity": None,
                 "notes": "glossy wet mud with puddle pockets; the scan's puddles "
                          "keep their low roughness"},
        "soil_b": {"src": "pht:brown_mud_rocks_01", "tile_m": 1.3, "desat": 0.75,
                   "tint": _rgb(0.22, 0.20, 0.18), "brightness": 0.85, "rough_mul": 0.7,
                   "mix": 0.3, "notes": "gravelly damp stone ground; mix per profile"},
        "slope": {"src": "pht:lichen_rock", "tile_m": 2.0, "desat": 0.7,
                  "tint": _rgb(0.24, 0.22, 0.20), "brightness": 0.9, "rough_mul": 0.7,
                  "cavity": None,
                  "notes": "layered brown-black rock; its lichen dyed mineral grey"},
        "overlay": {"kind": "stain", "rgb": _rgb(0.30, 0.38, 0.32), "amount": 0.2,
                    "notes": "olive-teal mineral staining in low macro areas"},
    },
    "GroundThermal": {
        "display": "Ceramic vent crust",
        "canon": "ThermalCracks: 'glowing seams, ceramic crust, and mineral runoff'; "
                 "sulfur yellow, ember orange, black rock. SulfurRock: 'chalky "
                 "heat-burned stone' (VB s3).",
        "soil": {"src": "pht:rock_boulder_cracked", "tile_m": 1.4, "desat": 0.9,
                 "tint": _rgb(0.17, 0.16, 0.15), "brightness": 0.85, "rough_mul": 0.9,
                 "cavity": (_rgb(0.78, 0.68, 0.26), 0.5),
                 "notes": "polygon-cracked crust, soot black, sulfur in every crack"},
        "soil_b": {"src": "pht:rock_boulder_dry", "tile_m": 1.8, "desat": 0.8,
                   "tint": _rgb(0.80, 0.76, 0.58), "brightness": 0.85, "rough_mul": 1.0,
                   "mix": 0.2, "notes": "chalky sulfur-white patches"},
        "slope": {"src": "pht:dark_rock", "tile_m": 3.0, "desat": 0.7,
                  "tint": _rgb(0.22, 0.20, 0.19), "brightness": 1.0, "rough_mul": 1.0,
                  "cavity": (_rgb(0.50, 0.26, 0.10), 0.3)},
        "overlay": {"kind": "seam_glow", "rgb": _rgb(1.0, 0.45, 0.12), "nits": 0.0,
                    "notes": "ember-orange tint in the deepest cracks; colour only, no "
                             "emissive (vent glow belongs to the vent set pieces)"},
    },
    "GroundGlassSand": {
        "display": "Black glass sand",
        "canon": "GlassDunes: 'dune fields of translucent particulate glass and polished "
                 "wave ridges ... catches hard highlights'; smoke black, pale glass, "
                 "silver-blue (VB s3).",
        "soil": {"src": "pht:damp_sand", "tile_m": 2.0, "desat": 1.0,
                 "tint": _rgb(0.11, 0.11, 0.12), "brightness": 1.0, "rough_mul": 0.45,
                 "cavity": None, "gloss": "S2",
                 "notes": "wind ripples from the scan; glass grains = low roughness"},
        "slope": {"src": "pht:dark_rock", "tile_m": 3.0, "desat": 0.9,
                  "tint": _rgb(0.14, 0.14, 0.15), "brightness": 1.0, "rough_mul": 0.4,
                  "cavity": None, "gloss": "S2",
                  "notes": "wind-polished dark glass outcrop"},
        "overlay": {"kind": "sparkle", "cell_m": 0.0015, "density": 0.08,
                    "rgb": _rgb(0.80, 0.86, 0.92),
                    "notes": "glass-grain glints that read silver-blue under the sky"},
    },
    "GroundMossMat": {
        "display": "Dark moss mat",
        "canon": "MossFields: 'low spongey expanses of dark moss, nodule growths, and "
                 "soft depressions'; deep green-black, pale teal, mineral grey (VB s3).",
        "soil": {"src": "pht:mossy_rock", "tile_m": 3.0, "desat": 0.6,
                 "tint": _rgb(0.16, 0.22, 0.18), "brightness": 0.7, "rough_mul": 1.0,
                 "cavity": (_rgb(0.42, 0.44, 0.43), 0.3),
                 "notes": "moss cushions dyed green-black; rock showing through "
                          "becomes the canon mineral grey"},
        "slope": {"src": "pht:lichen_rock", "tile_m": 2.0, "desat": 0.8,
                  "tint": _rgb(0.24, 0.25, 0.24), "brightness": 0.9, "rough_mul": 1.0,
                  "cavity": None},
        "overlay": {"kind": "macro_tint", "rgb": _rgb(0.32, 0.52, 0.50), "amount": 0.15,
                    "notes": "pale teal patches on raised macro areas"},
    },
    "GroundIronOxide": {
        "display": "Iron-oxide ridge soil",
        "canon": "MagneticRidges: 'metallic dust, ferric blooms, compass-distorting "
                 "stone fins'; iron red, gunmetal, violet shadow. IronBasalt: 'reddish "
                 "weathering ... metallic glint' (VB s3).",
        "soil": {"src": "pht:red_mud_stones", "tile_m": 1.5, "desat": 0.3,
                 "tint": _rgb(0.80, 0.70, 0.66), "brightness": 0.7, "rough_mul": 1.0,
                 "cavity": None,
                 "notes": "keeps the scan's real iron red, darkened; stones pushed "
                          "toward gunmetal"},
        "slope": {"src": "pht:tiger_rock", "tile_m": 2.5, "desat": 0.2,
                  "tint": _rgb(0.75, 0.68, 0.66), "brightness": 0.7, "rough_mul": 1.0,
                  "cavity": None,
                  "notes": "rust-brown weathering over black: iron-rich basalt"},
        "overlay": {"kind": "iron_flecks", "cell_m": 0.002, "density": 0.06,
                    "metal": 1.0, "rgb": _rgb(0.30, 0.31, 0.33),
                    "notes": "magnetite dust glints (metallic)"},
    },
    "GroundFrost": {
        "display": "Frost crust over basalt",
        "canon": "ColdBasins: 'trapped cold fog, frost crust, quiet mineral ponds'; frost "
                 "white, steel blue, black basalt. HighRims: frost grey, hard black, "
                 "white edge light (VB s3).",
        "soil": {"src": "pht:snow_03", "tile_m": 2.0, "desat": 0.85,
                 "tint": _rgb(0.80, 0.84, 0.88), "brightness": 0.9, "rough_mul": 0.9,
                 "cavity": None,
                 "notes": "thin dirty frost crust, steel-blue cast; the scan's dirt "
                          "shows through as black basalt grit"},
        "soil_b": {"src": "pht:rock_ground_02", "tile_m": 3.0, "desat": 0.9,
                   "tint": _rgb(0.28, 0.28, 0.29), "brightness": 0.85, "rough_mul": 1.0,
                   "mix": 0.4, "notes": "bare basalt grit between frost patches"},
        "slope": {"src": "pht:dark_rock_02", "tile_m": 4.0, "desat": 0.7,
                  "tint": _rgb(0.30, 0.31, 0.33), "brightness": 1.0, "rough_mul": 1.0,
                  "cavity": (_rgb(0.82, 0.86, 0.90), 0.4),
                  "notes": "frost packed into the joints"},
        "overlay": None,
    },
}

BIOME_GROUND = {
    "BP_BasaltShelf":    "GroundBasalt",
    "BP_WindPlains":     "GroundHardpan",
    "BP_MeltlineEdges":  "GroundWetSilt",
    "BP_CraterFloors":   "GroundCraterDust",
    "BP_WetBasins":      "GroundWetSilt",
    "BP_ShallowFens":    "GroundWetSilt",
    "BP_ThermalCracks":  "GroundThermal",
    "BP_GlassDunes":     "GroundGlassSand",
    "BP_MossFields":     "GroundMossMat",
    "BP_MagneticRidges": "GroundIronOxide",
    "BP_HighRims":       "GroundFrost",
    "BP_ColdBasins":     "GroundFrost",
    "BP_CanyonWebs":     "GroundWetSilt",
    "BP_RidgeShadows":   "GroundBasalt",
}

# Per-profile adjustments on top of the family. Keys: tint_mul (sRGB
# multiply on both layers), brightness (multiply), rough_mul (multiply,
# <1 = wetter), soil_b_mix (overrides the family's soil_b "mix"),
# overlay_amount (overrides the overlay amount).
GROUND_PROFILE_TWEAKS = {
    "BP_RidgeShadows":   {"tint_mul": _rgb(0.92, 0.95, 1.05), "brightness": 0.9,
                          "note": "cobalt shadow cast"},
    "BP_WetBasins":      {"soil_b_mix": 0.15, "overlay_amount": 0.3,
                          "note": "olive-teal stains, mostly open mud"},
    "BP_ShallowFens":    {"tint_mul": _rgb(0.85, 0.88, 0.88), "rough_mul": 0.8,
                          "soil_b_mix": 0.0, "note": "ink black, wettest"},
    "BP_MeltlineEdges":  {"soil_b_mix": 0.55, "tint_mul": _rgb(1.0, 0.97, 0.92),
                          "note": "brown-black damp stone, muted amber"},
    "BP_CanyonWebs":     {"soil_b_mix": 0.45, "brightness": 0.85,
                          "note": "dark ravine floor, damp green stains"},
    "BP_HighRims":       {"soil_b_mix": 0.65, "brightness": 1.05,
                          "note": "more bare rock than frost; hard black"},
    "BP_ColdBasins":     {"soil_b_mix": 0.25, "note": "mostly frost crust"},
}


# ─── Helpers that need the ground data ──────────────────────────────

def cpp_default_mesh(species_id):
    """The DefaultMesh soft path the species' C++ constructor should set,
    e.g. TEXT("/Game/Meshes/Flora/SM_FLR_GLASSBARK.SM_FLR_GLASSBARK")."""
    return ue_path(SPECIES[species_id]["mesh"])


def ground_layers(profile):
    """The ground recipe for one BP_* profile: the family's layers with
    GROUND_PROFILE_TWEAKS applied. Returns {"family", "soil", "soil_b",
    "slope", "overlay"}; absent layers are None. Colours stay sRGB."""
    fam_name = BIOME_GROUND[profile]
    fam = GROUND_FAMILIES[fam_name]
    tw = GROUND_PROFILE_TWEAKS.get(profile, {})
    out = {"family": fam_name}
    for key in ("soil", "soil_b", "slope"):
        layer = fam.get(key)
        if layer is None:
            out[key] = None
            continue
        layer = dict(layer)
        if "tint_mul" in tw:
            layer["tint"] = _rgb(*(a * b for a, b in zip(layer["tint"], tw["tint_mul"])))
        layer["brightness"] = round(layer.get("brightness", 1.0) * tw.get("brightness", 1.0), 3)
        layer["rough_mul"] = round(layer.get("rough_mul", 1.0) * tw.get("rough_mul", 1.0), 3)
        if key == "soil_b" and "soil_b_mix" in tw:
            layer["mix"] = tw["soil_b_mix"]
        out[key] = layer
    ov = fam.get("overlay")
    if ov is not None:
        ov = dict(ov)
        if "overlay_amount" in tw:
            ov["amount"] = tw["overlay_amount"]
    out["overlay"] = ov
    return out


# ─── External sources (every id referenced above) ───────────────────
# All CC0. "capture": "scan" = photographed / photogrammetry (Poly Haven
# models and textures are scans; the ambientCG sets were checked against
# its API creationMethod). "verified" = what the Poly Haven files API
# offered on 2026-12-11 (models: a 2k glTF; textures: the maps
# qr_pbr_pipeline.polyhaven_texture needs). "dims_m" = listing size in
# metres (models: w, d, h of the whole file; the per-object sizes the
# builder uses are in each entry's "scan_node"). Every one also gets a
# line in ART_CREDITS.md.

SOURCES = {
    "acg:Leather037": {"site": "ambientCG", "kind": "material", "licence": "CC0",
        "url": "https://ambientcg.com/a/Leather037",
        "capture": "scan", "verified": "1K-JPG cached in Saved/QRArtCache",
        "use": "fungal and membrane skin relief: Mawcap, Rustcap caps, Silk Cyst cysts, amber "
               "fungus, Blackstem cones"},
    "acg:Moss001": {"site": "ambientCG", "kind": "material", "licence": "CC0",
        "url": "https://ambientcg.com/a/Moss001",
        "capture": "scan", "verified": "API: colour/normal/rough/displacement/AO",
        "use": "moss cushions SM_NAT_MOSS_DARK / SM_NAT_MOSS_TEAL and the Nullmint bed "
               "(colour, normal, displacement)"},
    "ph:anthurium_botany_01": {"site": "Poly Haven", "kind": "model", "licence": "CC0",
        "url": "https://polyhaven.com/a/anthurium_botany_01",
        "capture": "scan", "verified": "gltf 2k",
        "dims_m": (2.81, 1.8, 0.51),
        "use": "leaf venation texture for LEAF_GLASS panes and the Knifeleaf blade relief "
               "(texture only: its geometry is alpha-MASK cards)"},
    "ph:bark_debris_01": {"site": "Poly Haven", "kind": "model", "licence": "CC0",
        "url": "https://polyhaven.com/a/bark_debris_01",
        "capture": "scan", "verified": "gltf 2k",
        "dims_m": (1.21, 0.67, 0.11),
        "use": "SM_NAT_LITTER_BRANCHES bark chunks"},
    "pht:bark_platanus": {"site": "Poly Haven", "kind": "texture", "licence": "CC0",
        "url": "https://polyhaven.com/a/bark_platanus",
        "capture": "scan", "verified": "Diffuse+nor_gl+rough at 1k+2k",
        "dims_m": (1.5, 1.5),
        "use": "Glassbark bark macro relief (under rm:native_bark)"},
    "pht:bark_willow_02": {"site": "Poly Haven", "kind": "texture", "licence": "CC0",
        "url": "https://polyhaven.com/a/bark_willow_02",
        "capture": "scan", "verified": "Diffuse+nor_gl+rough at 1k+2k",
        "dims_m": (2.15, 2.15),
        "use": "Smokebark bark"},
    "ph:boulder_01": {"site": "Poly Haven", "kind": "model", "licence": "CC0",
        "url": "https://polyhaven.com/a/boulder_01",
        "capture": "scan", "verified": "gltf 2k",
        "dims_m": (1.27, 1.83, 1.0),
        "use": "SM_NAT_BOULDER_BASALT; Meltpod Rind host rock"},
    "pht:brown_mud_02": {"site": "Poly Haven", "kind": "texture", "licence": "CC0",
        "url": "https://polyhaven.com/a/brown_mud_02",
        "capture": "scan", "verified": "Diffuse+nor_gl+rough at 1k+2k",
        "dims_m": (1.3, 1.3),
        "use": "Spiral Reed root bed"},
    "pht:brown_mud_03": {"site": "Poly Haven", "kind": "texture", "licence": "CC0",
        "url": "https://polyhaven.com/a/brown_mud_03",
        "capture": "scan", "verified": "Diffuse+nor_gl+rough at 1k+2k",
        "dims_m": (1.3, 1.3),
        "use": "wet black silt: GroundWetSilt soil; Mawcap, Ironbrine, Blackstem and amber-"
               "fungus bases"},
    "pht:brown_mud_rocks_01": {"site": "Poly Haven", "kind": "texture", "licence": "CC0",
        "url": "https://polyhaven.com/a/brown_mud_rocks_01",
        "capture": "scan", "verified": "Diffuse+nor_gl+rough at 1k+2k",
        "dims_m": (1.3, 1.3),
        "use": "GroundWetSilt soil_b"},
    "pht:burned_ground_01": {"site": "Poly Haven", "kind": "texture", "licence": "CC0",
        "url": "https://polyhaven.com/a/burned_ground_01",
        "capture": "scan", "verified": "Diffuse+nor_gl+rough at 1k+2k",
        "dims_m": (1.0, 1.0),
        "use": "Resin Chimney crust mound; Cinder Thorn ash-pod relief"},
    "ph:calathea_orbifolia_01": {"site": "Poly Haven", "kind": "model", "licence": "CC0",
        "url": "https://polyhaven.com/a/calathea_orbifolia_01",
        "capture": "scan", "verified": "gltf 2k",
        "dims_m": (2.49, 1.19, 0.42),
        "use": "alternate leaf venation texture for LEAF_GLASS"},
    "ph:cheiridopsis_succulent": {"site": "Poly Haven", "kind": "model", "licence": "CC0",
        "url": "https://polyhaven.com/a/cheiridopsis_succulent",
        "capture": "scan", "verified": "gltf 2k",
        "dims_m": (2.16, 0.96, 0.27),
        "use": "SM_NAT_PEBBLE_SUCCULENT geometry (flower-free node f); papillate relief on the"
               " Lattice Bulb skin and crown"},
    "pht:chinese_cedar_bark": {"site": "Poly Haven", "kind": "texture", "licence": "CC0",
        "url": "https://polyhaven.com/a/chinese_cedar_bark",
        "capture": "scan", "verified": "Diffuse+nor_gl+rough at 1k+2k",
        "dims_m": (2.27, 2.27),
        "use": "Velvetspine bark fibre relief"},
    "pht:clean_pebbles": {"site": "Poly Haven", "kind": "texture", "licence": "CC0",
        "url": "https://polyhaven.com/a/clean_pebbles",
        "capture": "scan", "verified": "Diffuse+nor_gl+rough at 1k+2k",
        "dims_m": (2.0, 2.0),
        "use": "Nullmint nodule relief"},
    "ph:crystalline_iceplant": {"site": "Poly Haven", "kind": "model", "licence": "CC0",
        "url": "https://polyhaven.com/a/crystalline_iceplant",
        "capture": "scan", "verified": "gltf 2k",
        "dims_m": (1.69, 0.74, 0.08),
        "use": "SM_NAT_ICEPLANT geometry (node a, alpha-MASK cut to geometry)"},
    "pht:damp_sand": {"site": "Poly Haven", "kind": "texture", "licence": "CC0",
        "url": "https://polyhaven.com/a/damp_sand",
        "capture": "scan", "verified": "Diffuse+nor_gl+rough at 1k+2k",
        "dims_m": (2.04, 2.04),
        "use": "GroundGlassSand soil (wind ripples)"},
    "pht:dark_rock": {"site": "Poly Haven", "kind": "texture", "licence": "CC0",
        "url": "https://polyhaven.com/a/dark_rock",
        "capture": "scan", "verified": "Diffuse+nor_gl+rough at 1k+2k",
        "dims_m": (2.42, 2.42),
        "use": "slope layer of GroundCraterDust, GroundThermal, GroundGlassSand; Knifeleaf "
               "crown"},
    "pht:dark_rock_02": {"site": "Poly Haven", "kind": "texture", "licence": "CC0",
        "url": "https://polyhaven.com/a/dark_rock_02",
        "capture": "scan", "verified": "Diffuse+nor_gl+rough at 1k+2k",
        "dims_m": (2.0, 2.0),
        "use": "slope layer of GroundBasalt, GroundHardpan, GroundFrost; Ironbrine cup relief"},
    "ph:dead_quiver_trunk": {"site": "Poly Haven", "kind": "model", "licence": "CC0",
        "url": "https://polyhaven.com/a/dead_quiver_trunk",
        "capture": "scan", "verified": "gltf 2k",
        "dims_m": (0.31, 0.27, 2.0),
        "use": "SM_NAT_GLASSBARK_SNAG"},
    "ph:dead_tree_trunk_02": {"site": "Poly Haven", "kind": "model", "licence": "CC0",
        "url": "https://polyhaven.com/a/dead_tree_trunk_02",
        "capture": "scan", "verified": "gltf 2k",
        "dims_m": (4.05, 1.06, 1.06),
        "use": "SM_NAT_DEADFALL_GLASSBARK"},
    "ph:dry_branches_medium_01": {"site": "Poly Haven", "kind": "model", "licence": "CC0",
        "url": "https://polyhaven.com/a/dry_branches_medium_01",
        "capture": "scan", "verified": "gltf 2k",
        "dims_m": (1.06, 1.3, 0.34),
        "use": "SM_NAT_LITTER_BRANCHES branches; Silk Cyst Vine stems"},
    "pht:dry_ground_01": {"site": "Poly Haven", "kind": "texture", "licence": "CC0",
        "url": "https://polyhaven.com/a/dry_ground_01",
        "capture": "scan", "verified": "Diffuse+nor_gl+rough at 1k+2k",
        "dims_m": (4.0, 4.0),
        "use": "GroundHardpan soil"},
    "ph:grass_medium_02": {"site": "Poly Haven", "kind": "model", "licence": "CC0",
        "url": "https://polyhaven.com/a/grass_medium_02",
        "capture": "scan", "verified": "gltf 2k",
        "dims_m": (3.58, 1.41, 1.45),
        "use": "blade atlas for the SM_NAT_WINDGRASS ribbons; fibre relief for Spiral Reed, "
               "Blackstem Reed, Lattice stalks, Ferric Bloom stems (texture only: its tufts "
               "are alpha-BLEND cards)"},
    "pht:gray_rocks": {"site": "Poly Haven", "kind": "texture", "licence": "CC0",
        "url": "https://polyhaven.com/a/gray_rocks",
        "capture": "scan", "verified": "Diffuse+nor_gl+rough at 1k+2k",
        "dims_m": (1.8, 1.8),
        "use": "GroundCraterDust soil_b"},
    "pht:japanese_hackberry_bark": {"site": "Poly Haven", "kind": "texture", "licence": "CC0",
        "url": "https://polyhaven.com/a/japanese_hackberry_bark",
        "capture": "scan", "verified": "Diffuse+nor_gl+rough at 1k+2k",
        "dims_m": (1.89, 1.89),
        "use": "Asterbark bark relief"},
    "pht:lichen_rock": {"site": "Poly Haven", "kind": "texture", "licence": "CC0",
        "url": "https://polyhaven.com/a/lichen_rock",
        "capture": "scan", "verified": "Diffuse+nor_gl+rough at 1k+2k",
        "dims_m": (2.0, 2.0),
        "use": "slope layer of GroundWetSilt and GroundMossMat"},
    "pht:moon_01": {"site": "Poly Haven", "kind": "texture", "licence": "CC0",
        "url": "https://polyhaven.com/a/moon_01",
        "capture": "scan", "verified": "Diffuse+nor_gl+rough at 1k+2k",
        "dims_m": (3.1, 3.1),
        "use": "GroundCraterDust soil"},
    "ph:moon_rock_02": {"site": "Poly Haven", "kind": "model", "licence": "CC0",
        "url": "https://polyhaven.com/a/moon_rock_02",
        "capture": "scan", "verified": "gltf 2k",
        "dims_m": (0.25, 0.25, 0.2),
        "use": "SM_NAT_ROCK_BASALT_A"},
    "ph:moon_rock_04": {"site": "Poly Haven", "kind": "model", "licence": "CC0",
        "url": "https://polyhaven.com/a/moon_rock_04",
        "capture": "scan", "verified": "gltf 2k",
        "dims_m": (0.12, 0.17, 0.05),
        "use": "SM_NAT_CRYSTAL_LICHEN host chip"},
    "ph:moon_rock_07": {"site": "Poly Haven", "kind": "model", "licence": "CC0",
        "url": "https://polyhaven.com/a/moon_rock_07",
        "capture": "scan", "verified": "gltf 2k",
        "dims_m": (0.1, 0.07, 0.06),
        "use": "SM_NAT_ROCK_BASALT_B"},
    "pht:mossy_rock": {"site": "Poly Haven", "kind": "texture", "licence": "CC0",
        "url": "https://polyhaven.com/a/mossy_rock",
        "capture": "scan", "verified": "Diffuse+nor_gl+rough at 1k+2k",
        "dims_m": (3.0, 3.0),
        "use": "GroundMossMat soil"},
    "ph:mountainside": {"site": "Poly Haven", "kind": "model", "licence": "CC0",
        "url": "https://polyhaven.com/a/mountainside",
        "capture": "scan", "verified": "gltf 2k",
        "dims_m": (10.21, 5.25, 10.53),
        "use": "SM_NAT_CLIFF_BASALT"},
    "pht:mud_cracked_dry_riverbed_002": {"site": "Poly Haven", "kind": "texture", "licence": "CC0",
        "url": "https://polyhaven.com/a/mud_cracked_dry_riverbed_002",
        "capture": "scan", "verified": "Diffuse+nor_gl+rough at 1k+2k",
        "dims_m": (2.0, 2.0),
        "use": "GroundHardpan soil_b"},
    "ph:namaqualand_boulder_03": {"site": "Poly Haven", "kind": "model", "licence": "CC0",
        "url": "https://polyhaven.com/a/namaqualand_boulder_03",
        "capture": "scan", "verified": "gltf 2k",
        "dims_m": (2.41, 3.07, 1.47),
        "use": "SM_NAT_BLOCK_BASALT"},
    "ph:namaqualand_boulder_04": {"site": "Poly Haven", "kind": "model", "licence": "CC0",
        "url": "https://polyhaven.com/a/namaqualand_boulder_04",
        "capture": "scan", "verified": "gltf 2k",
        "dims_m": (2.52, 2.5, 1.9),
        "use": "SM_NAT_BOULDER_IRON"},
    "ph:namaqualand_boulder_05": {"site": "Poly Haven", "kind": "model", "licence": "CC0",
        "url": "https://polyhaven.com/a/namaqualand_boulder_05",
        "capture": "scan", "verified": "gltf 2k",
        "dims_m": (1.36, 0.75, 0.54),
        "use": "SM_NAT_SLAB_SINTER"},
    "ph:namaqualand_boulder_06": {"site": "Poly Haven", "kind": "model", "licence": "CC0",
        "url": "https://polyhaven.com/a/namaqualand_boulder_06",
        "capture": "scan", "verified": "gltf 2k",
        "dims_m": (0.68, 1.21, 0.65),
        "use": "SM_NAT_BOULDER_GLASS (geometry + relief)"},
    "ph:namaqualand_cliff_02": {"site": "Poly Haven", "kind": "model", "licence": "CC0",
        "url": "https://polyhaven.com/a/namaqualand_cliff_02",
        "capture": "scan", "verified": "gltf 2k",
        "dims_m": (20.23, 6.59, 7.19),
        "use": "SM_NAT_SHELF_BASALT"},
    "ph:namaqualand_stones_01": {"site": "Poly Haven", "kind": "model", "licence": "CC0",
        "url": "https://polyhaven.com/a/namaqualand_stones_01",
        "capture": "scan", "verified": "gltf 2k",
        "dims_m": (1.02, 0.11, 0.08),
        "use": "SM_NAT_PEBBLES_BASALT"},
    "pht:palm_bark": {"site": "Poly Haven", "kind": "texture", "licence": "CC0",
        "url": "https://polyhaven.com/a/palm_bark",
        "capture": "scan", "verified": "Diffuse+nor_gl+rough at 1k+2k",
        "dims_m": (1.86, 1.86),
        "use": "Resin Chimney stalks"},
    "pht:pine_bark": {"site": "Poly Haven", "kind": "texture", "licence": "CC0",
        "url": "https://polyhaven.com/a/pine_bark",
        "capture": "scan", "verified": "Diffuse+nor_gl+rough at 1k+2k",
        "dims_m": (2.0, 2.0),
        "use": "Slagroot bark plate relief"},
    "pht:red_mud_stones": {"site": "Poly Haven", "kind": "texture", "licence": "CC0",
        "url": "https://polyhaven.com/a/red_mud_stones",
        "capture": "scan", "verified": "Diffuse+nor_gl+rough at 1k+2k",
        "dims_m": (1.5, 1.5),
        "use": "GroundIronOxide soil; Ferric Bloom soil"},
    "ph:rock_07": {"site": "Poly Haven", "kind": "model", "licence": "CC0",
        "url": "https://polyhaven.com/a/rock_07",
        "capture": "scan", "verified": "gltf 2k",
        "dims_m": (0.17, 0.32, 0.14),
        "use": "SM_NAT_ROCK_IRON"},
    "pht:rock_boulder_cracked": {"site": "Poly Haven", "kind": "texture", "licence": "CC0",
        "url": "https://polyhaven.com/a/rock_boulder_cracked",
        "capture": "scan", "verified": "Diffuse+nor_gl+rough at 1k+2k",
        "dims_m": (1.39, 1.39),
        "use": "GroundThermal soil; Meltpod rind craze relief"},
    "pht:rock_boulder_dry": {"site": "Poly Haven", "kind": "texture", "licence": "CC0",
        "url": "https://polyhaven.com/a/rock_boulder_dry",
        "capture": "scan", "verified": "Diffuse+nor_gl+rough at 1k+2k",
        "dims_m": (1.8, 1.8),
        "use": "GroundThermal soil_b"},
    "ph:rock_face_01": {"site": "Poly Haven", "kind": "model", "licence": "CC0",
        "url": "https://polyhaven.com/a/rock_face_01",
        "capture": "scan", "verified": "gltf 2k",
        "dims_m": (7.11, 5.62, 4.98),
        "use": "SM_NAT_OUTCROP_STRATA"},
    "pht:rock_ground": {"site": "Poly Haven", "kind": "texture", "licence": "CC0",
        "url": "https://polyhaven.com/a/rock_ground",
        "capture": "scan", "verified": "Diffuse+nor_gl+rough at 1k+2k",
        "dims_m": (1.5, 1.5),
        "use": "Lattice Bulb soil collar"},
    "pht:rock_ground_02": {"site": "Poly Haven", "kind": "texture", "licence": "CC0",
        "url": "https://polyhaven.com/a/rock_ground_02",
        "capture": "scan", "verified": "Diffuse+nor_gl+rough at 1k+2k",
        "dims_m": (3.0, 3.0),
        "use": "GroundBasalt soil; GroundFrost soil_b"},
    "pht:rust_coarse_01": {"site": "Poly Haven", "kind": "texture", "licence": "CC0",
        "url": "https://polyhaven.com/a/rust_coarse_01",
        "capture": "scan", "verified": "Diffuse+nor_gl+rough at 1k+2k",
        "dims_m": (2.2, 2.2),
        "use": "Ironbrine rust streaks; Ferric Bloom petal relief"},
    "ph:searsia_lucida": {"site": "Poly Haven", "kind": "model", "licence": "CC0",
        "url": "https://polyhaven.com/a/searsia_lucida",
        "capture": "scan", "verified": "gltf 2k",
        "dims_m": (4.78, 2.84, 2.34),
        "use": "Sour Lantern Berry branching (SM_FLR_SOUR_LANTERN_BERRY)"},
    "pht:snow_03": {"site": "Poly Haven", "kind": "texture", "licence": "CC0",
        "url": "https://polyhaven.com/a/snow_03",
        "capture": "scan", "verified": "Diffuse+nor_gl+rough at 1k+2k",
        "dims_m": (2.0, 2.0),
        "use": "GroundFrost soil"},
    "pht:tiger_rock": {"site": "Poly Haven", "kind": "texture", "licence": "CC0",
        "url": "https://polyhaven.com/a/tiger_rock",
        "capture": "scan", "verified": "Diffuse+nor_gl+rough at 1k+2k",
        "dims_m": (2.55, 2.55),
        "use": "GroundIronOxide slope"},
    "ph:tree_stump_01": {"site": "Poly Haven", "kind": "model", "licence": "CC0",
        "url": "https://polyhaven.com/a/tree_stump_01",
        "capture": "scan", "verified": "gltf 2k",
        "dims_m": (1.43, 1.59, 0.57),
        "use": "SM_NAT_STUMP_SMOKEBARK; root-flare relief on the Slagroot pedestal"},
    "ph:tree_stump_02": {"site": "Poly Haven", "kind": "model", "licence": "CC0",
        "url": "https://polyhaven.com/a/tree_stump_02",
        "capture": "scan", "verified": "gltf 2k",
        "dims_m": (1.52, 1.39, 0.52),
        "use": "Rustcap Fungus host stump (SM_FLR_RUSTCAP_FUNGUS)"},
    "ph:wild_rooibos_bush": {"site": "Poly Haven", "kind": "model", "licence": "CC0",
        "url": "https://polyhaven.com/a/wild_rooibos_bush",
        "capture": "scan", "verified": "gltf 2k",
        "dims_m": (2.29, 0.85, 0.54),
        "use": "Cinder Thorn (SM_FLR_CINDER_THORN) and SM_NAT_SHRUB_DRY"},
}
