"""
qr_setup_characters.py -- dyeable cloth and skin materials for the
photoreal people: villagers, raiders and players (2026-12-18, skin
2026-12-23).

The villagers wear the QuantumCharacter pack (head, forearms, shirt,
jeans, vest, pouches, holster, cap), assembled in C++ by
QRNPCAppearance.cpp. The pack's materials have fixed colours and no
parameters, and pack content is never edited, so this builds our own
copies next to them:

  /Game/QuietRift/Characters/Materials/M_QRChar_<PackMaterial>   (graph)
  /Game/QuietRift/Characters/Materials/MI_QRChar_<PackMaterial>  (what C++ loads)

Each graph samples the pack's own BC / normal / ORM textures. The dye
keeps the scan's weave, seams and wear: the texture's brightness is
divided by its own average (sampled from the 1x1 mip) and multiplied by
Tint, so Tint is the colour the cloth reads as overall.

    BaseColor = lerp(BC, Tint * TintGain * lum(BC) / lum(mean BC), TintAmount)

Parameters: Tint (vector, default white), TintAmount (scalar, default 0
-- an untouched instance looks exactly like the pack material),
TintGain (scalar, default 1; lower it on an instance whose dyed cloth
reads too bright), RoughnessScale. C++ sets Tint and TintAmount per person from their seed.

Skin (head and forearms) is simpler: BaseColor = BC * Tint. The scan keeps
its lips, brows and pores, and Tint shifts its tone; white is the scan as it
is. Only players use it, for the skin they chose in the character creator.

Without these assets everybody is still dressed, in the pack's own colours,
the creator leaves out the rows that would do nothing, and the log says
"[QRCast] no MI_QRChar_... -- it keeps the pack's own colour".

Run from the UE Python console (idempotent; rebuilds only when the graph
version changes, or with force=True):

  exec(open(r'D:\\QuietRiftEnigma\\Jim\\QuietRiftEnigma\\Tools\\EditorScripts\\qr_setup_characters.py').read())
  run()
"""

import unreal

MEL = unreal.MaterialEditingLibrary
EAL = unreal.EditorAssetLibrary

OUT_DIR = "/Game/QuietRift/Characters/Materials"
PACK = "/Game/QuantumCharacter"
GRAPH_VERSION = "2"          # bump when the graph below changes
VERSION_TAG = "qr_char_ver"

# Pack material -> its (BaseColor, Normal, ORM) textures, as the pack
# ships them ("M_Jeasn" is the pack's own spelling). Checked against the
# material assets' import tables.
CLOTH = {
    "M_Shirt_RolledUp_Blue": ("Shirt_RolledUp/T_Shirt_RolledUp_Blue_BaseColor",
                              "Shirt_RolledUp/T_Shirt_RolledUp_Normal",
                              "Shirt_RolledUp/T_Shirt_RolledUp_OcclusionRoughnessMetallic"),
    "M_Jeasn": ("Jeans/T_Jeans_Beje_BaseColor",
                "Jeans/T_Jeans_Normal",
                "Jeans/T_Jeans_OcclusionRoughnessMetallic"),
    "M_Bulletproof_Bege": ("Bulletproof/T_Bulletproof_Bege_BC",
                           "Bulletproof/T_Bulletproof_N",
                           "Bulletproof/T_Bulletproof_ORM"),
    "M_Drops_Tactical_Bege": ("Drops/T_Drops_Tactical_Bege_BC",
                              "Drops/T_Drops_Tactical_N",
                              "Drops/T_Drops_Tactical_ORM"),
    "M_Holster_Hard_Bege": ("Holster_Hard/T_Holster_Hard_Bege_BC",
                            "Holster_Hard/T_Holster_Hard_N",
                            "Holster_Hard/T_Holster_Hard_ORM"),
    "M_Cap_Bege": ("Cap/T_Cap_Bege_BC",
                   "Cap/T_Cap_N",
                   "Cap/T_Cap_ORM"),
}

