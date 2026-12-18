# First tools and forest litter

[FBX and PBR archive](QR_Field05.zip) · [Packed Blender source](QR_Field05.blend)

![Stone tools at the same scale](QR_Tools.jpg)

The pick has a long tapered point. The axe has a wider ground edge. Both use a curved wooden haft with a dark grip, narrow crossed bindings and a stone head. The loose flake has an asymmetric ridge. The axe is an alternate to compare with the project's existing SM_WPN_STONE_AXE. Preserve the current item IDs and meshes.

| Suggested item | Mesh | Overall length | BusinessEnd XYZ in local cm |
|---|---|---:|---|
| TOL_STONE_PICK | SM_QR_FieldPick | 67.7 cm | 50.6, 0, −19.4 |
| WPN_STONE_AXE | SM_QR_FieldCelt | 56.2 cm | 42.3, 0, −15.7 |
| TOL_STONE_FLAKE | SM_QR_FieldFlake | 13.9 cm | 10.3, 0, 1.8 |

![Binding detail](QR_Binding.jpg)

The FBXs carry SOCKET_Grip at the origin and SOCKET_BusinessEnd at the intended contact point. Blender +X runs toward the head and +Z is up. Confirm socket names and orientation after Unreal import. Test draw and stow clearance, first-person hand fit, swing contact and observer visibility. The markers do not implement damage or animations.

![Four overlapping ground patches](QR_Understory.jpg)

| Mesh | Suggested placement |
|---|---|
| SM_QR_OpalFall | Thin fallen leaves in canopy gaps |
| SM_QR_RindScrolls | Shallow curls of pale shed bark by Glassbark roots |
| SM_QR_MossFans | Sheltered ground on damp banks |
| SM_QR_SporePins | Sparse amber stalks alongside decomposing timber |

Use the ground patches as nonblocking decoration with short culling distances. Keep interactable pebbles and twigs visible. The preview combines repeated patches under studio lighting. No ground plane is part of the pack.

## Claude handoff

Save work and stop Play. The existing qr_import_art_packs.py discovers Field05. For a selective refresh call run(packs=["Field05"], biomes=False) in its namespace. Check three meshes under /Game/Meshes/Handheld and four under /Game/Meshes/Flora. Inspect M_Field05 on both groups. The shared 1024² atlas uses sRGB base color, DirectX normal and linear ORM. Blender has the OpenGL normal packed.

Blender 4.3.2 reimport checked all seven FBXs for dimensions, triangle counts, material, UV bounds, positive volume, closed edges and nonzero face area. All three tools had the two socket empties. No UCX, custom LODs, equip logic, item table changes or biome changes. Verify performance, hand poses, material assignments and placement in Unreal before adoption.
