"""
qr_repair_player_anims.py -- one-button fix for the "Blueprint
Compilation Errors: ABP_QRPlayer" dialog you get when you press Play.

WHY IT BREAKS
  ABP_QRPlayer's six Sequence Players (Idle / Walk / Run / Jump / Fall /
  Land) point at the MPMECH pack's MM_*_ANIM sequences. Those were
  retargeted onto the MPMECH mech skeleton
  (/Game/MPMECH/MESHES/SK_MPMECH_LOD0), and the pack's MESHES folder is
  not in the project -- so every one of them loads with skeleton = None
  and the AnimBP can never compile. BP_QRCharacter (the player pawn) uses
  ABP_QRPlayer as its AnimClass, so the broken AnimBP loads at every
  editor start and every Play.

WHAT THE GAME ACTUALLY NEEDS
  Nothing from that AnimBP. AQRCharacter animates its third-person body
  (co-op partners + your own shadow) with single-node idle / walk / run
  whenever the body mesh has NO AnimClass -- the same way the villagers
  animate. The first-person arms are a separate mesh.

WHAT run() DOES
  1. BP_QRCharacter: body mesh -> the ControlRig Manny (same skeleton as
     the stock MM_Idle / MM_Walk_Fwd / MM_Run_Fwd, and it has working
     materials -- the FreeAnimsMixPack Manny's textures are missing),
     AnimClass -> none, and the idle / walk / run set is saved INTO the
     Blueprint (stamping the C++ class default doesn't survive an editor
     restart).
  2. Your old ABP_QRPlayer graph is kept as
     /Game/QuietRift/Animations/_Old/ABP_QRPlayer_OldDraft (nothing
     loads it, so it can't raise the dialog), and ABP_QRPlayer is
     replaced with a clean shell (UQRPlayerAnimInstance parent,
     ControlRig skeleton, empty graph) that compiles with no errors.
     To reuse your state machine later: open the draft, copy the state
     machine node, paste it into the new ABP_QRPlayer, and drop
     MM_Idle / MM_Walk_Fwd / ... from
     /Game/ControlRig/Characters/Mannequins/Animations/Manny into the
     states.
  3. Reports the MPMECH orphan anims (qr_fix_broken_anims.py
     run(delete=True) removes them if you want them gone).

  fix_dog() is separate: the German Shepherd mesh and its anims were
  saved with no skeleton, so the colony dog can't animate. It opens them
  so UE asks you to pick a skeleton (see the printed steps).

Run from the UE Python console:
  exec(open(r'D:\\QuietRiftEnigma\\Jim\\QuietRiftEnigma\\Tools\\EditorScripts\\qr_repair_player_anims.py').read())
  run()
  fix_dog()     # optional, interactive: 2-3 skeleton-picker prompts

Idempotent: a second run() finds nothing to fix and says so.
"""

import unreal

EAL = unreal.EditorAssetLibrary

ABP_DIR    = "/Game/QuietRift/Animations"
ABP_NAME   = "ABP_QRPlayer"
ABP_PATH   = ABP_DIR + "/" + ABP_NAME
DRAFT_DIR  = ABP_DIR + "/_Old"
DRAFT_PATH = DRAFT_DIR + "/ABP_QRPlayer_OldDraft"
BP_PATH    = "/Game/QuietRift/Characters/BP_QRCharacter"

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


def _close_editors(asset):
    try:
        unreal.get_editor_subsystem(unreal.AssetEditorSubsystem).close_all_editors_for_asset(asset)
    except Exception:
        pass


def _ensure_dir(path):
    if not EAL.does_directory_exist(path):
        EAL.make_directory(path)


def _broken_anims_under(root):
    """Package paths of AnimSequences under root whose skeleton is None."""
    out = []
    if not EAL.does_directory_exist(root):
        return out
    for p in EAL.list_assets(root, recursive=True, include_folder=False):
        pkg = p.split(".")[0]
        a = unreal.load_asset(pkg)
        if isinstance(a, unreal.AnimSequenceBase) and _skeleton_of(a) is None:
            out.append(pkg)
    return out


