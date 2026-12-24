"""
qr_repair_player_anims.py -- one-button fix for the "Blueprint
Compilation Errors: ABP_QRPlayer" dialog you get when you press Play.

WHY IT BREAKS
  ABP_QRPlayer's six Sequence Players (Idle / Walk / Run / Jump / Fall /
  Land) point at the MPMECH pack's MM_*_ANIM sequences. Those were
  retargeted onto the MPMECH mech skeleton
  (/Game/MPMECH/MESHES/SK_MPMECH_LOD0), and the pack's MESHES folder is
  not in the project -- so every one of them loads with skeleton = None
  and the AnimBP can never compile. BP_QRCharacter (the player pawn) is
  the only thing that uses ABP_QRPlayer (as its AnimClass), so the broken
  AnimBP loads at every editor start and every Play lists it.

  SINCE 2026-12-24 the MPMECH clips and the dog have their skeletons again
  (damaged pack files restored, see qr_check_packs.py). fix_dog() then says
  "nothing to do", and the AnimBP may compile again; the game still does
  not need it.

WHAT THE GAME ACTUALLY NEEDS
  Nothing from that AnimBP. AQRCharacter animates its third-person body
  (co-op partners + your own shadow) with single-node idle / walk / run
  whenever the body mesh has NO AnimClass -- the way the villagers
  animate. The first-person arms are a separate mesh.

run()  -- the fix (then RESTART the editor: the broken AnimBP is already
          loaded this session, and UE re-lists it on Play until restart)
  BP_QRCharacter: AnimClass -> none, body mesh -> the ControlRig Manny
  (same skeleton as the stock MM_Idle / MM_Walk_Fwd / MM_Run_Fwd, and
  its materials resolve -- the FreeAnimsMixPack Manny's textures are
  missing), and the idle / walk / run set is saved INTO the Blueprint.
  ABP_QRPlayer itself is left untouched on disk: with nothing loading it,
  it can't raise the dialog.

run(reset_abp=True)  -- also rebuild ABP_QRPlayer as a clean shell
  (UQRPlayerAnimInstance parent, ControlRig skeleton, empty graph) so
  you can author a real state machine later. The current one is first
  copied to /Game/QuietRift/Animations/_Old/ABP_QRPlayer_OldDraft[N];
  if the copy fails, nothing is deleted. To reuse your old graph: open
  the draft, copy the state machine node, paste it into the new
  ABP_QRPlayer, then re-drop MM_Idle / MM_Walk_Fwd / ... from
  /Game/ControlRig/Characters/Mannequins/Animations/Manny into each
  state (the pasted players still point at the broken MPMECH anims).

fix_dog()  -- the German Shepherd mesh and its anims were saved with no
  skeleton, so the colony dog can't animate. This opens each one so UE
  asks you to pick a skeleton (instructions print first).

Run from the UE Python console:
  exec(open(r'D:\\QuietRiftEnigma\\Jim\\QuietRiftEnigma\\Tools\\EditorScripts\\qr_repair_player_anims.py').read())
  run()
  # restart the editor, press Play
"""

import unreal

EAL = unreal.EditorAssetLibrary

ABP_DIR    = "/Game/QuietRift/Animations"
ABP_NAME   = "ABP_QRPlayer"
ABP_PATH   = ABP_DIR + "/" + ABP_NAME
DRAFT_BASE = ABP_DIR + "/_Old/ABP_QRPlayer_OldDraft"
BP_PATH    = "/Game/QuietRift/Characters/BP_QRCharacter"
NATIVE_CLS = "/Script/QuietRiftEnigma.QRCharacter"

CR         = "/Game/ControlRig/Characters/Mannequins"
SKELETON   = CR + "/Meshes/SK_Mannequin"
BODY_MESH  = CR + "/Meshes/SKM_Manny"
TP_ANIMS   = (
    ("tp_idle_anim", CR + "/Animations/Manny/MM_Idle"),
    ("tp_walk_anim", CR + "/Animations/Manny/MM_Walk_Fwd"),
    ("tp_run_anim",  CR + "/Animations/Manny/MM_Run_Fwd"),
)
ANIM_INSTANCE = "/Script/QuietRiftEnigma.QRPlayerAnimInstance"

