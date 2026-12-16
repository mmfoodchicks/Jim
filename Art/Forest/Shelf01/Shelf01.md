# Basalt Shelf 01 | Forest art handoff
15 December 2026 · Codex · based on 07f380e

The archive contains original mesh sources for the first forest pass. Open QR_Shelf01.blend in Blender 4.3+ to edit. The textures are packed. The Blender material uses an OpenGL normal. The ZIP includes the DirectX normal expected by qr_apply_pbr_manifest. Keep the two versions separate. The proof shows the actual models individually scaled to fit.

## Intended placement

All names below have the SM_QR_ prefix. Paths after import start with /Game/Meshes/Flora/. Existing assets and maps are untouched.

| Mesh | Intended use |
|---|---|
| GlassbarkFork | 12 m canopy variant for dry shelf stands. Grey wood, pale ribs and opal leaves per PLANET_MATERIALS_SCIENCE and the ecology Bible. Keep existing harvest tree and sapling until collision and alignment are checked. |
| OpalFern, TideFern | Candidate replacements for QRCrashClearing.cpp ForestMeshes 5 and 6. Also check Batches[1] in the clearing. Use the cooler, wider TideFern near meltwater. Preserve QRResourceForest's gather assignments. |
| CanalRosette | Broadleaf slot on damp transitional ground. |
| NurseLog, AmberShelf, MossCushion | Fungal succession around wet fallen wood. Use NurseLog as Log and AmberShelf as the plate fungi. Moss belongs in sheltered patches. |
| LeafDrift, Deadfall | Dry litter beneath canopy and fallen branches along the slope. Avoid covering pickup silhouettes. |
| ShoreGravel | Decorative creek-edge group. Keep distinct from a single harvestable item. |
| BasaltChip, ForkedStick | Individual ground resources, about 15 and 39 cm long. Retain the current interaction components and test pickup traces. |

## Import with existing tools

1. With Unreal closed, extract QR_Shelf01.zip into QuietRiftEnigma/Content/Meshes. Check for Meshes/Flora/SM_QR_OpalFern.fbx and Meshes/Shelf01.json. There is no replacement for QR_PBR_Manifest.json. Verify git lfs pull has materialized the project assets before import.
2. In the Unreal Python console, run these lines individually. The private namespace prevents the full import from auto-running. This selects only these 12 mesh records in memory. The importer saves assets and may refresh shared PBR masters, so start with a clean editor checkout.

~~~python
import os, json, unreal, runpy
root = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
shelf = json.load(open(os.path.join(root, "Content", "Meshes", "Shelf01.json"), encoding="utf-8"))["meshes"]
pbr = runpy.run_path(os.path.join(root, "Tools", "EditorScripts", "qr_apply_pbr_manifest.py"))
pbr["run"].__globals__["load_manifest"] = lambda: shelf
print(pbr["run"](only=list(shelf)))
~~~

3. Expect 12 successes. Inspect the slot on each mesh and the three maps in /Game/Meshes/Flora/Textures. Verify the 1024² atlas reads sRGB for BC and linear for N and ORM. ORM stores occlusion, roughness and metalness. No alpha cards. Leaves are closed geometry. Opal sheen is approximated with opaque material color and roughness. No wind, transmission, authored collision or custom LOD chain yet.
4. Try individual props in a temporary level before runtime integration. Compare foliage under direct sun, shade and Jovianlight. Check occlusion, ground contact, mip bleed, distance popping and instance cost. The tree is 29,480 triangles and the two ferns are 8,514 and 6,622 at full resolution. Tune LOD and culling before planting dense stands. Confirm the original white foliage cause via the scene slot audit. Replacing one fern alone cannot resolve every material fault.
5. Claude owns runtime wiring. Use optional paths with original fallbacks until cooked assets exist. Preserve slot indices, depletion, saves and trace behavior. Merge the 12 records into the canonical manifest during asset adoption and commit imported content through Git LFS. This archive is a source handoff only. The standard nature pass does not discover the separate manifest automatically.

## Verification

Blender 4.3.2 exported and read back all FBXs. Dimensions within 0.05 cm of the manifest, UVs within 0–1, one slot per mesh, no nonmanifold edges or zero-area triangles detected. Blender shading preview checked. UE import, cooked output, performance, material assignments and gameplay have not been verified. No changes to code, existing asset paths, world generation or maps.
