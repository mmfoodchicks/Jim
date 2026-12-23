"""
Quiet Rift: Enigma — wire a visible character body onto AQRCharacter.

The C++ AQRCharacter inherits ACharacter, which gives it a Mesh
component (USkeletalMeshComponent), but the project never assigned a
SkeletalMesh or AnimBlueprint to it — so PIE has no visible body.

This script:
  1. Finds the best available SkeletalMesh on disk (mannequin first,
     FuturisticWarrior second, anything else third).
  2. Creates /Game/QuietRift/Characters/BP_QRCharacter as a Blueprint
     child of AQRCharacter.
  3. Sets the inherited Mesh component's SkeletalMesh. NO AnimClass by
     default: AQRCharacter then plays single-node idle / walk / run on
     the body (the set is saved into the BP, matched to the mesh's
     skeleton). run(with_anim_bp=True) attaches ABP_QRPlayer instead --
     only once it has a compiling state machine.
  4. Positions the body roughly under the camera so the user isn't
     standing on their own head.

AQRGameMode is updated separately (C++ side) to prefer BP_QRCharacter
over the bare C++ class when this asset exists.

A richer locomotion set (jump / fall / land) needs a state machine
authored in ABP_QRPlayer by hand -- there's no automatic state-machine
generator -- then a re-run with with_anim_bp=True.

Run from the UE Python console:
  exec(open(r'<Project>/Tools/EditorScripts/qr_create_player_blueprint.py').read())
"""

import unreal


BP_DIR  = "/Game/QuietRift/Characters"
BP_NAME = "BP_QRCharacter"
BP_PATH = "{}/{}".format(BP_DIR, BP_NAME)


# Candidate skeletal-mesh paths, in priority order. First one that
# actually loads wins. Priorities chosen from qr_fab_audit.md verdicts
# (read the pack's `Verdicts` block to see anim count + broken-dep count).
#
# Both /Game/<Pack>/ and /Game/<Pack>/ variants are listed because
# qr_repoint_fab_packs.py moves files between them — whichever location
# the project happens to be in, we pick it up.
SK_CANDIDATES = [
    # ─── Project-native (highest priority — not a Fab pack) ──────────
    # Standard UE5 third-person template imports, if present.
    "/Game/Mannequins/Meshes/SKM_Manny",
    "/Game/Mannequins/Meshes/SKM_Quinn",
    "/Game/Characters/Mannequins/Meshes/SKM_Manny",
    "/Game/Characters/Mannequins/Meshes/SKM_Quinn",

    # ─── ControlRig mannequins (Epic) ───────────────────────────────
    # Same skeleton as the MM_Idle / MM_Walk_Fwd / MM_Run_Fwd set the
    # body plays, and the materials resolve (the FreeAnimsMixPack Manny's
    # textures point at the old /Game/Fabs/ layout and are missing).
    "/Game/ControlRig/Characters/Mannequins/Meshes/SKM_Manny",
    "/Game/ControlRig/Characters/Mannequins/Meshes/SKM_Quinn",

    # ─── RamsterZ_FreeAnims_Volume1 (audit's cleanest pack) ──────────
    # 44 anims, UE4_Mannequin_Skeleton (UE5-compatible), 1 broken dep.
    "/Game/RamsterZ_FreeAnims_Volume1/Demo/Mannequin/Character/Mesh/SK_Mannequin",
    "/Game/RamsterZ_FreeAnims_Volume1/Demo/Mannequin/Character/Mesh/SK_Mannequin",

    # ─── FreeAnimsMixPack (UE5 SK_Mannequin native, 38 anims) ────────
    "/Game/FreeAnimsMixPack/Demo/Mannequins/Meshes/SKM_Manny",
    "/Game/FreeAnimsMixPack/Demo/Mannequins/Meshes/SKM_Manny",
    "/Game/FreeAnimsMixPack/Demo/Mannequins/Meshes/SKM_Quinn",
    "/Game/FreeAnimsMixPack/Demo/Mannequins/Meshes/SKM_Quinn",

    # ─── DeadBodies_Poses_nikoff (Manny_Simple + 30 death poses) ─────
    # Complements the above mannequin pick with corpse poses.
    "/Game/DeadBodies_Poses_nikoff/Demo/Mannequins/Meshes/SKM_Manny_Simple",
    "/Game/DeadBodies_Poses_nikoff/Demo/Mannequins/Meshes/SKM_Manny_Simple",

    # ─── DynamicFalling (Manny_Simple + 10 roll anims) ──────────────
    "/Game/DynamicFalling/Demo/Characters/Mannequins/Meshes/SKM_Manny_Simple",
    "/Game/DynamicFalling/Demo/Characters/Mannequins/Meshes/SKM_Manny_Simple",

    # ─── FuturisticWarrior (37 SK_armor_* costume meshes, custom rig) ─
    # Last-resort: custom SK_FuturisticWarrior_Skeleton won't share
    # anims with the mannequin packs above, but armor variants make
    # nice costume layers once a real player rig exists. Audit shows
    # there is no canonical "SK_FuturisticWarrior" — pick the first
    # armor piece as a renderable fallback.
    "/Game/FuturisticWarrior/Mesh/armor/SK_armor_1",
    "/Game/FuturisticWarrior/Mesh/armor/SK_armor_1",
]


