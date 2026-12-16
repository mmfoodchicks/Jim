# Basalt Shelf 03 | Forest floor and decay

[Group render](QR_ForestFloor.jpg) · [Rustcap study](QR_Rustcap.jpg) · [Amber cups](QR_Amber.jpg) · [Packed Blender source](QR_Shelf03.blend) · [FBX and PBR archive](QR_Shelf03.zip)

## Art handoff, 15 December 2026

These are eleven new static meshes. The group render uses actual size with repeated instances, a studio soil plane and lighting for comparison. The source blend holds one of each mesh. The comparison puts habitats side by side. Follow the biome choices below for world dressing.

The intent is to show how wood weathers and where moisture collects. Pair the pale snag with forked wood in lighter clearings. Shift to darker bark, dense moss and Rustcap tiers at the damp margins. Amber cups sit low in wet silt. Keep dry slopes legible by using the low grass clump where stands taper off and leaving patches of bare ground. Decay is authored into individual assets. These meshes do not change over time.

### Mesh guide

Add SM_QR_ to each stem. Dimensions are Blender FBX readback. The budgets come from qr_flora_catalog.py. The rows represent alternative shapes, with no new species IDs.

| Stem | Extent | Tris | Budget | Placement |
|---|---|---:|---:|---|
| RustcapStump | 70 cm tall | 9,324 | 14,000 | MossFields, CanyonWebs. Rotting Smokebark with 20 tiered caps |
| RustcapLog | 35 cm tall | 5,948 | 14,000 | Damp fallen wood, 15 caps |
| RustcapCave | 30 cm tall | 3,840 | 14,000 | Wet rock, 14 caps |
| AmberCups | 15 cm tall | 3,528 | 4,000 | WetBasins, ShallowFens, MossFields. 22 cups and buttons |
| GlassbarkSnag | 2 m tall | 3,104 | 5,000 | BasaltShelf, MeltlineEdges, GlassDunes |
| GlassbarkFall | 4.12 m long | 7,126 | 9,000 | BasaltShelf, MeltlineEdges. Long axis X |
| MossCushionDark | 80 × 60 × 14 cm | 4,482 | 6,000 | MossFields, WetBasins, ColdBasins, ShallowFens |
| MossMatTeal | 120 × 70 × 6 cm | 4,374 | 6,000 | MeltlineEdges, ShallowFens, CanyonWebs, WetBasins, MossFields |
| PebblePair | 45 × 40 × 23 cm | 1,976 | 4,000 | GlassDunes, CraterFloors, BasaltShelf, HighRims |
| WindTuft | 40 cm tall | 3,952 | 9,000 | WindPlains, BasaltShelf, CraterFloors, MeltlineEdges |
| WindLeeward | 28 cm tall | 3,952 | 9,000 | Short transition variant of WindTuft |

### Adoption by Claude

Follow [the Shelf01 import steps](../Shelf01/Shelf01.md#import-with-existing-tools) with QR_Shelf03.zip and Shelf03.json in place of the earlier names. The pack stands alone. Extract under QuietRiftEnigma/Content/Meshes. The temporary manifest selects only these eleven meshes. Expected importer result is 11. Verify /Game/Meshes/Flora, /Game/Meshes/Flora/Textures and material assignments. The existing importer may refresh shared masters. Adopt approved assets via LFS and merge the records into the main manifest before future rebuilds.

- The shared 1024 × 1024 Rot03 atlas uses BC sRGB, N DirectX, ORM linear. The blend packs an OpenGL normal. One opaque slot per mesh. Real closed grass blade geometry with static bend toward +X. Keep yaw within about 20 degrees of local wind, with no independent full random rotation.
- Keep toxicity independent of Rustcap appearance. Only assign a gatherable visual to the existing harvest actor. Leave decorative stems out of the resource pool. Keep PebblePair clusters separate from loose BasaltChip pickups so players can distinguish them. No collision primitives, wind animation, custom LODs or runtime references included. Check deadwood hulls and pickup traces during adoption.
- Check sinks and slope clipping. In particular the thin moss mats need gentle surfaces. Inspect grass aliasing, texture bleed at distance, instance cost, snag clearance and navigation around the fork. The budget applies to one source mesh, not the whole stand.

### Validation and limits

Based on the Visual World and Ecology Bible, qr_flora_catalog and PLANET_MATERIALS_SCIENCE. Original procedural geometry and textures substitute for catalog scans absent from the checkout. The atlas trades close-up detail for consistent shading and reuse. Treat these as art candidates. Blender 4.3.2 reimported all eleven FBXs, matching dimensions, slot counts and UV bounds. Edge checks found no nonmanifold edges and no zero-area triangles. These checks allow overlapping closed parts. The ZIP passed its integrity test. No Unreal import, gameplay or performance test was available.
