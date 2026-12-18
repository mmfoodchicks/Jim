# Nadir Power Cradle

![Shield and folded wings](QR_Nadir.jpg)

[Source scene](QR_Nadir04.blend) · [FBXs, textures and manifest](QR_Nadir04.zip)

For POI_POWER_CRADLE_NADIR at Thermal Cracks, tier 2–3. Keep the reactor wreck separate from the Razorstone Ridge workshop. The 16.36 m shield, buckled radiator and flattened opposite wing give the landmark an asymmetric silhouette. N4 is a proposed equipment marking. The plinth is 19 by 20 m. Leave extra room on both sides for the radiators.

![Buckled wing](QR_Wing.jpg)

## Import and placement

Use the existing qr_import_art_packs.py importer. A full run includes this folder automatically. For an incremental import after previous packs, call run(packs=["Nadir04"]) in that script's namespace. Verify seven meshes under /Game/Meshes/POIProps and M_Nadir04 with the four shared 1K maps. Preserve their shared pivot and unit scale. The origin is at deck height below the central housing. Approach from Blender negative Y. Check the wing tips and raised hinges against local terrain. Avoid scaling to a generic wreck footprint.

![Service approach](QR_Switchyard.jpg)
![Fuse bank](QR_Fuse.jpg)

Leave both service aisles open. The electrical cabinets, battery trays and disconnected leads are static. Claude can place battery, fuse, regulator and stabilizer reference rewards separately and wire ACCESS_COLD and ACCESS_POWER. No interaction, radiation logic or powered effects are included.

## Verification

Blender FBX readback checked dimensions, triangle counts, material slot, UV bounds, mesh closure, positive volume and convex UCX. Ground and headroom rays passed at 232 points on two aisle centerlines. The wing hulls span missing panels and the hanging wires have no hulls. Verify capsule movement, collision, material response and placement in Unreal. Previews use studio lighting.

| Mesh | Triangles | UCX |
|---|---:|---:|
| SM_QR_Nadir_Plinth | 9,436 | 9 |
| SM_QR_Nadir_Shield | 6,236 | 7 |
| SM_QR_Nadir_Core | 8,500 | 4 |
| SM_QR_Nadir_BuckledWing | 24,876 | 4 |
| SM_QR_Nadir_GroundWing | 24,876 | 4 |
| SM_QR_Nadir_Switchyard | 14,456 | 14 |
| SM_QR_Nadir_FrayedBus | 3,294 | 0 |