# AnimBlueprint candidates — first that loads wins. Same /Game/ + /Game/
# pairing as SK_CANDIDATES. ABP_QRPlayer (created by qr_create_anim_blueprint.py)
# is always preferred when present because that's the one with the QR-native
# UQRPlayerAnimInstance parent class.
ANIM_BP_CANDIDATES = [
    # Project's own AnimBP (with UQRPlayerAnimInstance parent)
    "/Game/QuietRift/Animations/ABP_QRPlayer",

    # Standard project mannequin AnimBPs from previous imports
    "/Game/Characters/Mannequins/Animations/ABP_Manny",
    "/Game/Mannequins/Animations/ABP_Manny",

    # FreeAnimsMixPack post-process AnimBPs (UE5 Mannequin)
    "/Game/FreeAnimsMixPack/Demo/Mannequins/Rigs/ABP_Manny_PostProcess",
    "/Game/FreeAnimsMixPack/Demo/Mannequins/Rigs/ABP_Manny_PostProcess",
    "/Game/FreeAnimsMixPack/Demo/Mannequins/Rigs/ABP_Quinn_PostProcess",
    "/Game/FreeAnimsMixPack/Demo/Mannequins/Rigs/ABP_Quinn_PostProcess",
]


_AR = None
def _asset_registry():
    global _AR
    if _AR is None:
        _AR = unreal.AssetRegistryHelpers.get_asset_registry()
    return _AR


def _asset_exists(path):
    """AssetRegistry existence check that does NOT trigger a load attempt.
    load_asset() on a missing path logs 'LogStreaming: SkipPackage' warnings,
    so we filter the candidate list down to real assets before touching them.
    Accepts both '/Game/X/Y' and '/Game/X/Y.Y' object-path forms.
    """
    pkg = path.split('.')[0] if '.' in path else path
    ar = _asset_registry()
    asset_data = ar.get_assets_by_package_name(pkg)
    return len(asset_data) > 0


def _skeletal_mesh_has_skeleton(sk_mesh):
    """SkeletalMeshes shipped without an assigned Skeleton asset can't be
    bound to an AnimBlueprint -- UE logs 'has no skeleton' and the BP
    silently loses its anim graph. Filter them out before use."""
    if sk_mesh is None:
        return False
    try:
        skel = sk_mesh.get_editor_property('skeleton')
    except Exception:
        return True  # property not exposed in this UE version -- be permissive
    return skel is not None


def _find_first_loadable(paths, expected_type=None):
    """Walk paths in order; return the first that loads to an asset of
    expected_type (if given), else returns the first that loads to
    anything at all. For SkeletalMesh candidates, also requires the
    mesh to have a bound Skeleton so AnimBlueprints can actually attach.
    """
    want_sk_mesh = (expected_type is unreal.SkeletalMesh)
    for p in paths:
        # Gate every candidate through AssetRegistry first so missing
        # paths don't spam LogStreaming/LogUObjectGlobals warnings on
        # every script run.
        if not _asset_exists(p):
            continue
        asset = unreal.load_asset(p)
        if not asset:
            continue
        if expected_type is not None and not isinstance(asset, expected_type):
            continue
        if want_sk_mesh and not _skeletal_mesh_has_skeleton(asset):
            print("[player-bp] skipping {} -- SkeletalMesh has no skeleton".format(p))
            continue
        return (p, asset)
    return (None, None)