MPMECH_ROOT = "/Game/MPMECH"

DOG_ROOT   = "/Game/German_Shepherd_3D_Model"
DOG_SKEL   = DOG_ROOT + "/Models/Skeletons/SKEL_Dogs_type1"
DOG_MESH   = DOG_ROOT + "/Models/SK_GermanShepherd_01"

ANIM_CLASSES = ("AnimSequence", "AnimMontage", "AnimComposite")


# ─── Helpers ─────────────────────────────────────────────────────────

def _load(path):
    if not EAL.does_asset_exist(path):
        return None
    return unreal.load_asset(path)


def _skeleton_of(asset):
    """The asset's Skeleton, or None (missing / unreadable)."""
    try:
        return asset.get_editor_property("skeleton")
    except Exception:
        return None


def _registry():
    return unreal.AssetRegistryHelpers.get_asset_registry()


def _class_name(ad):
    try:
        return str(ad.asset_class_path.asset_name)     # UE 5.1+
    except Exception:
        return str(getattr(ad, "asset_class", ""))


def _anims_under(root):
    """Loaded anim assets under root -- found through the registry by
    class, so no Blueprint, level or material in the folder is loaded
    (loading a broken Blueprint is what makes Play list it)."""
    out = []
    try:
        ads = _registry().get_assets_by_path(root, recursive=True)
    except Exception:
        return out
    for ad in ads or []:
        if _class_name(ad) not in ANIM_CLASSES:
            continue
        a = unreal.load_asset(str(ad.package_name))
        if a:
            out.append(a)
    return out


def _safe_get_dependencies(pkg_name):
    """get_dependencies across UE 5.x signatures (5.7 changed it)."""
    reg = _registry()
    name = unreal.Name(pkg_name)
    try:
        cat = getattr(unreal, "DependencyCategory", None)
        if cat is not None:
            return list(reg.get_dependencies(name, cat.PACKAGE) or [])
    except Exception:
        pass
    try:
        opts = getattr(unreal, "AssetRegistryDependencyOptions", None)
        if opts is not None:
            return list(reg.get_dependencies(name, opts()) or [])
    except Exception:
        pass
    try:
        return list(reg.get_dependencies(name) or [])
    except Exception:
        return None          # unknown -- caller must not assume "clean"


def _close_editors(asset):
    try:
        unreal.get_editor_subsystem(unreal.AssetEditorSubsystem).close_all_editors_for_asset(asset)
    except Exception:
        pass


# ─── 1. Player Blueprint: single-node body, no AnimBP ────────────────

