# Ring B | Galley Three to Whitebox

![Galley and cryo ribs with damaged pressure skin](QR_Span.jpg)

[Blender source](QR_Rib02.blend) · [B3 meshes](QR_Rib02_B3.zip) · [B4 meshes](QR_Rib02_B4.zip) · [Maps and manifest](QR_Rib02_Maps.zip)

This art assembly represents two neighboring bays of the [480 m Meridian](../Meridian.md). The teal side is civilian. The orange side contains emergency systems and medical spaces. The silhouette follows the 112 m walking radius for 56 m of arc. The deck rises about 3.5 m at each end relative to the center. Use debris or earth to support the ends when placing a grounded wreck.

![Exposed decks with the two fracture meshes hidden](QR_Open.jpg)

## Walk the assembly

![Main Street and the pressure joint](QR_Street.jpg)

Follow Main Street through the pressure frame. The center joint is Blender X zero. The prologue's 28 m mark corresponds to that joint. The front corridor runs from Y 0 to 3 m. There are two routes upstairs at arc stations −9 m and +21 m. Each has two flights. The deck floors are 3.4 m apart. Crew lockers and utility equipment on the upper decks are an art proposal.

![Galley Three tables, benches and place settings](QR_Galley.jpg)

In Galley Three the abandoned cups, bags and papers give the tables human scale. The rest of B3 has seating and window panels. This is a damaged slice, with simplified lounge dressing and no working observation cupola.

![Cryo Bay C with vacancies](QR_Banks.jpg)

Cryo Bay C has two banks of twelve stations. Seven places are empty, including the second position in the front bank for 614. Keep that pod at First Impact. The rear row is raised 60 cm. These are static background pods.

![Whitebox medical beds and storage](QR_Whitebox.jpg)

Whitebox occupies the far end of B4. The upper levels are lightly furnished. Keep the curved deck geometry when adding room detail. The previews use studio lighting and a plain ground plane. They show Blender geometry before Unreal import.

## Claude handoff

1. Extract all three archives into QuietRiftEnigma/Content/Meshes, merging the poi_props directories. Check for Rib02.json, 15 FBXs in poi_props and four T_QR_Rib02 maps in poi_props/Textures. Keep the main project manifest intact.
2. Use the [selective import procedure](../../Forest/Shelf01/Shelf01.md#import-with-existing-tools) with Rib02.json instead of Shelf01.json. Expect 15 records in /Game/Meshes/POIProps. Start clean because the existing importer can refresh shared PBR masters. Check the M_Rib02 slot. BC uses sRGB, N uses DirectX orientation, ORM packs linear occlusion, roughness and metallic. Emissive strength is 3. The editable scene packs the OpenGL normal.
3. Place the 15 meshes at **one identical transform**, scale 1. Keep imported pivots and apply any rotation to the assembly as a whole. Do not recenter meshes individually or use the 18 m landmark fitter. Hide both Fracture pieces to inspect all decks from outside. Their collision must go with them. Keep B4_Main, Crew and Service for the joint between bays.
4. Before placement, check a character against each flight, both landings, curved deck seams, pressure openings and broken edges. Verify UCX import, collision channels, AI navigation, shadow cost, lightmap needs and streaming. Railings, fine debris and much of the furniture use simplified or no blocking. Windows are opaque and fixtures are static. The 1K shared atlas needs close-range review. No custom LOD chain, runtime placement, loot, effects or gameplay changes are included.

## Verification

Blender FBX readback checked dimensions, triangles, slot, UV bounds, closed edges, positive signed volume and convex collision hulls. A separate ray sample against UCX checked 1,883 positions along three corridor centerlines and four stair ramps. Each sample tested ground proximity and overhead clearance at center and eight offsets of 31 cm. No gap or obstruction was detected on those lines. This does not test turns, full capsule sweeps or Unreal movement.

| Mesh | Triangles | UCX |
|---|---:|---:|
| SM_QR_B3_Main | 29,742 | 59 |
| SM_QR_B3_Crew | 30,292 | 60 |
| SM_QR_B3_Service | 27,044 | 59 |
| SM_QR_B3_Cap | 2,520 | 14 |
| SM_QR_B4_Main | 29,442 | 61 |
| SM_QR_B4_Crew | 29,992 | 62 |
| SM_QR_B4_Service | 26,744 | 61 |
| SM_QR_B4_Cap | 2,520 | 14 |
| SM_QR_B3_Galley | 9,500 | 20 |
| SM_QR_B4_CradleBanks | 10,500 | 18 |
| SM_QR_B4_Whitebox | 3,816 | 10 |
| SM_QR_B3_Outfit | 16,884 | 38 |
| SM_QR_B4_Outfit | 16,884 | 38 |
| SM_QR_B3_Fracture | 31,554 | 19 |
| SM_QR_B4_Fracture | 32,094 | 19 |
| Total | 299,528 | 552 |