def _scan_for_any_skeletal_mesh():
    """Fall-back: scan /Game for any SkeletalMesh with a bound Skeleton."""
    ar = unreal.AssetRegistryHelpers.get_asset_registry()
    f = unreal.ARFilter(
        class_names=['SkeletalMesh'],
        package_paths=['/Game'],
        recursive_paths=True)
    for ad in ar.get_assets(f):
        p = "{}.{}".format(ad.package_name, ad.asset_name)
        a = unreal.load_asset(p)
        if a and _skeletal_mesh_has_skeleton(a):
            return (p, a)
    return (None, None)


def _ensure_dir(path):
    if not unreal.EditorAssetLibrary.does_directory_exist(path):
        unreal.EditorAssetLibrary.make_directory(path)


def _set_mesh_defaults_on_bp(bp_path, sk_mesh, anim_bp_class):
    """Open the BP's CDO and assign the inherited Mesh component's
    SkeletalMesh + AnimClass. Inherited-component defaults set on the
    CDO propagate to every spawned instance unless an instance overrides
    them."""
    bp = unreal.load_asset(bp_path)
    if not bp:
        print("[player-bp] BP didn't load after create: {}".format(bp_path))
        return False

    generated_cls = bp.generated_class()
    cdo = unreal.get_default_object(generated_cls)
    if not cdo:
        print("[player-bp] no CDO for {}".format(bp_path))
        return False

    # ACharacter's inherited Mesh component name is "CharacterMesh0".
    # Python exposes it via the 'mesh' editor property on the CDO.
    mesh = cdo.get_editor_property('mesh')
    if not mesh:
        print("[player-bp] CDO has no Mesh component? Class hierarchy unexpected.")
        return False

    mesh.set_skeletal_mesh_asset(sk_mesh)
    if anim_bp_class:
        mesh.set_anim_instance_class(anim_bp_class)
    # Drop the mesh ~90 cm so feet land at capsule base rather than
    # floating mid-air on top of the capsule. Use set_editor_property for
    # the CDO defaults rather than the runtime set_relative_* methods --
    # UE 5.x removed the sweep/teleport defaults from those Python bindings
    # and they're the wrong semantics for an edit-time CDO mutation anyway.
    mesh.set_editor_property('relative_location', unreal.Vector(0.0, 0.0, -90.0))
    mesh.set_editor_property('relative_rotation', unreal.Rotator(roll=0.0, pitch=0.0, yaw=-90.0))

    # Standard FPS visibility: third-person body is hidden from the local
    # player (otherwise the first-person camera ends up INSIDE the body's
    # head mesh and the screen goes solid black in PIE), but visible to
    # other clients. ArmsMesh + HeldItemMesh in QRCharacter.cpp are already
    # SetOnlyOwnerSee(true) so the local player still sees their hands +
    # weapon. Set this back to False only if you want a Doom-style
    # see-your-own-body view AND you've moved the camera forward of the
    # head bone.
    mesh.set_only_owner_see(False)
    mesh.set_owner_no_see(True)

    unreal.EditorAssetLibrary.save_asset(bp_path)
    return True


# Third-person single-node set, saved INTO the Blueprint (a stamp on
# the C++ class default doesn't survive an editor restart). Same
# skeleton as the ControlRig body mesh above.
TP_DEFAULTS = (
    ("tp_idle_anim", "/Game/ControlRig/Characters/Mannequins/Animations/Manny/MM_Idle"),
    ("tp_walk_anim", "/Game/ControlRig/Characters/Mannequins/Animations/Manny/MM_Walk_Fwd"),
    ("tp_run_anim",  "/Game/ControlRig/Characters/Mannequins/Animations/Manny/MM_Run_Fwd"),
)


