# 11 — Photoreal model pass: Fable diff sign-off

**Scope:**
- C++: `f67963ef..HEAD` on `QRCharacter.cpp/.h` (Grip-socket hold) and `QRWorldItem.cpp`.
- UE Python: `qr_apply_pbr_manifest.py`, plus the skip logic in `qr_seed_items.py` and `qr_build_qr_materials.py`, and `qr_import_wildlife_rigged.py` `fresh`.
- The manifest contract between `qr_pbr_pipeline.py` / `_record_skeletal` and the reader.
- The wildlife static fallback probe.

The Blender builders were verified by rendering, not reviewed here.

## Verdict: no blockers

**Clean:**
- **C++:**
  - `FindSocket` / `RelativeLocation`, the anchor math and the left-hand mirror are all correct.
  - Nothing stale carries over when switching from a socketed mesh to a legacy one; state is reset on every refresh.
  - `HeldItemMesh` is owner-only, so there is no replication impact.
- **UE 5.7 option names:** valid on FbxImportUI, AssetImportTask, the texture properties and MI parameters.
- **Manifest keys, bucket table and `ue_path`:** they match between writer and reader.
- **Texture conventions:**
  - N is DirectX-green, `TC_NORMALMAP`, linear.
  - ORM is `TC_MASKS`, linear, R=AO / G=Rough / B=Metal.
- **Static fallback path:** `/Game/Meshes/Wildlife/SM_*` is covered by the probe.

## Should-fix → resolution (all applied)

| # | Finding | Fix |
|---|---|---|
| 1 | The `M_QR_PBR` defaults were the first mesh's textures, so a slot with a missing N/ORM inherited another mesh's map. If the first slot had no N, the master failed to compile. | Neutral default textures (`T_QR_PBR_Default_{BC,N,ORM}`, written as 4×4 PNGs and imported with the right settings) are used for the master. Every MI now sets all three parameters, falling back to the neutral texture. A recorded PNG that is missing on disk logs a warning. |
| 2 | The texture package came from the mesh's bucket, so creature texture sets shared by the SK and the SM imported twice. | The package now comes from the PNG's own folder via a mirrored `FOLDER_TO_BUCKET`. Each texture imports once per run (`imported_tex` cache). |
| 3 | A manifest still in Git LFS pointer form was silently read as empty: the seeder reimported photoreal meshes and the material pass flat-painted them. | All three readers detect it. `qr_apply_pbr_manifest` logs an error and stops. `qr_seed_items.run` and `qr_build_qr_materials.run` log "run git lfs pull" and abort. |
| 4 | `fresh` ignored the `delete_directory` result, so a locked folder would merge into the old skeleton. | The result is checked; on failure the species is logged and skipped. |
| 5 | Rebuilding `StaticMaterial` / `SkeletalMaterial` from kwargs dropped the import slot name and UV data. | The copied struct's `material_interface` is mutated in place instead. |

## Open: verify in the editor

- Confirm that `SOCKET_Grip` survives FBX import with `combine_meshes=True`. Open one gun in the Static Mesh editor and check the Socket Manager.
- If the socket is missing, the item falls back to the legacy 60 cm fit. It still renders correctly, just at the wrong size.