def _fix_player_bp():
    """Returns True only when BP_QRCharacter is verifiably unhooked from
    any AnimBP and saved."""
    bp = _load(BP_PATH)
    if not bp:
        print("[repair-anims] {} not found -- nothing to rewire (the game "
              "falls back to the C++ AQRCharacter).".format(BP_PATH))
        return True
    try:
        cdo = unreal.get_default_object(bp.generated_class())
        mesh = cdo.get_editor_property("mesh")
    except Exception as e:
        print("[repair-anims] couldn't read BP_QRCharacter defaults: {}".format(e))
        return False
    if not mesh:
        print("[repair-anims] BP_QRCharacter has no Mesh component default -- open "
              "it, select Mesh, clear 'Anim Class', save.")
        return False

    body = _load(BODY_MESH)
    if body:
        mesh.set_skeletal_mesh_asset(body)
    try:
        mesh.set_editor_property("anim_class", None)
    except Exception:
        try:
            mesh.set_anim_instance_class(None)
        except Exception as e:
            print("[repair-anims] couldn't clear AnimClass: {}".format(e))
            return False
    try:
        still = mesh.get_editor_property("anim_class")
    except Exception:
        still = "unknown"
    if still is not None:
        print("[repair-anims] AnimClass is still set ({}) -- open BP_QRCharacter, "
              "select Mesh, clear 'Anim Class', save.".format(still))
        return False

    # The Blueprint's defaults are saved only where they DIFFER from the
    # C++ class defaults in memory right now. qr_assign_npc_appearance
    # (run by the village / everything() scripts) stamps those C++
    # defaults with the same MM_Idle set -- matching values then aren't
    # written and come back empty after a restart. Blank the C++ side for
    # the save, then put it back.
    stash = {}
    native = None
    try:
        native = unreal.get_default_object(unreal.load_object(None, NATIVE_CLS))
    except Exception:
        native = None
    props = (("default_body_mesh", BODY_MESH),) + TP_ANIMS
    if native:
        for prop, _ in props:
            try:
                stash[prop] = native.get_editor_property(prop)
                native.set_editor_property(prop, None)
            except Exception:
                pass

    stamped = []
    for prop, path in props:
        asset = _load(path)
        if not asset:
            print("[repair-anims]   {} missing -- {} left as is".format(path, prop))
            continue
        try:
            cdo.set_editor_property(prop, asset)
            stamped.append(prop)
        except Exception as e:
            print("[repair-anims]   {} not set: {}".format(prop, e))
    saved = EAL.save_asset(BP_PATH, only_if_is_dirty=False)

    if native:
        for prop, val in stash.items():
            try:
                native.set_editor_property(prop, val)
            except Exception:
                pass

    if not saved:
        print("[repair-anims] saving BP_QRCharacter failed -- is it checked out / read-only?")
        return False
    print("[repair-anims] BP_QRCharacter: AnimClass cleared, body = {}, saved {}".format(
        "ControlRig SKM_Manny" if body else "(unchanged)", ", ".join(stamped) or "nothing"))
    return True


# ─── 2. Optional: rebuild ABP_QRPlayer as a clean shell ──────────────

def _abp_is_clean_shell():
    """True only if ABP_QRPlayer targets the ControlRig skeleton and every
    anim it references is on that skeleton. Unknown = not clean."""
    target = ""
    for ad in _registry().get_assets_by_package_name(ABP_PATH) or []:
        target = str(ad.get_tag_value("TargetSkeleton") or "")
    if SKELETON not in target:
        return False
    deps = _safe_get_dependencies(ABP_PATH)
    if deps is None:
        return False
    for d in deps:
        d = str(d)
        if not d.startswith("/Game/"):
            continue
        reg_ads = _registry().get_assets_by_package_name(d) or []
        if not any(_class_name(ad) in ANIM_CLASSES for ad in reg_ads):
            continue
        a = unreal.load_asset(d)
        sk = _skeleton_of(a) if a else None
        if sk is None or not sk.get_path_name().startswith(SKELETON):
            return False
    return True


