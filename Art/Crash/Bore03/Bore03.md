# Bore Eight | Engineering bay

![Bore Eight with torn side plating](QR_Bore.jpg)

[Editable Blender scene](QR_Bore03.blend) · [Eight FBXs, PBR maps and manifest](QR_Bore03.zip)

The Visual World master GDD v1.5 places POI_ENGINEERING_BORE on Razorstone Ridge. This is one workshop from the eight Bores on [Meridian’s Threshold](../Meridian.md). Leave the Nadir Power Cradle for Thermal Cracks. The machinery here represents components under overhaul. The floor plan, twin cylindrical assemblies and overhead hoist are art proposals. Keep the 18 m CoreManifold fragment at its existing landmark.

## Read the space

![Stairs from the open end](QR_Aisle.jpg)

The 42 × 22 m floor plate carries two machine beds, each 13.8 m long. Leave room for torn members outside the frame. The assembly reaches roughly 47.4 × 26 m including damaged edges. In Blender coordinates the open stair approach is at negative X. The damaged wall faces negative Y. The origin lies at floor height beneath the center crossing.

![Central maintenance crossing](QR_Traverse.jpg)

Both 24-step stair flights rise 4.2 m to service galleries. The bridge gives a view of both machine faces and the broken overhead lines. Orange rails mark the route. The crane stays over the west assembly. Keep mobile characters clear of the suspended load silhouette.

![Machine bed and overhead hoist](QR_Overhaul.jpg)

![Service cabinets on the far gallery](QR_Bench.jpg)

Use the cabinets and parts benches as dressing. Claude can add separate salvage actors for tools, wiring, brackets and blueprint references. The GDD lists ACCESS_CUT and ACCESS_POWER. The open structure currently permits approach from several directions, so review gated areas before integrating those requirements.

## Import and checks for Claude

1. Extract QR_Bore03.zip into QuietRiftEnigma/Content/Meshes. Verify Bore03.json and the poi_props directory. Keep the main project manifest intact. Follow the [selective import procedure](../../Forest/Shelf01/Shelf01.md#import-with-existing-tools) using Bore03.json instead of Shelf01.json. Start clean because the importer can refresh shared material masters.
2. Expect eight meshes in /Game/Meshes/POIProps. Use one identical transform at unit scale for all eight. Preserve the common origin. Avoid individual recentering and the 18 m fit. Check M_Bore03 on each mesh, sRGB BC, DirectX N, linear ORM and emissive strength 3. The editable source packs the OpenGL normal. Check label sharpness on the shared 1024² set under gameplay lighting.
3. Verify stair ramps, both landings, railing collision, bridge joins, floor clearance against terrain and NavMesh in Unreal. The two overhead dressing meshes have no UCX. Detailed debris, stairs and the machine shells use partial or simplified blocking. Review culling and LODs before final placement.
4. Blender 4.3.2 reimport passed size, triangle count, material slot, UV bounds, mesh closure, positive volume and UCX convexity tests. UCX rays at 1,195 positions on the ramps, landings, galleries and crossing found support and overhead clearance at center and eight 31 cm offsets. These samples do not test capsule sweeps, turns or actual Unreal traversal.

Static source art only. Studio ground and lighting appear in previews. No map, gameplay, dynamic crane, electrical effects, access logic or loot changes.

| Mesh | Triangles | UCX |
|---|---:|---:|
| SM_QR_Bore08_Frame | 28,020 | 13 |
| SM_QR_Bore08_Galleries | 30,540 | 25 |
| SM_QR_Bore08_WestTrain | 15,116 | 3 |
| SM_QR_Bore08_EastTrain | 15,596 | 3 |
| SM_QR_Bore08_Hoist | 1,972 | 0 |
| SM_QR_Bore08_Shell | 42,608 | 29 |
| SM_QR_Bore08_Rupture | 5,572 | 0 |
| SM_QR_Bore08_Shop | 11,632 | 6 |
| Total | 151,056 | 79 |