SKIN = {
    "M_Head": ("Body/T_Head_BC", "Body/T_Head_Unity_N", "Body/T_Head_ORM"),
    "M_Arms": ("Arms/T_Arms_BC", "Arms/T_Arms_N", "Arms/T_Arms_ORM"),
}

# Rec. 709 luminance of linear colour.
LUMA = (0.2126, 0.7152, 0.0722)


def _log(msg):
    unreal.log("[qr-char] " + msg)


def _warn(msg):
    unreal.log_warning("[qr-char] " + msg)


def _ensure_dir(path):
    if not EAL.does_directory_exist(path):
        EAL.make_directory(path)


def _load_texture(rel):
    name = rel.split("/")[-1]
    path = "{}/Textures/{}.{}".format(PACK, rel, name)
    tex = unreal.load_asset(path)
    if tex is None:
        _warn("missing texture " + path)
    return tex


def _enum(enum_cls, *names):
    for n in names:
        v = getattr(enum_cls, n, None)
        if v is not None:
            return v
    return None


def _sampler_for(tex):
    """The sampler type the engine requires for this texture (what the
    material editor picks when the texture is dropped on a node)."""
    S = unreal.MaterialSamplerType
    T = unreal.TextureCompressionSettings
    try:
        cs = tex.get_editor_property("compression_settings")
    except Exception:
        cs = None
    try:
        srgb = bool(tex.get_editor_property("srgb"))
    except Exception:
        srgb = True
    try:
        vt = bool(tex.get_editor_property("virtual_texture_streaming"))
    except Exception:
        vt = False

    if cs == _enum(T, "TC_NORMALMAP"):
        kind = "NORMAL"
    elif cs == _enum(T, "TC_MASKS"):
        kind = "MASKS"
    elif cs == _enum(T, "TC_GRAYSCALE"):
        kind = "GRAYSCALE" if srgb else "LINEAR_GRAYSCALE"
    elif cs == _enum(T, "TC_ALPHA"):
        kind = "ALPHA"
    else:
        kind = "COLOR" if srgb else "LINEAR_COLOR"
    if vt:
        v = _enum(S, "SAMPLERTYPE_VIRTUAL_" + kind)
        if v is not None:
            return v
    return _enum(S, "SAMPLERTYPE_" + kind) or S.SAMPLERTYPE_COLOR


def _sample(mat, tex, x, y, mip_level=None):
    mode = None
    if mip_level is not None:
        mode = _enum(getattr(unreal, "TextureMipValueMode", object), "TMVM_MIP_LEVEL", "MIP_LEVEL")
        if mode is None:
            return None
    node = MEL.create_material_expression(mat, unreal.MaterialExpressionTextureSample, x, y)
    node.set_editor_property("texture", tex)
    node.set_editor_property("sampler_type", _sampler_for(tex))
    if mode is not None:
        node.set_editor_property("mip_value_mode", mode)
        node.set_editor_property("const_mip_value", int(mip_level))
    return node


def _two_sided(material):
    """Two-sidedness of a pack material, following instances to their
    parent (an instance only stores an override)."""
    seen = 0
    while material is not None and seen < 8:
        seen += 1
        if isinstance(material, unreal.MaterialInstance):
            try:
                ov = material.get_editor_property("base_property_overrides")
                if ov.get_editor_property("override_two_sided"):
                    return bool(ov.get_editor_property("two_sided"))
            except Exception:
                pass
            material = material.get_editor_property("parent")
            continue
        try:
            return bool(material.get_editor_property("two_sided"))
        except Exception:
            return False
    return False


def _node(mat, cls, x, y):
    return MEL.create_material_expression(mat, cls, x, y)


def _wire(a, a_out, b, b_in, what):
    if not MEL.connect_material_expressions(a, a_out, b, b_in):
        raise RuntimeError("could not wire " + what)