def _stamp_tp_defaults(bp_path, sk_mesh):
    bp = unreal.load_asset(bp_path)
    if not bp:
        return
    cdo = unreal.get_default_object(bp.generated_class())
    try:
        mesh_skel = sk_mesh.get_editor_property("skeleton")
    except Exception:
        mesh_skel = None

    # The Blueprint's defaults are saved only where they differ from the
    # C++ class defaults in memory; qr_assign_npc_appearance may have
    # stamped those with the same anims. Blank them for the save.
    native, stash = None, {}
    try:
        native = unreal.get_default_object(
            unreal.load_object(None, "/Script/QuietRiftEnigma.QRCharacter"))
    except Exception:
        native = None
    props = (("default_body_mesh", None),) + TP_DEFAULTS
    if native:
        for prop, _ in props:
            try:
                stash[prop] = native.get_editor_property(prop)
                native.set_editor_property(prop, None)
            except Exception:
                pass

    stamped = []
    for prop, path in props:
        asset = sk_mesh if path is None else (
            unreal.load_asset(path) if _asset_exists(path) else None)
        if not asset:
            continue
        if path is not None and mesh_skel is not None:
            try:
                if asset.get_editor_property("skeleton") != mesh_skel:
                    print("[player-bp]   {} skipped: {} is on a different skeleton "
                          "than the body mesh (it would T-pose)".format(prop, path))
                    continue
            except Exception:
                pass
        try:
            cdo.set_editor_property(prop, asset)
            stamped.append(prop)
        except Exception as e:
            print("[player-bp]   {} not set: {}".format(prop, e))
    if stamped:
        unreal.EditorAssetLibrary.save_asset(bp_path, only_if_is_dirty=False)
        print("[player-bp] third-person defaults: {}".format(", ".join(stamped)))
    if native:
        for prop, val in stash.items():
            try:
                native.set_editor_property(prop, val)
            except Exception:
                pass


def run(with_anim_bp=False):
    _ensure_dir(BP_DIR)

    # 1. Find SkeletalMesh
    sk_path, sk_mesh = _find_first_loadable(SK_CANDIDATES, unreal.SkeletalMesh)
    if not sk_mesh:
        sk_path, sk_mesh = _scan_for_any_skeletal_mesh()
    if not sk_mesh:
        print("[player-bp] no SkeletalMesh found anywhere under /Game — aborting.")
        return
    print("[player-bp] using SkeletalMesh: {}".format(sk_path))

    # 2. AnimBlueprint: OFF by default. With no AnimClass, AQRCharacter
    #    plays single-node idle / walk / run on the body (stamped below),
    #    the same way the villagers animate. Opt in with
    #    run(with_anim_bp=True) once ABP_QRPlayer has a real, compiling
    #    state machine -- an empty or broken one leaves the body T-posed
    #    and pops "Blueprint Compilation Errors" on every Play.
    ab_class = None
    if with_anim_bp:
        ab_path, ab = _find_first_loadable(ANIM_BP_CANDIDATES, unreal.AnimBlueprint)
        ab_class = ab.generated_class() if ab else None
        if ab:
            print("[player-bp] using AnimBlueprint: {}".format(ab_path))
        else:
            print("[player-bp] no AnimBlueprint found — single-node body anims instead.")

    # 3. Locate the QRCharacter parent class
    parent_cls = getattr(unreal, 'QRCharacter', None)
    if not parent_cls:
        print("[player-bp] unreal.QRCharacter not found — compile the C++ first.")
        return

    # 4. Delete-and-create so re-runs always pick up a fresh state.
    if unreal.EditorAssetLibrary.does_asset_exist(BP_PATH):
        unreal.EditorAssetLibrary.delete_asset(BP_PATH)

    factory = unreal.BlueprintFactory()
    factory.set_editor_property('parent_class', parent_cls)
    tools = unreal.AssetToolsHelpers.get_asset_tools()
    bp = tools.create_asset(BP_NAME, BP_DIR, None, factory)
    if not bp:
        print("[player-bp] BlueprintFactory.create_asset failed")
        return
    print("[player-bp] created {}".format(BP_PATH))

    # 5. Wire the Mesh component defaults.
    if _set_mesh_defaults_on_bp(BP_PATH, sk_mesh, ab_class):
        print("[player-bp] mesh + anim defaults wired on {}".format(BP_PATH))
        _stamp_tp_defaults(BP_PATH, sk_mesh)
    else:
        print("[player-bp] component wire-up failed — open the BP in editor "
              "to set Mesh -> SkeletalMesh manually.")

    print("[player-bp] AQRGameMode is now configured to prefer this BP "
          "over the bare C++ class. Reopen L_DevTest if it's open.")


if __name__ == "__main__":
    run()