def _reset_abp():
    old = _load(ABP_PATH)
    if old is not None and _abp_is_clean_shell():
        print("[repair-anims] ABP_QRPlayer already targets the ControlRig skeleton "
              "with no broken anims -- left alone.")
        return True

    skel = _load(SKELETON)
    if not isinstance(skel, unreal.Skeleton):
        print("[repair-anims] {} missing -- can't build a clean ABP.".format(SKELETON))
        return False
    parent = unreal.load_object(None, ANIM_INSTANCE)
    if not parent:
        print("[repair-anims] {} not loaded -- build the C++ (Ctrl+B) first.".format(ANIM_INSTANCE))
        return False

    if old is not None:
        _close_editors(old)
        # Always a NEW backup name: a re-run must never delete work that
        # was only backed up by an earlier run.
        try:
            draft, _ = unreal.AssetToolsHelpers.get_asset_tools().create_unique_asset_name(DRAFT_BASE, "")
        except Exception:
            draft = DRAFT_BASE
        if EAL.does_asset_exist(draft):
            print("[repair-anims] couldn't pick a free backup name -- NOT deleting ABP_QRPlayer.")
            return False
        dup = EAL.duplicate_asset(ABP_PATH, draft)
        if not dup or not EAL.save_asset(draft, only_if_is_dirty=False):
            print("[repair-anims] backup to {} failed -- NOT deleting ABP_QRPlayer.".format(draft))
            return False
        print("[repair-anims] old ABP_QRPlayer backed up to {}".format(draft))
        old = None
        dup = None
        if not EAL.delete_asset(ABP_PATH):
            print("[repair-anims] delete of {} failed -- close it and run again.".format(ABP_PATH))
            return False

    factory = unreal.AnimBlueprintFactory()
    factory.set_editor_property("target_skeleton", skel)
    factory.set_editor_property("parent_class", parent)
    abp = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
        asset_name=ABP_NAME, package_path=ABP_DIR,
        asset_class=unreal.AnimBlueprint, factory=factory)
    if not abp:
        print("[repair-anims] AnimBlueprint create failed.")
        return False
    try:
        unreal.BlueprintEditorLibrary.compile_blueprint(abp)
    except Exception:
        pass
    EAL.save_loaded_asset(abp)
    print("[repair-anims] ABP_QRPlayer rebuilt clean (ControlRig skeleton, "
          "UQRPlayerAnimInstance parent, empty graph). BP_QRCharacter does NOT use it; "
          "wire it back with qr_create_player_blueprint.run(with_anim_bp=True) "
          "once it has a compiling state machine.")
    return True


# ─── Entry points ────────────────────────────────────────────────────

def run(reset_abp=False):
    print("\n=== qr_repair_player_anims ===")
    # Unhook the pawn FIRST. If that didn't verifiably work, stop: the
    # AnimBP must not be touched while something still points at it.
    if not _fix_player_bp():
        print("[repair-anims] stopped -- BP_QRCharacter wasn't unhooked (see above).")
        return
    if reset_abp:
        _reset_abp()

    broken = [a for a in _anims_under(MPMECH_ROOT) if _skeleton_of(a) is None]
    if broken:
        print("[repair-anims] note: {} MPMECH anim(s) have no skeleton. Nothing of "
              "ours uses them; qr_check_packs.run() says whether the pack files are here.".format(len(broken)))
    print("[repair-anims] DONE. Restart the editor, then press Play -- the "
          "'Blueprint Compilation Errors' dialog should be gone.")
    print("[repair-anims] Optional: fix_dog() repairs the colony dog's skeleton.")


def fix_dog():
    """Open the skeleton-less German Shepherd mesh + anims one at a time so
    UE prompts for their skeleton."""
    print("\n=== qr_repair_player_anims.fix_dog ===")
    if not _load(DOG_SKEL):
        print("[repair-anims] {} missing -- can't fix the dog.".format(DOG_SKEL))
        return
    mesh = _load(DOG_MESH)
    need_mesh = bool(mesh) and _skeleton_of(mesh) is None
    anims = [a for a in _anims_under(DOG_ROOT) if _skeleton_of(a) is None]
    if not need_mesh and not anims:
        print("[repair-anims] dog mesh + anims already have a skeleton -- nothing to do.")
        return

    print("[repair-anims] {} asset(s) to fix. For EACH prompt:".format(int(need_mesh) + len(anims)))
    if need_mesh:
        print("    Mesh SK_GermanShepherd_01: 'no valid Skeleton -- create a new one?'")
        print("        -> click NO (Yes makes a second, wrong skeleton), then pick SKEL_Dogs_type1.")
    if anims:
        print("    Each of the {} dog anims: 'missing skeleton -- replace it?'".format(len(anims)))
        print("        -> YES, pick SKEL_Dogs_type1.")
    print("    Close the editor tabs it opens, then File -> Save All.")

    aes = unreal.get_editor_subsystem(unreal.AssetEditorSubsystem)
    if need_mesh:
        aes.open_editor_for_assets([mesh])
    for a in anims:
        aes.open_editor_for_assets([a])


if __name__ == "__main__":
    run()