def _dye(mat, name, bc, bc_tex, tint):
    """The cloth part of the graph; returns the node with the dyed colour."""
    amount = _node(mat, unreal.MaterialExpressionScalarParameter, -600, -560)
    amount.set_editor_property("parameter_name", "TintAmount")
    amount.set_editor_property("default_value", 0.0)
    # Per-cloth brightness trim: dark atlas padding lowers the mip mean,
    # which makes dyed cloth read hot. Lower it on the instance if so.
    gain = _node(mat, unreal.MaterialExpressionScalarParameter, -900, -560)
    gain.set_editor_property("parameter_name", "TintGain")
    gain.set_editor_property("default_value", 1.0)

    luma = _node(mat, unreal.MaterialExpressionConstant3Vector, -1400, -520)
    luma.set_editor_property("constant", unreal.LinearColor(LUMA[0], LUMA[1], LUMA[2], 1))
    lum = _node(mat, unreal.MaterialExpressionDotProduct, -1100, -420)
    _wire(bc, "RGB", lum, "A", "BC -> luminance")
    _wire(luma, "", lum, "B", "luma weights")

    # Brightness relative to the texture's own mean (the 1x1 mip), so
    # Tint is the overall colour. Without mip control, a fixed gain.
    avg = _sample(mat, bc_tex, -1400, -760, mip_level=14)
    rel = _node(mat, unreal.MaterialExpressionDivide, -800, -420)
    _wire(lum, "", rel, "A", "luminance -> divide")
    if avg is not None:
        avg_lum = _node(mat, unreal.MaterialExpressionDotProduct, -1100, -700)
        _wire(avg, "RGB", avg_lum, "A", "mean BC -> luminance")
        _wire(luma, "", avg_lum, "B", "luma weights (mean)")
        floor = _node(mat, unreal.MaterialExpressionMax, -950, -700)
        floor.set_editor_property("const_b", 0.02)
        _wire(avg_lum, "", floor, "A", "mean floor")
        _wire(floor, "", rel, "B", "mean -> divide")
    else:
        _warn("no mip control in this build -- {} dyes with a fixed gain".format(name))
        rel.set_editor_property("const_b", 0.18)

    gained = _node(mat, unreal.MaterialExpressionMultiply, -700, -560)
    _wire(tint, "", gained, "A", "tint")
    _wire(gain, "", gained, "B", "tint gain")
    dyed = _node(mat, unreal.MaterialExpressionMultiply, -600, -420)
    _wire(gained, "", dyed, "A", "tint")
    _wire(rel, "", dyed, "B", "relative brightness")
    base = _node(mat, unreal.MaterialExpressionLinearInterpolate, -300, -300)
    _wire(bc, "RGB", base, "A", "original colour")
    _wire(dyed, "", base, "B", "dyed colour")
    _wire(amount, "", base, "Alpha", "tint amount")
    return base


