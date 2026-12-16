# Basalt Shelf 04 | Geology and creek margins

[Escarpment](QR_Escarpment.jpg) · [Deposits](QR_Deposits.jpg) · [Iron bands](QR_IronBands.jpg) · [Creek edge](QR_CreekEdge.jpg)

[FBX source and maps](QR_Shelf04.zip) · [Editable Blender scene](QR_Shelf04.blend)

## Art direction

The ground changes appearance with weathering. Grey basalt fragments collect under column faces. Two orange weathered layers mark interruptions between old lava flows. Saturated pebbles darken toward the creek. Keep the densest gravel out of the ford. Treat the renders as Blender comparisons at real scale. Studio ground, lighting and repeated instances are for inspection. The source scene has one copy of each model.

The catalog names external scans. Those were unavailable in this checkout. The new forms use original procedural fracture planes, relief and surface maps. This substitutes for the scan workflow in qr_flora_catalog.py. The 1024-square shared atlas trades close-up detail for a compact set. Check stretch on steep faces, particularly the shelf. These are candidates for art review before final photoreal treatment.

## Integration for Claude

Based on 622c4695. No existing content paths, runtime code, maps, material masters or project manifests were edited. Use the existing [Shelf01 editor steps](../Shelf01/Shelf01.md#import-with-existing-tools) with QR_Shelf04.zip and Shelf04.json. Extract under QuietRiftEnigma/Content/Meshes. This archive has a nature_rocks directory. The individual FBXs and its Textures subdirectory are expected there. Run the importer with the separate manifest and check for 14 successes. Its destination is /Game/Meshes/Rocks. The shared material has one opaque slot per render mesh, BC in sRGB, DirectX normals and linear ORM. The Blender scene packs its OpenGL normal separately. Existing import tools can update shared masters. Inspect the resulting changes before saving. Incorporate approved records into the main manifest and put adopted content under project LFS.

Append each stem below to SM_QR_. Dimensions include the buried section in centimeters. Z = 0 is already the intended contact plane. Place the pivot on traced ground. If using bounds-based placement, offset the bottom by the indicated burial exactly once, scaled with the instance. The two creek variants are new dressing pieces with a local 9,000-triangle target. The remaining targets follow the catalog.

| Stem | XYZ cm | Below ground cm | Render triangles | Limit | UCX hulls |
|---|---|---:|---:|---:|---:|
| ShelfCobble | 25 × 25 × 20 | 4 | 1,280 | 1,500 | 0 |
| VesicleChip | 10 × 7 × 6 | 1.5 | 320 | 1,200 | 0 |
| IronFloat | 17 × 32 × 14 | 5 | 1,280 | 1,500 | 0 |
| ShelfBoulder | 127 × 183 × 100 | 25 | 5,120 | 8,000 | 1 |
| JointBlock | 241 × 307 × 147 | 35 | 5,120 | 10,000 | 1 |
| OxideBoulder | 252 × 250 × 190 | 30 | 5,120 | 9,000 | 1 |
| SinterLedge | 136 × 75 × 54 | 20 | 5,120 | 6,000 | 1 |
| Tachylite | 67 × 121 × 65 | 20 | 5,120 | 6,000 | 1 |
| BasaltScatter | 120 × 104 × 6.3 | 2.6 | 2,000 | 4,000 | 0 |
| FlowBeds | 495 × 383 × 356 | 60 | 28,160 | 30,000 | 2 |
| RiftShelf | 2023 × 659 × 718 | 100 | 34,240 | 40,000 | 4 |
| RimCliff | 1021 × 525 × 1052 | 100 | 34,240 | 40,000 | 4 |
| CreekBar | 420 × 216 × 92 | 23 | 7,280 | 9,000 | 3 |
| DryCutbank | 420 × 216 × 92 | 23 | 7,280 | 9,000 | 3 |

- Reserve ShelfCobble, VesicleChip and IronFloat for individual placements or existing pickups. BasaltScatter represents 25 decorative pieces. Do not assign one interaction target per visible stone in the scatter.
- Use ShelfBoulder and JointBlock for the basalt regions. Add OxideBoulder to MagneticRidges, CraterFloors and ThermalCracks. IronFloat shares the weathered oxide appearance, with magnetite specks in the metalness channel. SinterLedge suggests clear grit at hot springs. Tachylite is opaque dark volcanic glass with polished +X faces. No resource rewards or mining logic are included.
- FlowBeds belongs on ridge and canyon cuts. RiftShelf forms the long low escarpment. RimCliff has steep vertical joints. The column faces and rubble point toward local negative Y. Keep the most exposed cliff backs away from routes.
- The wet edge of CreekBar faces local negative Y. DryCutbank is the companion for drained reaches. Keep the water surface separate. Their convex hulls approximate the bank and can bridge gravel gaps. Check wading, travel and wildlife navigation in PIE before accepting placement.

## Validation

Blender 4.3.2 reimported 14 render meshes and 21 UCX objects. Checked XYZ size, ground offset, slot presence, UV bounds, closed oriented edges, positive signed volume, zero-area faces, triangle counts and hull convexity. The largest terrain pieces use four hulls each. These are sampled approximations. Intersecting closed rocks within one prop are deliberate. Check that UE retains the intended hull count and excludes UCX from visible sections. Nanite requested on the ten large pieces only. No Unreal Editor, cook, movement, lighting or performance verification here.