def _abp_needs_reset(abp):
    """True if ABP_QRPlayer isn't already the clean ControlRig shell: it
    targets another skeleton, or references a skeleton-less anim."""
    if abp is None:
        return True
    reg = unreal.AssetRegistryHelpers.get_asset_registry()
    # Target skeleton (AssetRegistrySearchable tag on UAnimBlueprint).
    target = ""
    for ad in reg.get_assets_by_package_name(ABP_PATH):
        target = str(ad.get_tag_value("TargetSkeleton") or "")
    if SKELETON not in target:
        return True
    # Hard dependencies that are anims with no skeleton.
    try:
        opts = unreal.AssetRegistryDependencyOptions(
            include_soft_package_references=False,
            include_hard_package_references=True,
            include_searchable_names=False,
            include_soft_management_references=False,
            include_hard_management_references=False)
        deps = reg.get_dependencies(ABP_PATH, opts) or []
    except Exception:
        deps = []
    for d in deps:
        d = str(d)
        if not d.startswith("/Game/"):
            continue
        a = _load(d)
        if isinstance(a, unreal.AnimSequenceBase) and _skeleton_of(a) is None:
            return True
    return False


# ─── 1. Player Blueprint: single-node body, no AnimBP ────────────────

def _fix_player_bp():
    bp = _load(BP_PATH)
    if not bp:
        print("[repair-anims] {} not found -- nothing to rewire (the game "
              "falls back to the C++ AQRCharacter).".format(BP_PATH))
        return False
    try:
        cdo = unreal.get_default_object(bp.generated_class())
    except Exception as e:
        print("[repair-anims] couldn't get BP_QRCharacter defaults: {}".format(e))
        return False

    changed = []
    mesh = None
    try:
        mesh = cdo.get_editor_property("mesh")
    except Exception:
        pass
    body = _load(BODY_MESH)
    if mesh:
        cur_body = None
        try:
            cur_body = mesh.get_skeletal_mesh_asset()
        except Exception:
            pass
        if body and cur_body != body:
            mesh.set_skeletal_mesh_asset(body)
            changed.append("body mesh -> ControlRig SKM_Manny")
        cur = None
        try:
            cur = mesh.get_editor_property("anim_class")
        except Exception:
            pass
        if cur is not None:
            try:
                mesh.set_editor_property("anim_class", None)
            except Exception:
                mesh.set_anim_instance_class(None)
            changed.append("AnimClass cleared (C++ single-node idle/walk/run)")
    else:
        print("[repair-anims] BP_QRCharacter has no Mesh component default?")

    # Persist the third-person set on the Blueprint itself.
    for prop, path in (("default_body_mesh", BODY_MESH),) + TP_ANIMS:
        asset = _load(path)
        if not asset:
            print("[repair-anims]   {} missing -- {} left as is".format(path, prop))
            continue
        try:
            if cdo.get_editor_property(prop) != asset:
                cdo.set_editor_property(prop, asset)
                changed.append(prop)
        except Exception as e:
            print("[repair-anims]   {} not set: {}".format(prop, e))

    if changed:
        EAL.save_asset(BP_PATH, only_if_is_dirty=False)
        for c in changed:
            print("[repair-anims] BP_QRCharacter: {}".format(c))
    else:
        print("[repair-anims] BP_QRCharacter already clean.")
    return True


# ─── 2. ABP_QRPlayer: keep the old graph as a draft, new clean shell ─