def _build_master(pack_name, textures, force, skin=False):
    name = "M_QRChar_" + pack_name
    path = "{}/{}".format(OUT_DIR, name)
    if EAL.does_asset_exist(path):
        mat = unreal.load_asset(path)
        if not force and EAL.get_metadata_tag(mat, VERSION_TAG) == GRAPH_VERSION:
            return mat
        MEL.delete_all_material_expressions(mat)
        _log("rebuilding " + path)
    else:
        mat = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
            name, OUT_DIR, unreal.Material, unreal.MaterialFactoryNew())
        if mat is None:
            raise RuntimeError("could not create " + path)

    bc_tex, n_tex, orm_tex = textures
    pack_mat = unreal.load_asset("{}/Materials/{}.{}".format(PACK, pack_name, pack_name))
    two_sided = _two_sided(pack_mat)

    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_DEFAULT_LIT)
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_OPAQUE)
    mat.set_editor_property("two_sided", two_sided)
    mat.set_editor_property("used_with_skeletal_mesh", True)

    bc = _sample(mat, bc_tex, -1400, -300)
    n = _sample(mat, n_tex, -1400, 200)
    orm = _sample(mat, orm_tex, -1400, 500)

    tint = _node(mat, unreal.MaterialExpressionVectorParameter, -900, -700)
    tint.set_editor_property("parameter_name", "Tint")
    tint.set_editor_property("default_value", unreal.LinearColor(1, 1, 1, 1))
    if skin:
        base = _node(mat, unreal.MaterialExpressionMultiply, -300, -300)
        _wire(bc, "RGB", base, "A", "skin")
        _wire(tint, "", base, "B", "tone shift")
    else:
        base = _dye(mat, name, bc, bc_tex, tint)

    rough_scale = _node(mat, unreal.MaterialExpressionScalarParameter, -1100, 760)
    rough_scale.set_editor_property("parameter_name", "RoughnessScale")
    rough_scale.set_editor_property("default_value", 1.0)
    rough = _node(mat, unreal.MaterialExpressionMultiply, -800, 600)
    _wire(orm, "G", rough, "A", "roughness")
    _wire(rough_scale, "", rough, "B", "roughness scale")

    P = unreal.MaterialProperty
    for label, expr, out, prop in (("BaseColor", base, "", P.MP_BASE_COLOR),
                                   ("Normal", n, "", P.MP_NORMAL),
                                   ("AmbientOcclusion", orm, "R", P.MP_AMBIENT_OCCLUSION),
                                   ("Roughness", rough, "", P.MP_ROUGHNESS),
                                   ("Metallic", orm, "B", P.MP_METALLIC)):
        if not MEL.connect_material_property(expr, out, prop):
            raise RuntimeError("could not connect {} on {}".format(label, path))

    MEL.recompile_material(mat)
    EAL.set_metadata_tag(mat, VERSION_TAG, GRAPH_VERSION)
    if EAL.save_loaded_asset(mat) is False:
        raise RuntimeError("could not save " + path)
    _log("built {}{}".format(path, " (two-sided)" if two_sided else ""))
    return mat


def _build_instance(pack_name, master):
    name = "MI_QRChar_" + pack_name
    path = "{}/{}".format(OUT_DIR, name)
    if EAL.does_asset_exist(path):
        mic = unreal.load_asset(path)
    else:
        mic = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
            name, OUT_DIR, unreal.MaterialInstanceConstant,
            unreal.MaterialInstanceConstantFactoryNew())
        if mic is None:
            raise RuntimeError("could not create " + path)
    if mic.get_editor_property("parent") != master:
        if hasattr(MEL, "set_material_instance_parent"):
            MEL.set_material_instance_parent(mic, master)
        else:
            mic.set_editor_property("parent", master)
        if hasattr(MEL, "update_material_instance"):
            MEL.update_material_instance(mic)
    if EAL.save_loaded_asset(mic) is False:
        raise RuntimeError("could not save " + path)
    return mic


def run(force=False):
    """Build the dyeable cloth and skin graphs and the instances C++ loads."""
    _ensure_dir(OUT_DIR)
    built, skipped = 0, []
    for pack_name, rels in list(CLOTH.items()) + list(SKIN.items()):
        textures = [_load_texture(r) for r in rels]
        if any(t is None for t in textures):
            skipped.append(pack_name)
            continue
        try:
            master = _build_master(pack_name, textures, force, skin=pack_name in SKIN)
            _build_instance(pack_name, master)
            built += 1
        except Exception as e:  # keep going: one broken cloth shouldn't stop the rest
            _warn("{}: {}".format(pack_name, e))
            skipped.append(pack_name)
    _log("{} of {} cloth and skin materials ready in {}".format(built, len(CLOTH) + len(SKIN), OUT_DIR))
    if skipped:
        _warn("skipped (keep pack colours): " + ", ".join(skipped))
    else:
        _log("press Play: villagers dye by job, raiders wear black")
    return built


if __name__ == "__main__":
    run()
