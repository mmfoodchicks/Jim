# First Impact | Meridian’s Threshold

[Editable Blender scene](QR_Impact01.blend) · [FBX export, maps and manifest](QR_Impact01.zip)

![Cradle 614, separate lid and emergency kit](QR_Cradle.jpg)

The prologue places the survivor in B4, Cryo Bay C. Keep 614 unique. The release handle, cracked viewport, empty restraints and bright tethered kit give the player a short visual path from the pod to supplies. The shared UCAV markings tie the wreckage together. The intact label belongs on the survivor’s pod only.

## Dressing the clearing

![Cryo cluster, broken console and passenger luggage](QR_Fan.jpg)
![Hull breach and damaged relay](QR_Breach.jpg)

Use the separate lid as ejected debris. Its origin matches the cradle frame, so lower it about 73 cm for ground placement on level terrain. The preview places the kit at Blender local (54, −94, 0) cm with −9.2° Z rotation relative to the cradle. Check axis conversion and tether contact after import. The cord is static. Use the cluster for background pods and keep the standalone case for individual dressing.

For Claude, test these visual substitutions locally in QRCrashClearing::BuildWreck. The maximum dimensions match the current fit targets. Recheck burial after terrain alignment, especially the low relay and luggage. Keep existing loot anchors accessible and avoid double collision.

| Existing mesh | Candidate | Max cm | Old sink cm |
|---|---|---:|---:|
| SM_POI_CryoPodCluster | SM_QR_CryoFan | 560 | 34 |
| SM_POI_AvionicsWreck | SM_QR_SpineBreach | 1130 | 180 |
| SM_POI_CommsRelayDebris | SM_QR_TallfallRelay | 580 | 95 |
| SM_POI_LuggageWreck | SM_QR_LuggageSpill | 305 | 31 |

## Two landmarks

![Command bridge with a cyan window band and aerials](QR_Bridge.jpg)
![Engineering manifold with three amber cores](QR_Core.jpg)

Use BridgeProw for MajorCrash_CommandBridge and CoreManifold for MajorCrash_EngineeringCore. The low cyan bridge and stacked amber cylinders should remain distinguishable at dusk and through trees. Fit each exterior independently to 18 m, center the XY bounds and keep the existing interior route clear at local X 14–34 m. Check walkable approaches, sightlines and navigation at both sites.

## Import and review

1. Extract QR_Impact01.zip under QuietRiftEnigma/Content/Meshes. The top level contains Impact01.json and poi_props. Leave QR_PBR_Manifest.json intact.
2. Use the [existing selective import procedure](../../Forest/Shelf01/Shelf01.md#import-with-existing-tools) with Impact01.json in place of Shelf01.json. Expect 11 records in /Game/Meshes/POIProps. Start clean because the importer can refresh shared master materials.
3. Check M_Impact01 on every asset. The shared 1024² set uses sRGB base color, DirectX normal, linear occlusion/roughness/metalness and emissive with strength 3. Blender has the OpenGL normal packed. Inspect label bleed at distance, edge highlights in shade and emissive brightness at night.
4. Blender 4.3.2 FBX readback passed dimensions, triangle counts, UV bounds, material slot, closed geometry, positive volume and convex UCX tests. Verify simple collision in Unreal, including the open pod, hull floor and cable clearances. UCX shapes are coarse. The Blender layout separates render meshes for inspection. The hidden UCX objects are parented to each mesh. Unhide them and reset the parent location to zero before exporting a selection.

This is a static source pack. Glass is opaque, lights are steady and the previews use a studio floor. Unreal import, placement, pickup behavior, lid motion, light flicker, terrain scars, smoke and embers remain separate work. Review close-up texture density before final art approval.

## Mesh inventory

| Mesh | XYZ cm | Triangles | UCX |
|---|---|---:|---:|
| SM_QR_Cradle614 | 264.6 × 118.0 × 93.09 | 3,510 | 3 |
| SM_QR_Lid614 | 244.0 × 97.8 × 33.75 | 900 | 1 |
| SM_QR_TorporKit | 92.34 × 55.47 × 49.7 | 838 | 1 |
| SM_QR_PassengerCase | 80.1 × 63.55 × 35.6 | 836 | 1 |
| SM_QR_CryoFan | 560.0 × 324.44 × 171.91 | 14,116 | 15 |
| SM_QR_LuggageSpill | 305.0 × 202.92 × 70.27 | 3,696 | 5 |
| SM_QR_SpineBreach | 1130.0 × 614.63 × 447.15 | 9,976 | 14 |
| SM_QR_TallfallRelay | 580.0 × 170.69 × 188.11 | 5,834 | 2 |
| SM_QR_BrokenConsole | 146.4 × 80.7 × 126.59 | 2,804 | 2 |
| SM_QR_BridgeProw | 1800.0 × 846.51 × 827.57 | 10,992 | 4 |
| SM_QR_CoreManifold | 1800.0 × 1057.52 × 1022.49 | 21,204 | 3 |