def _reset_abp():
    old = _load(ABP_PATH)
    if old is not None and not _abp_needs_reset(old):
        print("[repair-anims] ABP_QRPlayer already the clean ControlRig shell.")
        return True

    skel = _load(SKELETON)
    if not isinstance(skel, unreal.Skeleton):
        print("[repair-anims] {} missing -- can't build a clean ABP. "
              "Is the ControlRig mannequin pack in Content/ControlRig?".format(SKELETON))
        return False
    parent = unreal.load_object(None, ANIM_INSTANCE)
    if not parent:
        print("[repair-anims] {} not loaded -- build the C++ (Ctrl+B) first.".format(ANIM_INSTANCE))
        return False

    if old is not None:
        _close_editors(old)
        _ensure_dir(DRAFT_DIR)
        if EAL.does_asset_exist(DRAFT_PATH):
            print("[repair-anims] draft already saved at {}".format(DRAFT_PATH))
        elif EAL.duplicate_asset(ABP_PATH, DRAFT_PATH):
            EAL.save_asset(DRAFT_PATH, only_if_is_dirty=False)
            print("[repair-anims] your old graph is kept at {}".format(DRAFT_PATH))
        else:
            print("[repair-anims] couldn't copy the old graph to {} -- it is "
                  "still in git history (commit 71cd2add).".format(DRAFT_PATH))
        if not EAL.delete_asset(ABP_PATH):
            print("[repair-anims] delete of {} failed -- close it in the editor "
                  "and run again.".format(ABP_PATH))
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
          "UQRPlayerAnimInstance parent, empty graph).")
    return True


# ─── Entry points ────────────────────────────────────────────────────

def run():
    print("\n=== qr_repair_player_anims ===")
    # Order matters: unhook the pawn from the AnimBP BEFORE the AnimBP is
    # deleted, so the delete has no referencer to null out.
    _fix_player_bp()
    _reset_abp()

    broken = _broken_anims_under(MPMECH_ROOT)
    if broken:
        print("[repair-anims] {} MPMECH anim(s) still have no skeleton (the pack's "
              "MESHES folder isn't in the project). Nothing of ours uses them "
              "now; to delete them:".format(len(broken)))
        print("    exec(open(r'D:\\QuietRiftEnigma\\Jim\\QuietRiftEnigma\\Tools\\EditorScripts\\qr_fix_broken_anims.py').read())")
        print("    run(delete=True)")
    print("[repair-anims] DONE. Press Play -- the 'Blueprint Compilation "
          "Errors' dialog should be gone.")
    print("[repair-anims] Optional: fix_dog() repairs the colony dog's skeleton.")


def fix_dog():
    """Open the German Shepherd mesh + anims so UE prompts for their
    missing skeleton. You answer two or three dialogs."""
    print("\n=== qr_repair_player_anims.fix_dog ===")
    skel = _load(DOG_SKEL)
    if not skel:
        print("[repair-anims] {} missing -- can't fix the dog.".format(DOG_SKEL))
        return
    mesh = _load(DOG_MESH)
    need_mesh = bool(mesh) and _skeleton_of(mesh) is None
    anims = []
    for p in EAL.list_assets(DOG_ROOT, recursive=True, include_folder=False):
        a = unreal.load_asset(p.split(".")[0])
        if isinstance(a, unreal.AnimSequenceBase) and _skeleton_of(a) is None:
            anims.append(a)
    if not need_mesh and not anims:
        print("[repair-anims] dog mesh + anims already have a skeleton -- nothing to do.")
        return

    print("[repair-anims] When UE asks:")
    if need_mesh:
        print("    'This mesh currently has no valid Skeleton. Create a new one?'  -> click NO,")
        print("    then pick  SKEL_Dogs_type1  and confirm.")
    if anims:
        print("    'missing skeleton / replace it?' for the {} dog anim(s)  -> YES, pick SKEL_Dogs_type1.".format(len(anims)))
    print("    Then File -> Save All.")

    aes = unreal.get_editor_subsystem(unreal.AssetEditorSubsystem)
    if need_mesh:
        aes.open_editor_for_assets([mesh])
    if anims:
        aes.open_editor_for_assets(anims)


if __name__ == "__main__":
    run()
