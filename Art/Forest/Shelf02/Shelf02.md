# Basalt Shelf 02 | Glassbark and Lattice Bulb

Art handoff · 15 December 2026 · Original assets for Quiet Rift Enigma

[Canopy comparison](QR_Canopy.jpg) · [Root detail](QR_Roots.jpg) · [Lattice Bulb](QR_Lattice.jpg) · [FBX and textures](QR_Shelf02.zip) · [Blender source](QR_Shelf02.blend)

## 18 December playtest revision

[Same light comparison, original left and revision right](QR_Compare.jpg)

Glassbark retains its milky silica plates and cyan ribs. More gray core shows between flakes, rougher surfaces reduce glare, and leaf tips shift toward bronze and sea green. Changed Rind02 BC, N and ORM plus Spray02 BC and ORM. Confirmed identical leaf opacity, all six FBXs, manifest and Lattice textures. This only affects trees using these slots. Verify in Unreal under direct sun and shade before adjusting exposure.

## Choice of shapes

Prefer these trees over Shelf01 GlassbarkFork for the standard forest. That earlier 12 m model has a broad leaf shape and should remain an optional study. The catalog specifies a clean bole, pale flaking bark, cyan ribs, an open crown and small leaf sprays. The mature crown measures about 5.4 × 5.8 m. The two larger trees carry attached peeling scales and small shed flakes at ground level. Blend ages on the Basalt Shelf and around meltwater. Preserve clear sight lines at the crash and avoid dropping harvested trees on top of decorative ones.

| FBX stem after SM_QR_ | Height | Triangles | Intended use |
|---|---:|---:|---|
| GlassbarkMature | 800 cm | 24,740 | Mature 4-limb canopy |
| GlassbarkYoung | 600 cm | 24,740 | Narrower young stand |
| GlassbarkWhip | 240 cm | 4,452 | Sapling dressing |
| LatticeStand | 70 cm | 10,156 | 18 bulbs on sheltered ground |
| LatticeLow | 50 cm | 13,104 | 24 bulbs on exposed edges |
| LatticeSprout | 35 cm | 4,252 | 6 bulbs in young patches |

The bulb mesh uses the existing qr_build_photoreal_items._lattice_bulb shape with reduced subdivision and bevel segments, frosted skin, charcoal ribs and stems. Two opened bulbs per patch have recessed inner faces. The texture atlas approximates the item shader. Inspect side by side with the harvested tuber before adoption.

## Import and integration

Use the current qr_import_art_packs.py importer in Tools/EditorScripts. Save edits and stop Play first. For an existing import call run(packs=["Shelf02"], biomes=False) in that script’s namespace. For first setup use run() to include the biome update. Check [qr-art] for six Shelf02 meshes. The importer can refresh shared PBR masters.

1. Check /Game/Meshes/Flora and the two material slots on each tree. Rind02 is opaque and Spray02 requires the two-sided masked foliage master with BC alpha. Lattice02 uses one opaque material. Normal maps in the ZIP are DirectX. The packed Blender scene contains OpenGL normals. ORM uses R for occlusion, G for roughness, B for metalness. Painted ribs approximate subsurface depth. No physical transmission or real scan data in this pass.
2. Verify runtime adoption. Keep old paths as fallbacks. Add trunk collision for full trees, check harvest traces on the actors, retain regrowth and existing slot IDs. Do not enable the sapling as an adult harvest tree. Inspect lateral sway, distant card mips and shadows in sun and shade. Profile overdraw at stand density. No custom LODs, UCX or cooked content included.

## Checks

Blender 4.3.2 reimported all six FBXs with the expected dimensions, slot counts and UV range. No zero area faces detected. The only open boundaries were on the intentionally two-sided leaf cards. All three bulb models passed closed-edge checks. The images show the actual Blender meshes in neutral studio lighting. Unreal import, collision, streaming, foliage material behavior and frame cost remain unverified.
