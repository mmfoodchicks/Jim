"""
Quiet Rift: Enigma -- Rift biomineral material library (Blender 5.x).

The look of everything native to the moon, per PLANET_MATERIALS_SCIENCE.md
(repo root). Rift life builds its hard parts from biogenic silica (opal-A,
SiO2.nH2O, n ~1.45) the way Earth's diatoms, glass sponges and horsetails
do, plus real iron biominerals (magnetite Fe3O4, goethite a-FeO(OH)) for
cutting edges. In PBR terms that means:

  * a glassy CLEAR COAT over a coloured body (the silica cuticle);
    Principled "Coat Weight" bakes to ORM alpha -> M_QR_PBR_Coat in UE
  * micro-SPARKLE: phytolith grains / laminae as per-cell facet normals
    and glossier cells (real glints, not emissive)
  * thin-edge TRANSLUCENCY faked in base colour (opaque UE materials
    can't transmit): convex edges paler / warmer via Pointiness
  * EMISSION only for real bioluminescent organs and light-pipe tips
    (bakes to T_*_E.png; ~30 cd/m2 in UE -- reads at night, not noon)
  * the SILICA GLOSS SCALE S0-S3 (see the doc, section 4):
      S0 metal / salvage   no coat
      S1 processed organics coat 0-0.25 (rough 0.3)
      S2 raw biominerals    coat 0.4-0.8 (rough 0.08-0.2)
      S3 glass / crystal    coat 1.0 (rough 0.02-0.08)

Every function returns a cached bpy material. Colours are sRGB in, linear
inside. All graphs are bake-safe (Cycles: Object coords, Pointiness, AO).
"""

import bpy

_M = {}


def clear_cache():
    _M.clear()


def lin(c):
    return tuple(max(0.0, x) ** 2.2 for x in c)


# Gloss-scale presets: (coat weight, coat roughness)
S1 = (0.2, 0.3)
S2 = (0.6, 0.12)
S2_HI = (0.8, 0.08)
S3 = (1.0, 0.05)


# ─── node helpers ────────────────────────────────────────────────────

def _new(name):
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    nt = m.node_tree
    b = nt.nodes["Principled BSDF"]
    tc = nt.nodes.new("ShaderNodeTexCoord")
    return m, nt, b, tc


def _principled(m):
    for n in m.node_tree.nodes:
        if n.type == 'BSDF_PRINCIPLED':
            return n
    return None


def _node(nt, kind, **inputs):
    n = nt.nodes.new(kind)
    for k, v in inputs.items():
        n.inputs[k].default_value = v
    return n


def _math(nt, op, a=None, b=None, clamp=False):
    n = nt.nodes.new("ShaderNodeMath")
    n.operation = op
    n.use_clamp = clamp
    for i, v in enumerate((a, b)):
        if v is None:
            continue
        if isinstance(v, (int, float)):
            n.inputs[i].default_value = v
        else:
            nt.links.new(v, n.inputs[i])
    return n.outputs[0]


def _mix_rgb(nt, fac, a, b, blend='MIX'):
    n = nt.nodes.new("ShaderNodeMix")
    n.data_type = 'RGBA'
    n.blend_type = blend
    for idx, v in ((0, fac), (6, a), (7, b)):
        if isinstance(v, (int, float)):
            n.inputs[idx].default_value = v
        elif isinstance(v, tuple):
            n.inputs[idx].default_value = (*v[:3], 1.0)
        else:
            nt.links.new(v, n.inputs[idx])
    return n.outputs[2]


def _mix_f(nt, fac, a, b):
    n = nt.nodes.new("ShaderNodeMix")
    n.data_type = 'FLOAT'
    for idx, v in ((0, fac), (2, a), (3, b)):
        if isinstance(v, (int, float)):
            n.inputs[idx].default_value = v
        else:
            nt.links.new(v, n.inputs[idx])
    return n.outputs[0]


def _noise(nt, tc, scale, detail=4.0, rough=0.55, coord="Object"):
    n = _node(nt, "ShaderNodeTexNoise", Scale=scale, Detail=detail, Roughness=rough)
    nt.links.new(tc.outputs[coord], n.inputs["Vector"])
    return n


def _ramp(nt, fac, stops):
    r = nt.nodes.new("ShaderNodeValToRGB")
    els = r.color_ramp.elements       # kept sorted by Blender: set ends, insert the middle
    els[0].position, els[0].color = stops[0][0], (*stops[0][1], 1.0)
    els[1].position, els[1].color = stops[-1][0], (*stops[-1][1], 1.0)
    for pos, rgb in stops[1:-1]:
        els.new(pos).color = (*rgb, 1.0)
    nt.links.new(fac, r.inputs["Fac"])
    return r.outputs["Color"]


def _rgb(c):
    return (*c, 1.0)


def _pointiness(nt, lo=0.48, hi=0.56):
    """0 on flat / concave, 1 on thin convex edges (Cycles Pointiness)."""
    g = nt.nodes.new("ShaderNodeNewGeometry")
    mr = _node(nt, "ShaderNodeMapRange")
    mr.inputs["From Min"].default_value = lo
    mr.inputs["From Max"].default_value = hi
    nt.links.new(g.outputs["Pointiness"], mr.inputs["Value"])
    return mr.outputs["Result"]


def _cavity(nt, dist):
    """1 in crevices (AO-inside), 0 on open surfaces."""
    ao = nt.nodes.new("ShaderNodeAmbientOcclusion")
    ao.only_local = True
    ao.samples = 8
    ao.inputs["Distance"].default_value = dist
    return _math(nt, 'SUBTRACT', 1.0, ao.outputs["AO"], clamp=True)


def _chain_normal(nt, b, height, strength, distance=0.002):
    """Add a bump on top of whatever already drives the BSDF normal."""
    bump = _node(nt, "ShaderNodeBump", Strength=strength, Distance=distance)
    nt.links.new(height, bump.inputs["Height"])
    if b.inputs["Normal"].is_linked:
        nt.links.new(b.inputs["Normal"].links[0].from_socket, bump.inputs["Normal"])
    nt.links.new(bump.outputs["Normal"], b.inputs["Normal"])


def _rough_socket(nt, b):
    """Current roughness as a socket (link or a value node)."""
    if b.inputs["Roughness"].is_linked:
        return b.inputs["Roughness"].links[0].from_socket
    v = nt.nodes.new("ShaderNodeValue")
    v.outputs[0].default_value = b.inputs["Roughness"].default_value
    return v.outputs[0]


def _color_socket(nt, b):
    if b.inputs["Base Color"].is_linked:
        return b.inputs["Base Color"].links[0].from_socket
    rgb = nt.nodes.new("ShaderNodeRGB")
    rgb.outputs[0].default_value = tuple(b.inputs["Base Color"].default_value)
    return rgb.outputs[0]


# ─── modifiers usable on ANY material (scan, skin, procedural) ────────

def glaze(m, coat, ior=1.45):
    """Silica cuticle / resin varnish: Principled clear coat.
    coat = (weight, roughness) -- use S1/S2/S3 presets. IOR 1.45 = opal-A."""
    b = _principled(m)
    if b is None or not coat or coat[0] <= 0:
        return m
    b.inputs["Coat Weight"].default_value = coat[0]
    b.inputs["Coat Roughness"].default_value = coat[1]
    b.inputs["Coat IOR"].default_value = ior
    return m


def sparkle(m, cell_m=0.003, density=0.12, gloss=0.3, strength=0.25):
    """Phytolith / lamina glints: Voronoi cells of size cell_m (metres),
    each a tilted micro-facet; `density` of them glossier (rough x gloss).
    Keep cell_m >= ~2 texels of the final bake or it aliases away."""
    nt = m.node_tree
    b = _principled(m)
    tc = nt.nodes.new("ShaderNodeTexCoord")
    vo = nt.nodes.new("ShaderNodeTexVoronoi")
    vo.inputs["Scale"].default_value = 1.0 / max(cell_m, 1e-5)
    nt.links.new(tc.outputs["Object"], vo.inputs["Vector"])
    sep = nt.nodes.new("ShaderNodeSeparateColor")
    nt.links.new(vo.outputs["Color"], sep.inputs["Color"])
    _chain_normal(nt, b, sep.outputs["Red"], strength, distance=cell_m * 0.15)
    pick = _math(nt, 'LESS_THAN', sep.outputs["Green"], density)
    r0 = _rough_socket(nt, b)
    glossy = _math(nt, 'MULTIPLY', r0, gloss)
    nt.links.new(_mix_f(nt, pick, r0, glossy), b.inputs["Roughness"])
    return m


def thin_edges(m, rgb, amount=0.5, lo=0.49, hi=0.56):
    """Opal / glass thin-edge look: convex edges shift toward rgb (paler
    and warmer for opal, smoky brown for obsidian / smoked glass)."""
    nt = m.node_tree
    b = _principled(m)
    col = _color_socket(nt, b)
    fac = _math(nt, 'MULTIPLY', _pointiness(nt, lo, hi), amount)
    nt.links.new(_mix_rgb(nt, fac, col, lin(rgb)), b.inputs["Base Color"])
    return m


def iron_flecks(m, cell_m=0.004, density=0.08, rgb=(0.48, 0.48, 0.5)):
    """Magnetite grains in a hide or bark (Fe3O4: metallic lustre, ~20%
    reflectance -> metallic 1 on a dark base)."""
    nt = m.node_tree
    b = _principled(m)
    tc = nt.nodes.new("ShaderNodeTexCoord")
    vo = nt.nodes.new("ShaderNodeTexVoronoi")
    vo.inputs["Scale"].default_value = 1.0 / max(cell_m, 1e-5)
    nt.links.new(tc.outputs["Object"], vo.inputs["Vector"])
    sep = nt.nodes.new("ShaderNodeSeparateColor")
    nt.links.new(vo.outputs["Color"], sep.inputs["Color"])
    near = _math(nt, 'LESS_THAN', vo.outputs["Distance"], 0.35)
    pick = _math(nt, 'MULTIPLY', _math(nt, 'LESS_THAN', sep.outputs["Blue"], density), near)
    col = _color_socket(nt, b)
    nt.links.new(_mix_rgb(nt, pick, col, lin(rgb)), b.inputs["Base Color"])
    met = b.inputs["Metallic"].default_value
    nt.links.new(_mix_f(nt, pick, met, 1.0), b.inputs["Metallic"])
    return m


def rust_edges(m, amount=0.85, rgb=(0.36, 0.17, 0.07)):
    """Goethite-capped edges (limpet-tooth chemistry): rust-brown on the
    sharp convex rims of chitin / opal plates."""
    return thin_edges(m, rgb, amount=amount, lo=0.5, hi=0.58)


# ─── tissue / mineral materials ──────────────────────────────────────

def opal(key, tint, rough=0.32, coat=S3, laminae=0.004, milk=(0.9, 0.88, 0.84),
         edge=0.45, sparkle_m=0.003, variation=0.18):
    """Biogenic opal-A tissue (spines, plates, light-pipes, bark cuticle):
    frosted satin body in `tint`, growth laminae, milky thin edges,
    glassy coat, phytolith glints."""
    k = ("opal", key)
    if k in _M:
        return _M[k]
    m, nt, b, tc = _new("Opal_" + key)
    n = _noise(nt, tc, 6.0, 5.0)
    base = _ramp(nt, n.outputs["Fac"], [(0.3, tuple(c * (1 - variation) for c in lin(tint))),
                                       (0.75, tuple(min(1.0, c * (1 + variation)) for c in lin(tint)))])
    # laminae: fine concentric bands (sponge-spicule lamination)
    wv = nt.nodes.new("ShaderNodeTexWave")
    wv.wave_type = 'RINGS'
    wv.inputs["Scale"].default_value = 1.0 / max(laminae, 1e-4) * 0.1
    wv.inputs["Distortion"].default_value = 4.0
    wv.inputs["Detail"].default_value = 2.0
    nt.links.new(tc.outputs["Object"], wv.inputs["Vector"])
    lam = _math(nt, 'MULTIPLY_ADD', wv.outputs["Fac"], 0.12)
    lam.node.inputs[2].default_value = 0.94
    cc = nt.nodes.new("ShaderNodeCombineColor")
    for ch in ("Red", "Green", "Blue"):
        nt.links.new(lam, cc.inputs[ch])
    col = _mix_rgb(nt, 1.0, base, cc.outputs["Color"], 'MULTIPLY')
    nt.links.new(col, b.inputs["Base Color"])
    r = _math(nt, 'MULTIPLY_ADD', n.outputs["Fac"], 0.2)
    r.node.inputs[2].default_value = rough - 0.1
    nt.links.new(r, b.inputs["Roughness"])
    _chain_normal(nt, b, wv.outputs["Fac"], 0.08, distance=laminae * 0.2)
    b.inputs["Metallic"].default_value = 0.0
    b.inputs["IOR"].default_value = 1.45
    glaze(m, coat)
    thin_edges(m, milk, amount=edge)
    if sparkle_m:
        sparkle(m, cell_m=sparkle_m, density=0.1, gloss=0.35, strength=0.2)
    _M[k] = m
    return m


def ceramic_plate(key, tint, grime=(0.18, 0.15, 0.12), rough=0.5, coat=S2):
    """Opal-protein composite armour plate (Shardback 'ceramic' plates,
    tortoise scutes; opaque from pores and protein interfaces): banded growth rings, chipped paler rims, dark
    joint grime in the gaps, satin glaze."""
    k = ("ceramic", key)
    if k in _M:
        return _M[k]
    m, nt, b, tc = _new("Ceramic_" + key)
    n = _noise(nt, tc, 9.0, 6.0, 0.6)
    base = _ramp(nt, n.outputs["Fac"], [(0.35, tuple(c * 0.84 for c in lin(tint))),
                                       (0.7, tuple(min(1.0, c * 1.08) for c in lin(tint)))])
    wv = nt.nodes.new("ShaderNodeTexWave")
    wv.wave_type = 'RINGS'
    wv.inputs["Scale"].default_value = 3.0
    wv.inputs["Distortion"].default_value = 6.0
    wv.inputs["Detail"].default_value = 3.0
    nt.links.new(tc.outputs["Object"], wv.inputs["Vector"])
    ring = _math(nt, 'MULTIPLY_ADD', wv.outputs["Fac"], 0.16)
    ring.node.inputs[2].default_value = 0.9
    cc = nt.nodes.new("ShaderNodeCombineColor")
    for ch in ("Red", "Green", "Blue"):
        nt.links.new(ring, cc.inputs[ch])
    col = _mix_rgb(nt, 1.0, base, cc.outputs["Color"], 'MULTIPLY')
    col = _mix_rgb(nt, _math(nt, 'MULTIPLY', _cavity(nt, 0.03), 0.85), col, lin(grime))
    nt.links.new(col, b.inputs["Base Color"])
    rr = _math(nt, 'MULTIPLY_ADD', n.outputs["Fac"], 0.25)
    rr.node.inputs[2].default_value = rough - 0.12
    nt.links.new(rr, b.inputs["Roughness"])
    _chain_normal(nt, b, wv.outputs["Fac"], 0.15, distance=0.004)
    b.inputs["IOR"].default_value = 1.5
    glaze(m, coat)
    thin_edges(m, tuple(min(1.0, c * 1.25) for c in tint), amount=0.5)
    sparkle(m, cell_m=0.004, density=0.06, gloss=0.4, strength=0.15)
    _M[k] = m
    return m


def magnetite(key="", tint=(0.48, 0.48, 0.5), rough=0.33):
    """Fe3O4 biomineral caps (chiton-tooth chemistry): black-grey with a
    metallic lustre. Reflectance ~20% -> metallic 1 on a dark base
    (0.2 linear ~ 0.48 sRGB); no fractional metalness."""
    k = ("magnetite", key, tint)
    if k in _M:
        return _M[k]
    m, nt, b, tc = _new("Magnetite_" + key)
    n = _noise(nt, tc, 40.0, 6.0, 0.6)
    nt.links.new(_ramp(nt, n.outputs["Fac"], [(0.3, tuple(c * 0.8 for c in lin(tint))),
                                             (0.7, tuple(c * 1.25 for c in lin(tint)))]), b.inputs["Base Color"])
    rr = _math(nt, 'MULTIPLY_ADD', n.outputs["Fac"], 0.2)
    rr.node.inputs[2].default_value = rough - 0.1
    nt.links.new(rr, b.inputs["Roughness"])
    b.inputs["Metallic"].default_value = 1.0
    sparkle(m, cell_m=0.002, density=0.15, gloss=0.4, strength=0.3)
    _M[k] = m
    return m


def goethite(key="", rough=0.55):
    """a-FeO(OH): rust-brown iron oxyhydroxide (limpet teeth)."""
    k = ("goethite", key)
    if k in _M:
        return _M[k]
    m, nt, b, tc = _new("Goethite_" + key)
    n = _noise(nt, tc, 30.0, 6.0, 0.6)
    nt.links.new(_ramp(nt, n.outputs["Fac"], [(0.3, lin((0.28, 0.13, 0.05))), (0.7, lin((0.45, 0.24, 0.09)))]),
                 b.inputs["Base Color"])
    b.inputs["Roughness"].default_value = rough
    b.inputs["Metallic"].default_value = 0.0      # earthy oxyhydroxide: dielectric
    sparkle(m, cell_m=0.002, density=0.08, gloss=0.5, strength=0.2)
    _M[k] = m
    return m


def iron_sulfide(key="", kind="pyrite"):
    """FeS2 pyrite (brassy) or Fe3S4 greigite (blue-black): the
    scaly-foot-snail armour of vent dwellers. Metallic."""
    k = ("fes", key, kind)
    if k in _M:
        return _M[k]
    m, nt, b, tc = _new("IronSulfide_" + kind + key)
    rgb = (0.72, 0.6, 0.32) if kind == "pyrite" else (0.16, 0.17, 0.2)
    n = _noise(nt, tc, 25.0, 6.0, 0.6)
    nt.links.new(_ramp(nt, n.outputs["Fac"], [(0.3, tuple(c * 0.8 for c in lin(rgb))),
                                             (0.7, lin(rgb))]), b.inputs["Base Color"])
    b.inputs["Roughness"].default_value = 0.3
    b.inputs["Metallic"].default_value = 0.9
    sparkle(m, cell_m=0.002, density=0.2, gloss=0.4, strength=0.35)
    _M[k] = m
    return m


def glass(key, tint, rough=0.05, edge_rgb=None, edge=0.6, ior=1.5):
    """Volcanic / smoked / forest glass, as an opaque PBR surface: dark
    body (light passes into it), coated, thin edges show the body colour
    (obsidian -> smoky brown, smoked opal -> grey-brown, forest glass ->
    green). Conchoidal hackle ripples in the normal."""
    k = ("glass", key)
    if k in _M:
        return _M[k]
    m, nt, b, tc = _new("Glass_" + key)
    n = _noise(nt, tc, 5.0, 3.0)
    nt.links.new(_ramp(nt, n.outputs["Fac"], [(0.3, tuple(c * 0.85 for c in lin(tint))),
                                             (0.7, tuple(c * 1.1 for c in lin(tint)))]), b.inputs["Base Color"])
    b.inputs["Roughness"].default_value = rough
    b.inputs["Metallic"].default_value = 0.0
    b.inputs["IOR"].default_value = ior
    wv = nt.nodes.new("ShaderNodeTexWave")
    wv.wave_type = 'RINGS'
    wv.inputs["Scale"].default_value = 12.0
    wv.inputs["Distortion"].default_value = 8.0
    wv.inputs["Detail"].default_value = 1.5
    nt.links.new(tc.outputs["Object"], wv.inputs["Vector"])
    _chain_normal(nt, b, wv.outputs["Fac"], 0.06, distance=0.002)
    glaze(m, S3, ior=ior)
    if edge_rgb:
        thin_edges(m, edge_rgb, amount=edge)
    _M[k] = m
    return m


def obsidian(key="Blackglass"):
    """Rhyolitic volcanic glass (~70-75% SiO2), black from nano-magnetite;
    thin flakes go smoky brown; knapped faces glassy (rough ~0.06)."""
    return glass(key, (0.022, 0.021, 0.024), rough=0.06, edge_rgb=(0.2, 0.13, 0.08), edge=0.7, ior=1.49)


def smoked_glass(key="Smoked"):
    """Opal with dispersed carbon / Mn-oxide (Drift Stalker 'smoked
    glass'): grey-brown, glassy."""
    return glass(key, (0.06, 0.055, 0.05), rough=0.08, edge_rgb=(0.32, 0.26, 0.2), edge=0.6, ior=1.45)


def biolum(key, glow_rgb, strength=3.0, body=(0.85, 0.85, 0.82)):
    """Bioluminescent organ (luciferin + O2 -> oxyluciferin*): pale
    translucent-looking tissue that emits glow_rgb. Bakes to T_*_E;
    UE intensity comes from the slot's e_nits (default 30 cd/m2)."""
    k = ("biolum", key)
    if k in _M:
        return _M[k]
    m, nt, b, tc = _new("Biolum_" + key)
    n = _noise(nt, tc, 20.0, 3.0)
    nt.links.new(_ramp(nt, n.outputs["Fac"], [(0.3, tuple(c * 0.85 for c in lin(body))), (0.7, lin(body))]),
                 b.inputs["Base Color"])
    b.inputs["Roughness"].default_value = 0.25
    em = _ramp(nt, n.outputs["Fac"], [(0.2, tuple(c * 0.55 for c in lin(glow_rgb))), (0.8, lin(glow_rgb))])
    nt.links.new(em, b.inputs["Emission Color"])
    b.inputs["Emission Strength"].default_value = strength
    glaze(m, S2_HI)
    _M[k] = m
    return m


def membrane(key, tint, veins=True, vein_rgb=None, vein_glow=None, rough=0.4):
    """Thin protein / polysaccharide membrane (fins, bladders, sacs): pale
    thin edges, a vein network (Voronoi edges, the light-pipe veins of
    the canon); optional faint emissive veins (light-pipe tips)."""
    k = ("membrane", key)
    if k in _M:
        return _M[k]
    m, nt, b, tc = _new("Membrane_" + key)
    n = _noise(nt, tc, 8.0, 4.0)
    col = _ramp(nt, n.outputs["Fac"], [(0.3, tuple(c * 0.85 for c in lin(tint))),
                                      (0.75, tuple(min(1.0, c * 1.12) for c in lin(tint)))])
    if veins:
        vo = nt.nodes.new("ShaderNodeTexVoronoi")
        vo.feature = 'DISTANCE_TO_EDGE'
        vo.inputs["Scale"].default_value = 14.0
        nt.links.new(tc.outputs["Object"], vo.inputs["Vector"])
        vm = _node(nt, "ShaderNodeMapRange")
        vm.inputs["From Min"].default_value = 0.0
        vm.inputs["From Max"].default_value = 0.06
        vm.inputs["To Min"].default_value = 1.0
        vm.inputs["To Max"].default_value = 0.0
        nt.links.new(vo.outputs["Distance"], vm.inputs["Value"])
        vfac = vm.outputs["Result"]
        col = _mix_rgb(nt, _math(nt, 'MULTIPLY', vfac, 0.6), col,
                       lin(vein_rgb or tuple(c * 0.6 for c in tint)))
        _chain_normal(nt, b, vfac, 0.25, distance=0.002)
        if vein_glow:
            nt.links.new(_mix_rgb(nt, vfac, (0, 0, 0), lin(vein_glow)), b.inputs["Emission Color"])
            b.inputs["Emission Strength"].default_value = 1.5
    nt.links.new(col, b.inputs["Base Color"])
    b.inputs["Roughness"].default_value = rough
    glaze(m, (0.5, 0.1))
    thin_edges(m, tuple(min(1.0, c * 1.35 + 0.08) for c in tint), amount=0.55)
    _M[k] = m
    return m


def guanine_sheen(key, base, sheen=0.35, rough=0.22):
    """Oil-slick structural colour (guanine-platelet multilayer, thin-film
    interference): a dark body with a slow violet-teal-gold drift. The
    angle dependence can't bake, so it's laid in as a fixed shimmer +
    low roughness + coat; UE's clear coat keeps the wet gloss."""
    k = ("guanine", key)
    if k in _M:
        return _M[k]
    m, nt, b, tc = _new("Guanine_" + key)
    n = _noise(nt, tc, 2.5, 3.0, 0.5)
    film = _ramp(nt, n.outputs["Fac"], [(0.2, lin((0.45, 0.25, 0.7))), (0.45, lin((0.2, 0.55, 0.6))),
                                       (0.7, lin((0.7, 0.6, 0.3))), (0.9, lin((0.6, 0.3, 0.5)))])
    col = _mix_rgb(nt, sheen, lin(base), film, 'SCREEN')
    nt.links.new(col, b.inputs["Base Color"])
    b.inputs["Roughness"].default_value = rough
    glaze(m, S3)
    _M[k] = m
    return m


def wet_interior(key="Maw", rgb=(0.42, 0.06, 0.06)):
    """Wet red interior (iron-porphyrin blood, mucus): glossy, coated."""
    k = ("wet", key)
    if k in _M:
        return _M[k]
    m, nt, b, tc = _new("Wet_" + key)
    n = _noise(nt, tc, 25.0, 5.0)
    nt.links.new(_ramp(nt, n.outputs["Fac"], [(0.3, tuple(c * 0.6 for c in lin(rgb))), (0.7, lin(rgb))]),
                 b.inputs["Base Color"])
    b.inputs["Roughness"].default_value = 0.18
    glaze(m, (1.0, 0.04), ior=1.34)
    _M[k] = m
    return m




# ═════════════════════════════════════════════════════════════════════
#  ITEM-GRADE NATIVE MATERIALS (crafted gear, raw stock, field kit)
#  PLANET_MATERIALS_SCIENCE.md sections 3-5. Every function is cached
#  like the tissue materials above, takes sRGB colours, and stays
#  physically based: dielectric F0 from IOR, metals metallic 1, the
#  silica gloss scale (S0-S3) through the clear coat. Wood grain is
#  procedural and axis-aware (growth rings around `axis`, the pith
#  offset by `pith`), so hafts, limbs and planks all grain along their
#  length and end grain shows rings where the geometry cuts across.
# ═════════════════════════════════════════════════════════════════════

_AXES = "XYZ"
_SCAN_GREY = {}


def _pbr():
    """Lazy import: the scan cache lives in qr_pbr_pipeline."""
    import qr_pbr_pipeline
    return qr_pbr_pipeline


def _scan_grey(path):
    """Brightest-channel mean (linear) of a colour map, cached."""
    if path in _SCAN_GREY:
        return _SCAN_GREY[path]
    import numpy as np
    img = bpy.data.images.load(path, check_existing=True)
    px = np.empty(len(img.pixels), dtype=np.float32)
    img.pixels.foreach_get(px)
    rgb = px.reshape(-1, 4)[:, :3]
    if img.colorspace_settings.name.lower().startswith("srgb"):
        rgb = np.power(np.clip(rgb, 0, 1), 2.2)
    v = max(float(c) for c in rgb.mean(axis=0))
    _SCAN_GREY[path] = v
    return v


def _map(nt, tc, scale=(1.0, 1.0, 1.0), loc=(0.0, 0.0, 0.0), coord="Object"):
    mp = nt.nodes.new("ShaderNodeMapping")
    mp.inputs["Scale"].default_value = scale
    mp.inputs["Location"].default_value = loc
    nt.links.new(tc.outputs[coord], mp.inputs["Vector"])
    return mp.outputs["Vector"]


def _stretch(nt, tc, axis, along, scale=1.0):
    """Object coords scaled by `scale`, squashed `along` x on `axis` so
    noise features elongate along it (fibres, ribs, streaks)."""
    s = [scale, scale, scale]
    s[_AXES.index(axis)] = scale * along
    return _map(nt, tc, tuple(s))


def _img(nt, vec, path, non_color=False):
    n = nt.nodes.new("ShaderNodeTexImage")
    im = bpy.data.images.load(path, check_existing=True)
    if non_color:
        im.colorspace_settings.name = 'Non-Color'
    n.image = im
    n.projection = 'BOX'
    n.projection_blend = 0.25
    nt.links.new(vec, n.inputs["Vector"])
    return n


def _dyed_scan(nt, vec, path, srgb):
    """Scan colour map greyed, its mean normalised, then dyed to srgb:
    keeps the scan's grain / pores, takes its colour from the canon."""
    tex = _img(nt, vec, path)
    hs = nt.nodes.new("ShaderNodeHueSaturation")
    hs.inputs["Saturation"].default_value = 0.0
    hs.inputs["Value"].default_value = 0.8 / max(_scan_grey(path), 1e-3)
    nt.links.new(tex.outputs["Color"], hs.inputs["Color"])
    return _mix_rgb(nt, 1.0, hs.outputs["Color"], tuple(c / 0.8 for c in lin(srgb)), 'MULTIPLY')


def _scan_rough(nt, vec, path, lo, hi):
    """Scan roughness map remapped into [lo, hi]."""
    r = _img(nt, vec, path, non_color=True)
    return _mr(nt, r.outputs["Color"], 0.0, 1.0, lo, hi)


def _scan_normal(nt, b, vec, path, strength):
    nm = nt.nodes.new("ShaderNodeNormalMap")
    nm.inputs["Strength"].default_value = strength
    nt.links.new(_img(nt, vec, path, non_color=True).outputs["Color"], nm.inputs["Color"])
    nt.links.new(nm.outputs["Normal"], b.inputs["Normal"])


def _mr(nt, val, a, b, c=0.0, d=1.0, smooth=False):
    """Map-range socket `val` from [a, b] to [c, d] (clamped)."""
    n = nt.nodes.new("ShaderNodeMapRange")
    n.clamp = True
    if smooth:
        n.interpolation_type = 'SMOOTHSTEP'
    for k, v in (("From Min", a), ("From Max", b), ("To Min", c), ("To Max", d)):
        n.inputs[k].default_value = v
    nt.links.new(val, n.inputs["Value"])
    return n.outputs["Result"]


def _madd(nt, a, b, c):
    """a * b + c (any of them a socket or a number)."""
    n = nt.nodes.new("ShaderNodeMath")
    n.operation = 'MULTIPLY_ADD'
    for i, v in enumerate((a, b, c)):
        if isinstance(v, (int, float)):
            n.inputs[i].default_value = v
        else:
            nt.links.new(v, n.inputs[i])
    return n.outputs[0]


def _grey(nt, val):
    """Float socket -> grey colour socket (for MULTIPLY mixes)."""
    cc = nt.nodes.new("ShaderNodeCombineColor")
    for ch in ("Red", "Green", "Blue"):
        nt.links.new(val, cc.inputs[ch])
    return cc.outputs["Color"]


def _scale_col(nt, col, val):
    """col * val (val a float socket)."""
    return _mix_rgb(nt, 1.0, col, _grey(nt, val), 'MULTIPLY')


def _voronoi(nt, vec, cell_m, feature='F1', rand=1.0):
    vo = nt.nodes.new("ShaderNodeTexVoronoi")
    vo.feature = feature
    vo.inputs["Scale"].default_value = 1.0 / max(cell_m, 1e-5)
    vo.inputs["Randomness"].default_value = rand
    nt.links.new(vec, vo.inputs["Vector"])
    return vo


def _sep(nt, col):
    s = nt.nodes.new("ShaderNodeSeparateColor")
    nt.links.new(col, s.inputs["Color"])
    return s


def _set_rough(nt, b, sock):
    nt.links.new(sock, b.inputs["Roughness"])


def _coat_mask(nt, b, weight_sock, rough):
    """Spatially varying clear coat (e.g. glassy seams on a matte hide)."""
    nt.links.new(weight_sock, b.inputs["Coat Weight"])
    b.inputs["Coat Roughness"].default_value = rough
    b.inputs["Coat IOR"].default_value = 1.45


def _normal_cos(nt, tc, axis):
    """|object-space normal . axis|: 1 on end grain, 0 on the long faces."""
    sep = nt.nodes.new("ShaderNodeSeparateXYZ")
    nt.links.new(tc.outputs["Normal"], sep.inputs["Vector"])
    return _math(nt, 'ABSOLUTE', sep.outputs[_AXES.index(axis)])


def _edge_mask(nt, radius=0.0015, gain=7.0):
    """1 on convex AND concave edges, 0 on open faces: the Bevel-node
    normal against the true normal. Unlike Pointiness it does not smear
    across big low-poly faces, so it is safe on game meshes."""
    bev = nt.nodes.new("ShaderNodeBevel")
    bev.samples = 8
    bev.inputs["Radius"].default_value = radius
    g = nt.nodes.new("ShaderNodeNewGeometry")
    d = nt.nodes.new("ShaderNodeVectorMath")
    d.operation = 'DOT_PRODUCT'
    nt.links.new(bev.outputs["Normal"], d.inputs[0])
    nt.links.new(g.outputs["Normal"], d.inputs[1])
    return _mr(nt, d.outputs["Value"], 1.0, 1.0 - 1.0 / gain, 0.0, 1.0)


def _convex(nt, radius=0.0015, gain=7.0):
    """Convex edges only (the edge mask minus the crevices)."""
    return _math(nt, 'MAXIMUM', _math(nt, 'SUBTRACT', _edge_mask(nt, radius, gain),
                                       _math(nt, 'MULTIPLY', _cavity(nt, radius * 4.0), 3.0)), 0.0)


def edge_tint(m, rgb, amount=0.5, radius=0.0015):
    """thin_edges for low-poly game meshes: convex edges and arrises
    shift toward rgb (glass / opal / hide going paler or browner where
    thin), detected with the Bevel node instead of Pointiness."""
    nt = m.node_tree
    b = _principled(m)
    col = _color_socket(nt, b)
    fac = _math(nt, 'MULTIPLY', _convex(nt, radius), amount)
    nt.links.new(_mix_rgb(nt, fac, col, lin(rgb)), b.inputs["Base Color"])
    return m


def _flecks(m, cell_m, density, rgb, rough=0.15, tilt=0.6, metal=1.0):
    """Flat mirror flakes (specular haematite / mica): round cells of
    size cell_m, `density` of them, each a metallic mirror tilted at its
    own angle so they flash one by one as the light moves."""
    nt = m.node_tree
    b = _principled(m)
    tc = nt.nodes.new("ShaderNodeTexCoord")
    vo = _voronoi(nt, tc.outputs["Object"], cell_m)
    sep = _sep(nt, vo.outputs["Color"])
    pick = _math(nt, 'MULTIPLY', _math(nt, 'LESS_THAN', sep.outputs["Red"], density),
                 _math(nt, 'LESS_THAN', vo.outputs["Distance"], 0.42))
    nt.links.new(_mix_rgb(nt, pick, _color_socket(nt, b), lin(rgb)), b.inputs["Base Color"])
    nt.links.new(_mix_f(nt, pick, b.inputs["Metallic"].default_value if not b.inputs["Metallic"].is_linked
                        else b.inputs["Metallic"].links[0].from_socket, metal), b.inputs["Metallic"])
    nt.links.new(_mix_f(nt, pick, _rough_socket(nt, b), rough), b.inputs["Roughness"])
    tiltv = _math(nt, 'MULTIPLY', sep.outputs["Green"], pick)
    _chain_normal(nt, b, tiltv, tilt, distance=cell_m * 0.2)
    return m


# ─── Native woods (PLANET_MATERIALS_SCIENCE.md 3.2) ──────────────────

# early / late wood (sRGB), ring spacing (m), ring wobble, fibre streak
# strength, base roughness. Palettes are the bible's (XL:Visual_Flora).
_WOODS = {
    # Glassbark: "grey wood core", tight straight grain, springy hardwood
    "glassbark":   ((0.64, 0.64, 0.615), (0.525, 0.53, 0.515), 0.0016, 0.5, 0.22, 0.55),
    # Velvetspine: deep brown / dusty mauve; "grain pulls into long, tough
    # ribbons" -> coarse, strong longitudinal fibre (the tool-handle wood)
    "velvetspine": ((0.42, 0.3, 0.255), (0.275, 0.185, 0.16), 0.0028, 0.8, 0.42, 0.52),
    # Slagroot: dense heat-scarred rootwood, contorted grain, black-brown
    # with goethite (rust-orange) staining from iron-rich groundwater
    "slagroot":    ((0.22, 0.15, 0.11), (0.085, 0.062, 0.052), 0.0021, 2.6, 0.22, 0.46),
    # Asterbark: black-brown, iron-red undertone, specular-haematite flecks
    "asterbark":   ((0.25, 0.165, 0.14), (0.14, 0.088, 0.075), 0.0019, 0.8, 0.24, 0.5),
}

# Velvetspine sap varnish: a resin + silica-sol hybrid film (organic
# Si complexes release silica as it cures) -> the S2 glaze on gear.
VARNISH = (0.55, 0.12)
# Raw / oiled wood: a whisper of coat (S1)
RAW_WOOD = (0.08, 0.3)


def native_wood(species, key="", axis='X', pith=(0.11, 0.07), coat=None, varnish=False):
    """Worked wood of one of the four Rift timbers (planks, hafts, limbs,
    staves). species: 'glassbark' | 'velvetspine' | 'slagroot' |
    'asterbark'. axis: the grain direction in object space ('X', 'Y',
    'Z'). pith: offset (m) of the tree's centre in the two other axes, so
    long faces show flat-sawn arcs and end faces show rings. coat:
    override the clear coat; varnish=True applies the Velvetspine
    sap-silica varnish (S2) and its slight wetting / darkening."""
    early, late, ring, wobble, fibre, rough = _WOODS[species]
    k = ("wood", species, axis, tuple(pith), coat, varnish, key)
    if k in _M:
        return _M[k]
    m, nt, b, tc = _new(f"Wood_{species}_{axis}{'_varnish' if varnish else ''}{key}")
    ai = _AXES.index(axis)
    # growth-ring field: distance from the (offset, wobbling) pith line
    p = [0.0, 0.0, 0.0]
    o = [c for i, c in enumerate(range(3)) if i != ai]
    p[o[0]], p[o[1]] = -pith[0], -pith[1]
    base = _map(nt, tc, loc=tuple(p))
    wob = _noise(nt, tc, 5.0, 3.0, 0.5)
    nt.links.new(_stretch(nt, tc, axis, 0.12), wob.inputs["Vector"])
    off = nt.nodes.new("ShaderNodeVectorMath")
    off.operation = 'SUBTRACT'
    nt.links.new(wob.outputs["Color"], off.inputs[0])
    off.inputs[1].default_value = (0.5, 0.5, 0.5)
    amp = nt.nodes.new("ShaderNodeVectorMath")
    amp.operation = 'SCALE'
    amp.inputs["Scale"].default_value = ring * 7.0 * wobble
    nt.links.new(off.outputs[0], amp.inputs[0])
    vec = nt.nodes.new("ShaderNodeVectorMath")
    vec.operation = 'ADD'
    nt.links.new(base, vec.inputs[0])
    nt.links.new(amp.outputs[0], vec.inputs[1])
    wv = nt.nodes.new("ShaderNodeTexWave")
    wv.wave_type = 'RINGS'
    wv.rings_direction = axis
    wv.wave_profile = 'SAW'          # earlywood grades into a sharp latewood band
    wv.inputs["Scale"].default_value = 0.314 / ring
    wv.inputs["Distortion"].default_value = 4.0      # +-0.6 ring: uneven growth years
    wv.inputs["Detail Scale"].default_value = 0.05
    wv.inputs["Detail"].default_value = 3.0
    nt.links.new(vec.outputs[0], wv.inputs["Vector"])
    late_m = _mr(nt, wv.outputs["Fac"], 0.6, 0.97, smooth=True)
    # fibre / ray streaks along the grain
    fn = _noise(nt, tc, 320.0, 3.0, 0.6)
    nt.links.new(_stretch(nt, tc, axis, 0.035), fn.inputs["Vector"])
    fib = _mr(nt, fn.outputs["Fac"], 0.3, 0.7)
    pn = _noise(nt, tc, 1100.0, 2.0, 0.5)             # vessel lines: fine dark dashes
    nt.links.new(_stretch(nt, tc, axis, 0.025), pn.inputs["Vector"])
    pore = _mr(nt, pn.outputs["Fac"], 0.6, 0.72, smooth=True)
    macro = _noise(nt, tc, 2.5, 3.0, 0.5)
    nt.links.new(_stretch(nt, tc, axis, 0.3), macro.inputs["Vector"])
    col = _mix_rgb(nt, late_m, lin(early), lin(late))
    shade = _madd(nt, fib, fibre, 1.0 - fibre * 0.5)
    shade = _math(nt, 'MULTIPLY', shade, _madd(nt, macro.outputs["Fac"], 0.24, 0.88))
    shade = _math(nt, 'MULTIPLY', shade, _madd(nt, pore, -0.22, 1.0))
    col = _scale_col(nt, col, shade)
    if species == "slagroot":       # goethite staining streaks
        sn = _noise(nt, tc, 14.0, 4.0, 0.6)
        nt.links.new(_stretch(nt, tc, axis, 0.15), sn.inputs["Vector"])
        col = _mix_rgb(nt, _math(nt, 'MULTIPLY', _mr(nt, sn.outputs["Fac"], 0.56, 0.7, smooth=True), 0.75),
                       col, lin((0.5, 0.235, 0.085)))
    if species == "velvetspine":    # dusty mauve cast in the earlywood
        mv = _noise(nt, tc, 6.0, 2.0, 0.5)
        nt.links.new(_stretch(nt, tc, axis, 0.2), mv.inputs["Vector"])
        col = _mix_rgb(nt, _math(nt, 'MULTIPLY', _mr(nt, mv.outputs["Fac"], 0.45, 0.7), 0.25),
                       col, lin((0.43, 0.33, 0.34)))
    # end grain: open vessels drink light -> darker and rougher
    endg = _mr(nt, _normal_cos(nt, tc, axis), 0.65, 0.92, smooth=True)
    col = _mix_rgb(nt, _math(nt, 'MULTIPLY', endg, 0.3), col, (0, 0, 0))
    if varnish:                     # a wetting film: deeper, a touch warmer
        g = nt.nodes.new("ShaderNodeGamma")
        g.inputs["Gamma"].default_value = 1.18
        nt.links.new(col, g.inputs["Color"])
        col = g.outputs["Color"]
    nt.links.new(col, b.inputs["Base Color"])
    r = _madd(nt, fib, 0.12, rough - 0.06)
    r = _math(nt, 'ADD', r, _math(nt, 'MULTIPLY', endg, 0.18))
    r = _math(nt, 'SUBTRACT', r, _math(nt, 'MULTIPLY', late_m, 0.05))
    _set_rough(nt, b, r)
    _chain_normal(nt, b, late_m, 0.04, distance=0.0008)
    _chain_normal(nt, b, fib, 0.12 if species == "velvetspine" else 0.07, distance=0.0006)
    b.inputs["IOR"].default_value = 1.5
    if species == "asterbark":      # specular haematite flakes in the wood
        _flecks(m, 0.0009, 0.015, (0.6, 0.6, 0.62), rough=0.14, tilt=0.5)
    elif species == "glassbark":    # phytolith glints (silica at grass levels)
        sparkle(m, cell_m=0.0022, density=0.035, gloss=0.4, strength=0.12)
    glaze(m, coat or (VARNISH if varnish else RAW_WOOD), ior=1.5)
    _M[k] = m
    return m


def native_bark(species, key="", axis='Z'):
    """Bark of the four Rift timbers, for bark-on logs, clubs, tinder.
    glassbark: frosted milky-cyan opal cuticle with internal light-pipe
    ribs and flake scars (S3); slagroot: heat-crazed black cuticle with
    rust in the cracks (S2); velvetspine: soft dusty-mauve ridges with
    opal needle glints (S0-S1); asterbark: fissured black-brown with
    specular-haematite stars (S1)."""
    k = ("bark", species, axis, key)
    if k in _M:
        return _M[k]
    m, nt, b, tc = _new(f"Bark_{species}_{axis}{key}")
    if species == "glassbark":
        ribs = _voronoi(nt, _stretch(nt, tc, axis, 0.09), 0.007, 'DISTANCE_TO_EDGE')
        rib = _mr(nt, ribs.outputs["Distance"], 0.0, 0.09, 1.0, 0.0, smooth=True)
        n = _noise(nt, tc, 26.0, 5.0, 0.55)
        body = _ramp(nt, n.outputs["Fac"], [(0.3, lin((0.52, 0.64, 0.67))), (0.55, lin((0.63, 0.72, 0.74))),
                                           (0.8, lin((0.72, 0.78, 0.79)))])
        deep = _noise(nt, tc, 4.0, 3.0, 0.5)
        nt.links.new(_stretch(nt, tc, axis, 0.25), deep.inputs["Vector"])
        body = _mix_rgb(nt, _math(nt, 'MULTIPLY', _mr(nt, deep.outputs["Fac"], 0.5, 0.75), 0.5), body,
                        lin((0.56, 0.62, 0.64)))
        # light-pipe ribs: clear glass inside a frosted skin -> read darker
        # and greyer (less scatter), and glossier
        body = _mix_rgb(nt, _math(nt, 'MULTIPLY', rib, 0.5), body, lin((0.4, 0.48, 0.51)))
        # flake scars: glassy flakes shed when struck -> grey wood beneath
        sc = _voronoi(nt, _stretch(nt, tc, axis, 0.5), 0.006)
        scs = _sep(nt, sc.outputs["Color"])
        scar = _math(nt, 'MULTIPLY', _math(nt, 'LESS_THAN', scs.outputs["Red"], 0.07),
                     _math(nt, 'LESS_THAN', sc.outputs["Distance"], 0.45))
        col = _mix_rgb(nt, scar, body, lin((0.58, 0.585, 0.57)))
        nt.links.new(col, b.inputs["Base Color"])
        r = _math(nt, 'SUBTRACT', _madd(nt, n.outputs["Fac"], 0.12, 0.28),
                  _math(nt, 'MULTIPLY', rib, 0.2))
        _set_rough(nt, b, _mix_f(nt, scar, r, 0.62))
        _chain_normal(nt, b, rib, 0.18, distance=0.0012)
        _chain_normal(nt, b, _math(nt, 'SUBTRACT', 1.0, scar), 0.35, distance=0.0008)
        b.inputs["IOR"].default_value = 1.45
        _coat_mask(nt, b, _mix_f(nt, scar, 1.0, 0.05), 0.05)
        edge_tint(m, (0.86, 0.92, 0.93), amount=0.45)
        sparkle(m, cell_m=0.0022, density=0.1, gloss=0.3, strength=0.18)
    elif species == "slagroot":
        cr = _voronoi(nt, _stretch(nt, tc, axis, 0.5), 0.008, 'DISTANCE_TO_EDGE')
        crack = _mr(nt, cr.outputs["Distance"], 0.0, 0.06, 1.0, 0.0, smooth=True)
        n = _noise(nt, tc, 18.0, 5.0, 0.6)
        plate = _ramp(nt, n.outputs["Fac"], [(0.3, lin((0.065, 0.056, 0.05))), (0.7, lin((0.15, 0.115, 0.09)))])
        n2 = _noise(nt, tc, 40.0, 3.0, 0.5)
        cc = _mix_rgb(nt, n2.outputs["Fac"], lin((0.46, 0.2, 0.07)), lin((0.05, 0.035, 0.03)))
        col = _mix_rgb(nt, crack, plate, cc)
        nt.links.new(col, b.inputs["Base Color"])
        _set_rough(nt, b, _mix_f(nt, crack, _madd(nt, n.outputs["Fac"], 0.15, 0.36), 0.85))
        _chain_normal(nt, b, _math(nt, 'SUBTRACT', 1.0, crack), 0.5, distance=0.0015)
        _coat_mask(nt, b, _mix_f(nt, crack, 0.45, 0.0), 0.2)
    elif species == "velvetspine":
        rd = _noise(nt, tc, 110.0, 6.0, 0.6)
        nt.links.new(_stretch(nt, tc, axis, 0.12), rd.inputs["Vector"])
        ridge = _mr(nt, rd.outputs["Fac"], 0.52, 0.64, smooth=True)
        n = _noise(nt, tc, 20.0, 4.0, 0.5)
        groove = _ramp(nt, n.outputs["Fac"], [(0.3, lin((0.17, 0.11, 0.095))), (0.7, lin((0.3, 0.21, 0.185)))])
        col = _mix_rgb(nt, _math(nt, 'MULTIPLY', ridge, 0.8), groove, lin((0.42, 0.35, 0.32)))
        nt.links.new(col, b.inputs["Base Color"])
        _set_rough(nt, b, _madd(nt, n.outputs["Fac"], 0.1, 0.78))
        _chain_normal(nt, b, ridge, 0.45, distance=0.002)
        sparkle(m, cell_m=0.0016, density=0.03, gloss=0.12, strength=0.35)   # opal needle tips
    elif species == "asterbark":
        fs = _noise(nt, tc, 22.0, 5.0, 0.6)
        nt.links.new(_stretch(nt, tc, axis, 0.1), fs.inputs["Vector"])
        fis = _mr(nt, fs.outputs["Fac"], 0.38, 0.5, 1.0, 0.0, smooth=True)
        n = _noise(nt, tc, 30.0, 4.0, 0.5)
        plate = _ramp(nt, n.outputs["Fac"], [(0.3, lin((0.085, 0.065, 0.058))), (0.7, lin((0.16, 0.115, 0.1)))])
        col = _mix_rgb(nt, fis, plate, lin((0.22, 0.1, 0.07)))
        nt.links.new(col, b.inputs["Base Color"])
        _set_rough(nt, b, _madd(nt, n.outputs["Fac"], 0.12, 0.64))
        _chain_normal(nt, b, _math(nt, 'SUBTRACT', 1.0, fis), 0.45, distance=0.002)
        _flecks(m, 0.0012, 0.035, (0.62, 0.62, 0.64), rough=0.12, tilt=0.6)
        glaze(m, (0.1, 0.3))
    else:
        raise KeyError(species)
    _M[k] = m
    return m


# ─── Rock, ore and mineral (3.1) ─────────────────────────────────────

def basalt(key="", polish=0.0, weather=0.0, vesicles=0.05, tint=(0.27, 0.265, 0.26)):
    """Basalt (plagioclase + pyroxene + olivine, ~10% FeO): matte charcoal
    grey, fine-grained -- a dark groundmass salted with tiny pale
    plagioclase laths and glassy-black pyroxene grains, gas vesicles; S0.
    polish 0-1: a pecked-and-ground celt face (darker, glossier --
    grinding removes the micro-scatter); weather 0-1: iron-red oxide
    patina (IronBasalt ground). The scan supplies only relief."""
    k = ("basalt", key, polish, weather, vesicles, tint)
    if k in _M:
        return _M[k]
    maps = _pbr().ambientcg("Rock030")
    m, nt, b, tc = _new("Basalt_" + key)
    vec = _map(nt, tc, (3.0, 3.0, 3.0))
    t = tuple(c * (1.0 - 0.2 * polish) for c in tint)
    n = _noise(nt, tc, 9.0, 6.0, 0.6)
    col = _ramp(nt, n.outputs["Fac"], [(0.3, tuple(c * 0.86 for c in lin(t))),
                                      (0.7, tuple(c * 1.1 for c in lin(t)))])
    fine = _noise(nt, tc, 900.0, 2.0, 0.5)             # groundmass salt-and-pepper
    col = _scale_col(nt, col, _madd(nt, fine.outputs["Fac"], 0.3, 0.85))
    pl = _voronoi(nt, _stretch(nt, tc, 'Y', 0.35), 0.0009)       # plagioclase laths
    ps = _sep(nt, pl.outputs["Color"])
    lath = _math(nt, 'MULTIPLY', _math(nt, 'LESS_THAN', ps.outputs["Red"], 0.09),
                 _math(nt, 'LESS_THAN', pl.outputs["Distance"], 0.35))
    col = _mix_rgb(nt, _math(nt, 'MULTIPLY', lath, 0.6), col, lin((0.5, 0.5, 0.48)))
    if weather:
        wn = _noise(nt, tc, 4.0, 5.0, 0.6)
        col = _mix_rgb(nt, _math(nt, 'MULTIPLY', _mr(nt, wn.outputs["Fac"], 0.45, 0.68, smooth=True), weather),
                       col, lin((0.42, 0.22, 0.13)))
        col = _mix_rgb(nt, _math(nt, 'MULTIPLY', _cavity(nt, 0.01), weather * 0.8), col, lin((0.36, 0.17, 0.09)))
    r = _scan_rough(nt, vec, maps["rough"], 0.68 - 0.36 * polish, 0.9 - 0.42 * polish)
    if vesicles:
        vo = _voronoi(nt, tc.outputs["Object"], 0.0035)
        vs = _sep(nt, vo.outputs["Color"])
        hole = _math(nt, 'MULTIPLY', _math(nt, 'LESS_THAN', vs.outputs["Red"], vesicles),
                     _mr(nt, vo.outputs["Distance"], 0.22, 0.32, 1.0, 0.0, smooth=True))
        col = _mix_rgb(nt, hole, col, lin((0.04, 0.04, 0.04)))
        r = _mix_f(nt, hole, r, 0.95)
    nt.links.new(col, b.inputs["Base Color"])
    _set_rough(nt, b, r)
    _scan_normal(nt, b, vec, maps["nor_gl"], 0.8 - 0.55 * polish)
    if vesicles:
        _chain_normal(nt, b, _math(nt, 'SUBTRACT', 1.0, hole), 0.6, distance=0.0012)
    b.inputs["IOR"].default_value = 1.6
    if polish:
        sparkle(m, cell_m=0.0008, density=0.06, gloss=0.5, strength=0.1)
    _M[k] = m
    return m


def chert(key="Razorstone", tint=(0.42, 0.37, 0.31), band=(0.31, 0.27, 0.23), edge=(0.66, 0.57, 0.44),
          cortex=0.0, coat=S2):
    """Chert (Razor Shard / Razorstone): microcrystalline quartz, waxy
    lustre, mottled and faintly banded, conchoidal ripples; thin edges go
    honey-translucent (S2). cortex 0-1: chalky nodule rind."""
    k = ("chert", key, tint, cortex)
    if k in _M:
        return _M[k]
    m, nt, b, tc = _new("Chert_" + key)
    n = _noise(nt, tc, 11.0, 6.0, 0.6)
    col = _ramp(nt, n.outputs["Fac"], [(0.3, tuple(c * 0.82 for c in lin(tint))),
                                      (0.72, tuple(min(1.0, c * 1.12) for c in lin(tint)))])
    wb = nt.nodes.new("ShaderNodeTexWave")
    wb.wave_type = 'BANDS'
    wb.bands_direction = 'DIAGONAL'
    wb.inputs["Scale"].default_value = 9.0
    wb.inputs["Distortion"].default_value = 7.0
    wb.inputs["Detail"].default_value = 3.0
    nt.links.new(tc.outputs["Object"], wb.inputs["Vector"])
    col = _mix_rgb(nt, _math(nt, 'MULTIPLY', _mr(nt, wb.outputs["Fac"], 0.6, 0.9), 0.55), col, lin(band))
    sp = _noise(nt, tc, 260.0, 2.0, 0.5)
    col = _scale_col(nt, col, _madd(nt, sp.outputs["Fac"], 0.16, 0.92))
    r = _madd(nt, n.outputs["Fac"], 0.12, 0.3)
    rp = nt.nodes.new("ShaderNodeTexWave")          # conchoidal ripple rings
    rp.wave_type = 'RINGS'
    rp.rings_direction = 'SPHERICAL'
    rp.inputs["Scale"].default_value = 26.0
    rp.inputs["Distortion"].default_value = 5.0
    rp.inputs["Detail"].default_value = 1.5
    nt.links.new(tc.outputs["Object"], rp.inputs["Vector"])
    cw = None
    if cortex:
        cn = _noise(nt, tc, 7.0, 5.0, 0.6)
        cm = _math(nt, 'MULTIPLY', _mr(nt, cn.outputs["Fac"], 0.55, 0.62, smooth=True), cortex * 2.0)
        cm = _math(nt, 'MINIMUM', cm, 1.0)
        cr = _ramp(nt, cn.outputs["Fac"], [(0.5, lin((0.7, 0.67, 0.6))), (0.8, lin((0.82, 0.79, 0.72)))])
        col = _mix_rgb(nt, cm, col, cr)
        r = _mix_f(nt, cm, r, 0.9)
        cw = _mix_f(nt, cm, coat[0], 0.0)
    nt.links.new(col, b.inputs["Base Color"])
    _set_rough(nt, b, r)
    _chain_normal(nt, b, rp.outputs["Fac"], 0.1, distance=0.0015)
    b.inputs["IOR"].default_value = 1.54
    glaze(m, coat, ior=1.54)
    if cw is not None:
        _coat_mask(nt, b, cw, coat[1])
    edge_tint(m, edge, amount=0.55)
    sparkle(m, cell_m=0.002, density=0.05, gloss=0.4, strength=0.12)
    _M[k] = m
    return m


def flint(key="StrikeChip", cortex=0.15):
    """Flint (Strike Chip): chert in nodules, grey-black, waxy (S2),
    grey-brown translucent at thin edges, chalky cortex patches."""
    return chert(key, tint=(0.21, 0.2, 0.2), band=(0.15, 0.145, 0.145), edge=(0.44, 0.39, 0.33), cortex=cortex)


def marcasite(key="Sparkstone", tarnish=0.25):
    """Marcasite FeS2 (orthorhombic; Sparkstone): pale bronze-grey metal
    (R ~50%), radiating fibrous fracture faces, tarnishing brown to
    iridescent purple-blue in damp air. Not an amber crystal."""
    k = ("marcasite", key, tarnish)
    if k in _M:
        return _M[k]
    m, nt, b, tc = _new("Marcasite_" + key)
    fib = _noise(nt, tc, 140.0, 3.0, 0.6)
    nt.links.new(_stretch(nt, tc, 'X', 0.06), fib.inputs["Vector"])
    rad = nt.nodes.new("ShaderNodeTexGradient")      # radiating sprays
    rad.gradient_type = 'RADIAL'
    nt.links.new(_map(nt, tc, (1.0, 1.0, 1.0)), rad.inputs["Vector"])
    radw = _math(nt, 'SINE', _math(nt, 'MULTIPLY', rad.outputs["Fac"], 420.0))
    dom = _voronoi(nt, tc.outputs["Object"], 0.006)
    ds = _sep(nt, dom.outputs["Color"])
    base = lin((0.75, 0.73, 0.64))
    shade = _madd(nt, ds.outputs["Red"], 0.2, 0.86)
    col = _scale_col(nt, base, shade)
    film = _noise(nt, tc, 9.0, 3.0, 0.5)
    tf = _ramp(nt, film.outputs["Fac"], [(0.3, lin((0.5, 0.39, 0.27))), (0.5, lin((0.56, 0.45, 0.33))),
                                        (0.68, lin((0.42, 0.36, 0.5))), (0.85, lin((0.36, 0.43, 0.58)))])
    tm = _noise(nt, tc, 5.0, 5.0, 0.6)
    tmask = _math(nt, 'MULTIPLY', _mr(nt, tm.outputs["Fac"], 0.55, 0.7, smooth=True), tarnish * 1.4)
    tmask = _math(nt, 'MINIMUM', _math(nt, 'MAXIMUM', tmask, _math(nt, 'MULTIPLY', _cavity(nt, 0.01), tarnish)), 1.0)
    col = _mix_rgb(nt, tmask, col, tf)
    nt.links.new(col, b.inputs["Base Color"])
    r = _madd(nt, fib.outputs["Fac"], 0.16, 0.16)
    r = _math(nt, 'ADD', r, _math(nt, 'MULTIPLY', ds.outputs["Green"], 0.12))
    _set_rough(nt, b, _math(nt, 'ADD', r, _math(nt, 'MULTIPLY', tmask, 0.12)))
    b.inputs["Metallic"].default_value = 1.0
    _chain_normal(nt, b, fib.outputs["Fac"], 0.25, distance=0.0008)
    _chain_normal(nt, b, radw, 0.06, distance=0.0006)
    _chain_normal(nt, b, ds.outputs["Blue"], 0.3, distance=0.001)      # domain facets
    sparkle(m, cell_m=0.0016, density=0.18, gloss=0.45, strength=0.3)
    _M[k] = m
    return m


def elbaite(key="Frostspark", tint=(0.6, 0.74, 0.8), axis='X'):
    """Elbaite tourmaline (Frostspark): Li-Na-Al borosilicate, n ~1.63,
    pale ice-blue (indicolite) to colourless; striated along the c-axis
    (`axis`), internal cleavage planes catching light; S3."""
    k = ("elbaite", key, tint, axis)
    if k in _M:
        return _M[k]
    m, nt, b, tc = _new("Elbaite_" + key)
    n = _noise(nt, tc, 7.0, 4.0, 0.55)
    zone = _noise(nt, tc, 3.0, 2.0, 0.5)    # c-axis colour zoning
    nt.links.new(_stretch(nt, tc, axis, 0.08), zone.inputs["Vector"])
    dz = _math(nt, 'ADD', _math(nt, 'MULTIPLY', n.outputs["Fac"], 0.5),
               _math(nt, 'MULTIPLY', zone.outputs["Fac"], 0.5))
    col = _ramp(nt, dz, [(0.3, tuple(c * 0.42 for c in lin(tint))), (0.55, lin(tint)),
                         (0.8, tuple(min(1.0, c * 1.2) for c in lin(tint)))])
    st = _noise(nt, tc, 380.0, 2.0, 0.5)
    nt.links.new(_stretch(nt, tc, axis, 0.02), st.inputs["Vector"])
    stri = _mr(nt, st.outputs["Fac"], 0.35, 0.65)
    fr = _voronoi(nt, _stretch(nt, tc, axis, 0.5), 0.012, 'DISTANCE_TO_EDGE')
    plane = _mr(nt, fr.outputs["Distance"], 0.0, 0.03, 1.0, 0.0, smooth=True)
    col = _mix_rgb(nt, _math(nt, 'MULTIPLY', plane, 0.35), col, lin((0.9, 0.95, 0.97)))
    col = _scale_col(nt, col, _madd(nt, stri, 0.2, 0.9))
    nt.links.new(col, b.inputs["Base Color"])
    _set_rough(nt, b, _madd(nt, stri, 0.04, 0.03))
    b.inputs["IOR"].default_value = 1.63
    _chain_normal(nt, b, stri, 0.14, distance=0.0005)
    glaze(m, (1.0, 0.03), ior=1.63)
    edge_tint(m, (0.88, 0.94, 0.96), amount=0.6)
    sparkle(m, cell_m=0.003, density=0.07, gloss=0.3, strength=0.15)
    _M[k] = m
    return m


def _black_glass(name, tint, rough, edge_rgb, hackle, specks, lap):
    m, nt, b, tc = _new(name)
    n = _noise(nt, tc, 5.0, 3.0)
    col = _ramp(nt, n.outputs["Fac"], [(0.3, tuple(c * 0.85 for c in lin(tint))),
                                      (0.7, tuple(c * 1.12 for c in lin(tint)))])
    if specks:      # magnetite microlites: sparse sub-metallic specks
        vo = _voronoi(nt, tc.outputs["Object"], 0.0012)
        vs = _sep(nt, vo.outputs["Color"])
        pick = _math(nt, 'MULTIPLY', _math(nt, 'LESS_THAN', vs.outputs["Red"], specks),
                     _math(nt, 'LESS_THAN', vo.outputs["Distance"], 0.3))
        col = _mix_rgb(nt, pick, col, lin((0.3, 0.3, 0.31)))
        nt.links.new(_mix_f(nt, pick, 0.0, 1.0), b.inputs["Metallic"])
    nt.links.new(col, b.inputs["Base Color"])
    r = _madd(nt, n.outputs["Fac"], 0.03, rough - 0.015)
    if lap:         # lapping scratches: faint parallel roughness streaks
        ls = _noise(nt, tc, 600.0, 2.0, 0.5)
        nt.links.new(_stretch(nt, tc, 'X', 0.01), ls.inputs["Vector"])
        r = _math(nt, 'ADD', r, _math(nt, 'MULTIPLY', _mr(nt, ls.outputs["Fac"], 0.55, 0.75), 0.04))
    _set_rough(nt, b, r)
    b.inputs["IOR"].default_value = 1.5
    if hackle:      # conchoidal ripple / hackle marks on knapped faces
        wv = nt.nodes.new("ShaderNodeTexWave")
        wv.wave_type = 'RINGS'
        wv.rings_direction = 'SPHERICAL'
        wv.inputs["Scale"].default_value = 14.0
        wv.inputs["Distortion"].default_value = 8.0
        wv.inputs["Detail"].default_value = 1.5
        nt.links.new(tc.outputs["Object"], wv.inputs["Vector"])
        _chain_normal(nt, b, wv.outputs["Fac"], hackle, distance=0.002)
    glaze(m, (1.0, max(0.02, rough * 0.6)), ior=1.5)
    edge_tint(m, edge_rgb, amount=0.65)
    return m


def tachylite(key="Darkglass", knapped=True):
    """Tachylite (Darkglass Chunk): basaltic volcanic glass crowded with
    magnetite nanocrystals -- weakly conductive, opaque black even at
    thin edges (brown-black, never clear), hackle ripples where knapped;
    S3."""
    k = ("tachylite", key, knapped)
    if k not in _M:
        _M[k] = _black_glass("Tachylite_" + key, (0.11, 0.1, 0.095), 0.06, (0.17, 0.115, 0.08),
                             0.07 if knapped else 0.0, 0.03, False)
    return _M[k]


def blackglass(key="Blackglass", lapped=True):
    """Blackglass Plate: the dense, magnetite-poor (insulating) tabular
    grade of the same glass, sawn and lapped flat -- near-mirror faces
    with faint lapping streaks, thin edges brown-black; S3."""
    k = ("blackglass", key, lapped)
    if k not in _M:
        _M[k] = _black_glass("Blackglass_" + key, (0.085, 0.085, 0.09), 0.035 if lapped else 0.06,
                             (0.15, 0.12, 0.1), 0.0 if lapped else 0.06, 0.0, lapped)
    return _M[k]


def native_copper(key="Sunwire", tarnish=0.65, verdigris=0.15):
    """Native copper (Sunwire): salmon metal (F0 ~ 0.95/0.64/0.54 linear)
    that tarnishes red-brown (cuprite Cu2O film) and, in sulfate water,
    grows green brochantite Cu4SO4(OH)6 crust in the recesses
    (dielectric, rough). Convex wear stays bright. S0."""
    k = ("copper", key, tarnish, verdigris)
    if k in _M:
        return _M[k]
    maps = _pbr().ambientcg("Metal047A")
    m, nt, b, tc = _new("NativeCopper_" + key)
    vec = _map(nt, tc, (7.0, 7.0, 7.0))
    clean = (0.98, 0.815, 0.755)
    n = _noise(nt, tc, 6.0, 5.0, 0.6)
    worn = _convex(nt, 0.002)
    tm = _math(nt, 'MULTIPLY', _mr(nt, n.outputs["Fac"], 0.2, 0.55), tarnish * 1.6)
    tm = _math(nt, 'MINIMUM', _math(nt, 'MULTIPLY', tm, _math(nt, 'SUBTRACT', 1.0, worn)), 1.0)
    cup = _ramp(nt, n.outputs["Fac"], [(0.3, lin((0.33, 0.15, 0.1))), (0.7, lin((0.56, 0.29, 0.19)))])
    col = _mix_rgb(nt, tm, lin(clean), cup)
    r = _scan_rough(nt, vec, maps["rough"], 0.18, 0.4)
    r = _math(nt, 'ADD', r, _math(nt, 'MULTIPLY', tm, 0.14))
    met = None
    if verdigris:
        gn = _noise(nt, tc, 14.0, 5.0, 0.6)
        gm = _math(nt, 'MAXIMUM', _math(nt, 'MULTIPLY', _cavity(nt, 0.012), 1.2),
                   _mr(nt, gn.outputs["Fac"], 0.62, 0.7))
        gm = _math(nt, 'MINIMUM', _math(nt, 'MULTIPLY', gm, verdigris * 2.5), 1.0)
        gcol = _ramp(nt, gn.outputs["Fac"], [(0.3, lin((0.22, 0.46, 0.36))), (0.7, lin((0.34, 0.6, 0.47)))])
        col = _mix_rgb(nt, gm, col, gcol)
        r = _mix_f(nt, gm, r, 0.85)
        met = _mix_f(nt, gm, 1.0, 0.0)
    nt.links.new(col, b.inputs["Base Color"])
    _set_rough(nt, b, r)
    if met is not None:
        nt.links.new(met, b.inputs["Metallic"])
    else:
        b.inputs["Metallic"].default_value = 1.0
    _scan_normal(nt, b, vec, maps["nor_gl"], 0.6)
    _M[k] = m
    return m


def bloom_iron(key="MagnetIron", axis='X', polish=0.5):
    """Bloomery iron (Magnet Ingot, smelted from magnetite + charcoal):
    forged wrought iron -- blue-black magnetite forge scale flaking to
    grey metal, hammer facets, bright ground edges, rust in the pits,
    and fayalite slag stringers drawn out along the forging `axis` (the
    tell-tale of bloom iron). Metal, S0."""
    k = ("bloomiron", key, axis, polish)
    if k in _M:
        return _M[k]
    m, nt, b, tc = _new("BloomIron_" + key)
    n = _noise(nt, tc, 10.0, 5.0, 0.6)
    edge = _convex(nt, 0.002)
    gm = _math(nt, 'MINIMUM', _math(nt, 'ADD', _math(nt, 'MULTIPLY', edge, 1.2),
                                     _math(nt, 'MULTIPLY', _mr(nt, n.outputs["Fac"], 0.55, 0.7), polish)), 1.0)
    # forge scale (Fe3O4, blue-black) flaked off in patches to grey iron
    fl = _noise(nt, tc, 22.0, 6.0, 0.65)
    flake = _mr(nt, fl.outputs["Fac"], 0.57, 0.61, smooth=True)
    scale_c = _ramp(nt, n.outputs["Fac"], [(0.3, lin((0.19, 0.195, 0.21))), (0.7, lin((0.27, 0.27, 0.285)))])
    bare = _ramp(nt, n.outputs["Fac"], [(0.3, lin((0.33, 0.325, 0.32))), (0.7, lin((0.41, 0.4, 0.39)))])
    col = _mix_rgb(nt, flake, scale_c, bare)
    col = _mix_rgb(nt, gm, col, lin((0.68, 0.675, 0.67)))
    sl = _noise(nt, tc, 240.0, 3.0, 0.6)
    nt.links.new(_stretch(nt, tc, axis, 0.03), sl.inputs["Vector"])
    slag = _math(nt, 'MULTIPLY', _mr(nt, sl.outputs["Fac"], 0.63, 0.7, smooth=True), 0.85)
    col = _mix_rgb(nt, slag, col, lin((0.11, 0.105, 0.1)))
    rs = _noise(nt, tc, 60.0, 4.0, 0.6)
    rust = _math(nt, 'MINIMUM', _math(nt, 'MULTIPLY', _cavity(nt, 0.006),
                                       _mr(nt, rs.outputs["Fac"], 0.45, 0.6)), 1.0)
    rust = _math(nt, 'MULTIPLY', rust, _math(nt, 'SUBTRACT', 1.0, gm))
    col = _mix_rgb(nt, rust, col, lin((0.36, 0.17, 0.07)))
    nt.links.new(col, b.inputs["Base Color"])
    r = _mix_f(nt, flake, _madd(nt, n.outputs["Fac"], 0.12, 0.55), 0.42)
    r = _mix_f(nt, gm, r, 0.22)
    r = _mix_f(nt, slag, r, 0.6)
    _set_rough(nt, b, _mix_f(nt, rust, r, 0.85))
    met = _mix_f(nt, slag, _mix_f(nt, flake, 0.75, 1.0), 0.0)
    nt.links.new(_mix_f(nt, rust, met, 0.0), b.inputs["Metallic"])
    hf = _voronoi(nt, tc.outputs["Object"], 0.008)
    _chain_normal(nt, b, _sep(nt, hf.outputs["Color"]).outputs["Red"], 0.16, distance=0.0015)
    _chain_normal(nt, b, flake, 0.1, distance=0.0004)
    _M[k] = m
    return m


# ─── Organics: resin, tar, wax (3.2) ─────────────────────────────────

def resin(key="Resin", tint=(0.52, 0.27, 0.055)):
    """Terpenoid resin (Resin Nodule, cured sap): amber-honey, n ~1.54;
    deep where thick, honey-pale at thin edges, trapped debris; S3."""
    k = ("resin", key, tint)
    if k in _M:
        return _M[k]
    m, nt, b, tc = _new("Resin_" + key)
    n = _noise(nt, tc, 9.0, 4.0, 0.55)
    fl = nt.nodes.new("ShaderNodeTexWave")          # flow lines from successive weeps
    fl.wave_type = 'BANDS'
    fl.bands_direction = 'Z'
    fl.inputs["Scale"].default_value = 18.0
    fl.inputs["Distortion"].default_value = 9.0
    fl.inputs["Detail"].default_value = 2.0
    nt.links.new(tc.outputs["Object"], fl.inputs["Vector"])
    depth = _math(nt, 'ADD', _math(nt, 'MULTIPLY', n.outputs["Fac"], 0.88),
                  _math(nt, 'MULTIPLY', fl.outputs["Fac"], 0.12))
    col = _ramp(nt, depth, [(0.25, lin((0.16, 0.055, 0.012))), (0.5, lin((0.33, 0.14, 0.03))),
                            (0.7, lin(tint)), (0.92, lin((0.7, 0.44, 0.12)))])
    col = _mix_rgb(nt, _math(nt, 'MULTIPLY', _cavity(nt, 0.02), 0.7), col, lin((0.22, 0.08, 0.02)))
    vo = _voronoi(nt, tc.outputs["Object"], 0.003)
    vs = _sep(nt, vo.outputs["Color"])
    deb = _math(nt, 'MULTIPLY', _math(nt, 'LESS_THAN', vs.outputs["Red"], 0.04),
                _math(nt, 'LESS_THAN', vo.outputs["Distance"], 0.22))
    col = _mix_rgb(nt, deb, col, lin((0.08, 0.04, 0.015)))
    nt.links.new(col, b.inputs["Base Color"])
    sm = _noise(nt, tc, 30.0, 3.0, 0.5)
    _set_rough(nt, b, _madd(nt, _mr(nt, sm.outputs["Fac"], 0.55, 0.75), 0.12, 0.06))
    b.inputs["IOR"].default_value = 1.54
    _chain_normal(nt, b, n.outputs["Fac"], 0.05, distance=0.002)
    glaze(m, (1.0, 0.04), ior=1.54)
    edge_tint(m, (0.86, 0.64, 0.26), amount=0.6)
    _M[k] = m
    return m


def tar(key="Pitch", kind="pitch"):
    """kind 'pitch': dry-distilled resin tar (Pitch Jar; the birch-tar
    hafting glue) -- black-brown, glossy, brown at thin smears.
    kind 'tar': natural bitumen (Tar Glob) -- dead black, wet gloss,
    dust caught on it. Both S3."""
    k = ("tar", key, kind)
    if k in _M:
        return _M[k]
    pitch = kind == "pitch"
    m, nt, b, tc = _new(("Pitch_" if pitch else "Tar_") + key)
    n = _noise(nt, tc, 7.0, 3.0, 0.5)
    base = (0.075, 0.06, 0.05) if pitch else (0.048, 0.048, 0.05)
    col = _ramp(nt, n.outputs["Fac"], [(0.3, tuple(c * 0.8 for c in lin(base))), (0.7, lin(base))])
    r = _madd(nt, n.outputs["Fac"], 0.05, 0.08 if pitch else 0.05)
    if not pitch:   # dust stuck to the sticky surface
        vo = _voronoi(nt, tc.outputs["Object"], 0.0015)
        vs = _sep(nt, vo.outputs["Color"])
        dust = _math(nt, 'LESS_THAN', vs.outputs["Red"], 0.05)
        col = _mix_rgb(nt, dust, col, lin((0.32, 0.3, 0.27)))
        r = _mix_f(nt, dust, r, 0.8)
    nt.links.new(col, b.inputs["Base Color"])
    _set_rough(nt, b, r)
    dr = _noise(nt, tc, 3.0, 2.0, 0.4)
    nt.links.new(_stretch(nt, tc, 'Z', 0.4, 1.0), dr.inputs["Vector"])
    _chain_normal(nt, b, dr.outputs["Fac"], 0.12, distance=0.004)
    b.inputs["IOR"].default_value = 1.55
    glaze(m, (1.0, 0.04), ior=1.55)
    edge_tint(m, (0.26, 0.14, 0.06) if pitch else (0.12, 0.1, 0.08), amount=0.6)
    _M[k] = m
    return m


def wax(key="Wax", tint=(0.86, 0.79, 0.6)):
    """Wax esters (Wax Clump; nest-builder wax): waxy cream, soft
    translucent edges, smeared surface; S1."""
    k = ("wax", key, tint)
    if k in _M:
        return _M[k]
    m, nt, b, tc = _new("Wax_" + key)
    n = _noise(nt, tc, 12.0, 4.0, 0.5)
    col = _ramp(nt, n.outputs["Fac"], [(0.3, tuple(c * 0.86 for c in lin(tint))), (0.75, lin(tint))])
    col = _mix_rgb(nt, _math(nt, 'MULTIPLY', _cavity(nt, 0.01), 0.5), col, tuple(c * 0.55 for c in lin(tint)))
    nt.links.new(col, b.inputs["Base Color"])
    sm = _noise(nt, tc, 22.0, 3.0, 0.5)
    nt.links.new(_stretch(nt, tc, 'X', 0.3), sm.inputs["Vector"])
    _set_rough(nt, b, _madd(nt, sm.outputs["Fac"], 0.18, 0.4))
    _chain_normal(nt, b, sm.outputs["Fac"], 0.12, distance=0.002)
    b.inputs["IOR"].default_value = 1.45
    glaze(m, (0.14, 0.35))
    edge_tint(m, (0.95, 0.91, 0.76), amount=0.45)
    _M[k] = m
    return m


def evaporite(key="", kind="alum"):
    """Brine-crust evaporites. kind 'alum' (KAl(SO4)2.12H2O, Bitter
    Crystal / the tawing salt): colourless-white octahedral facets,
    vitreous (S2); 'epsomite' (MgSO4.7H2O): white fibrous silky crust;
    'trona' (Na2CO3.NaHCO3.2H2O, Flux Pebble): dull white-grey crust."""
    k = ("evap", key, kind)
    if k in _M:
        return _M[k]
    m, nt, b, tc = _new(f"Evaporite_{kind}{key}")
    n = _noise(nt, tc, 10.0, 5.0, 0.6)
    if kind == "alum":
        vo = _voronoi(nt, tc.outputs["Object"], 0.004)
        vs = _sep(nt, vo.outputs["Color"])
        col = _ramp(nt, vs.outputs["Red"], [(0.0, lin((0.66, 0.68, 0.68))), (0.6, lin((0.84, 0.85, 0.84))),
                                           (1.0, lin((0.92, 0.92, 0.9)))])
        col = _mix_rgb(nt, _math(nt, 'MULTIPLY', _cavity(nt, 0.008), 0.6), col, lin((0.45, 0.42, 0.37)))
        nt.links.new(col, b.inputs["Base Color"])
        _set_rough(nt, b, _madd(nt, vs.outputs["Green"], 0.15, 0.1))
        _chain_normal(nt, b, vs.outputs["Blue"], 0.7, distance=0.0015)       # octahedral faces
        glaze(m, (0.7, 0.08), ior=1.46)
        b.inputs["IOR"].default_value = 1.46
        sparkle(m, cell_m=0.002, density=0.2, gloss=0.3, strength=0.3)
    elif kind == "epsomite":
        fb = _noise(nt, tc, 260.0, 3.0, 0.6)
        nt.links.new(_stretch(nt, tc, 'Z', 0.04), fb.inputs["Vector"])
        col = _ramp(nt, fb.outputs["Fac"], [(0.3, lin((0.8, 0.8, 0.78))), (0.7, lin((0.93, 0.93, 0.91)))])
        nt.links.new(col, b.inputs["Base Color"])
        _set_rough(nt, b, _madd(nt, fb.outputs["Fac"], 0.15, 0.25))
        _chain_normal(nt, b, fb.outputs["Fac"], 0.3, distance=0.0008)
        glaze(m, (0.4, 0.15), ior=1.45)
        b.inputs["IOR"].default_value = 1.45
    else:
        col = _ramp(nt, n.outputs["Fac"], [(0.3, lin((0.6, 0.585, 0.55))), (0.55, lin((0.8, 0.78, 0.73))),
                                          (0.8, lin((0.88, 0.87, 0.83)))])
        nt.links.new(col, b.inputs["Base Color"])
        _set_rough(nt, b, _madd(nt, n.outputs["Fac"], 0.15, 0.68))
        _chain_normal(nt, b, n.outputs["Fac"], 0.5, distance=0.002)
        sparkle(m, cell_m=0.0015, density=0.05, gloss=0.5, strength=0.2)
    _M[k] = m
    return m


# ─── Hide, leather, sinew, fibre, bone (3.2) ─────────────────────────

def pebble_hide(key="RawHide", tint=(0.55, 0.47, 0.38), seam_coat=0.6, cell_m=0.0035, iron=False):
    """Hair side of a Rift hide -- there is NO fur on the Rift. Collagen
    dermis whose epidermis carries opal platelets: 'matte, pebble-grain
    with reflective seams' (Courser). Pebbles stay matte (S1); the seams
    between them are glassy (coat + glints). iron=True adds magnetite
    flecks (Vaultback Dray, iron-ground hides)."""
    k = ("pebble", key, tint, seam_coat, cell_m, iron)
    if k in _M:
        return _M[k]
    m, nt, b, tc = _new("PebbleHide_" + key)
    vo = _voronoi(nt, tc.outputs["Object"], cell_m, 'F1', 0.9)
    ve = _voronoi(nt, tc.outputs["Object"], cell_m, 'DISTANCE_TO_EDGE', 0.9)
    seam = _mr(nt, ve.outputs["Distance"], 0.0, 0.09, 1.0, 0.0, smooth=True)
    dome = _mr(nt, vo.outputs["Distance"], 0.0, 0.7, 1.0, 0.0, smooth=True)
    vs = _sep(nt, vo.outputs["Color"])
    n = _noise(nt, tc, 5.0, 4.0, 0.55)
    col = _scale_col(nt, lin(tint), _math(nt, 'MULTIPLY',
                                          _madd(nt, vs.outputs["Red"], 0.22, 0.88),
                                          _madd(nt, n.outputs["Fac"], 0.3, 0.85)))
    col = _mix_rgb(nt, _math(nt, 'MULTIPLY', seam, 0.65), col, tuple(c * 0.5 for c in lin(tint)))
    nt.links.new(col, b.inputs["Base Color"])
    _set_rough(nt, b, _mix_f(nt, seam, _madd(nt, vs.outputs["Green"], 0.12, 0.66), 0.32))
    _chain_normal(nt, b, dome, 0.45, distance=cell_m * 0.25)
    _coat_mask(nt, b, _math(nt, 'MULTIPLY', seam, seam_coat), 0.1)
    sparkle(m, cell_m=max(0.0015, cell_m * 0.45), density=0.06, gloss=0.3, strength=0.15)
    if iron:
        iron_flecks(m, cell_m=0.003, density=0.06)
    _M[k] = m
    return m


def _leather_scan(name, tint, rough, nstr, coat, grime):
    maps = _pbr().polyhaven_texture("brown_leather", "1k")
    m, nt, b, tc = _new(name)
    vec = _map(nt, tc, (6.0, 6.0, 6.0))
    col = _dyed_scan(nt, vec, maps["diff"], tint)
    col = _mix_rgb(nt, _math(nt, 'MULTIPLY', _cavity(nt, 0.012), grime), col, tuple(c * 0.55 for c in lin(tint)))
    nt.links.new(col, b.inputs["Base Color"])
    if "rough" in maps:
        _set_rough(nt, b, _scan_rough(nt, vec, maps["rough"], rough[0], rough[1]))
    else:
        b.inputs["Roughness"].default_value = sum(rough) / 2
    if "nor_gl" in maps:
        _scan_normal(nt, b, vec, maps["nor_gl"], nstr)
    glaze(m, coat)
    return m


def tawed_leather(key="Tawed", tint=(0.8, 0.71, 0.56)):
    """Alum-tawed leather (Leather Sheet / Leather Roll): Tanning Salts =
    Bitter Crystal alum + wood ash + sour brine; aluminium sulfate
    cross-links the collagen, so the leather is PALE and soft. Matte S1,
    sparse opal-platelet glints left from the scraped epidermis."""
    k = ("tawed", key, tint)
    if k not in _M:
        m = _leather_scan("Tawed_" + key, tint, (0.55, 0.78), 0.8, (0.12, 0.3), 0.45)
        sparkle(m, cell_m=0.002, density=0.025, gloss=0.4, strength=0.12)
        _M[k] = m
    return _M[k]


def boiled_leather(key="Boiled", tint=(0.37, 0.225, 0.12)):
    """Hardened (boiled, wax-sealed) hide -- cuir bouilli: the Boiled
    Leather Vest and knapsack. Dark amber-brown, stiff, semi-gloss (S1-S2),
    darker burnished edges."""
    k = ("boiled", key, tint)
    if k not in _M:
        m = _leather_scan("Boiled_" + key, tint, (0.42, 0.64), 0.7, (0.22, 0.3), 0.7)
        nt = m.node_tree
        b = _principled(m)
        tc = nt.nodes.new("ShaderNodeTexCoord")
        hn = _noise(nt, tc, 7.0, 5.0, 0.6)       # uneven scorch from the hot-water / wax set
        mott = _madd(nt, _mr(nt, hn.outputs["Fac"], 0.3, 0.7), 0.45, 0.72)
        nt.links.new(_scale_col(nt, _color_socket(nt, b), mott), b.inputs["Base Color"])
        edge_tint(m, tuple(c * 0.55 for c in tint), amount=0.45)
        _M[k] = m
    return _M[k]


def rawhide(key="Rawhide", tint=(0.78, 0.63, 0.41)):
    """Untanned, scraped, dried hide (rawhide: travois beds, lashing
    thongs): horn-hard parchment, blotchy amber-cream, darker where thick
    or fatty, a faint net of dried vessels, scraper marks along the
    hide; S1."""
    k = ("rawhide", key, tint)
    if k in _M:
        return _M[k]
    m, nt, b, tc = _new("Rawhide_" + key)
    n = _noise(nt, tc, 5.0, 6.0, 0.65)
    col = _ramp(nt, n.outputs["Fac"], [(0.22, tuple(c * 0.5 for c in lin(tint))), (0.45, tuple(c * 0.8 for c in lin(tint))),
                                      (0.65, lin(tint)), (0.85, tuple(min(1.0, c * 1.12) for c in lin(tint)))])
    vn = _voronoi(nt, _map(nt, tc, (1.0, 1.6, 1.0)), 0.022, 'DISTANCE_TO_EDGE')
    vein = _math(nt, 'MULTIPLY', _mr(nt, vn.outputs["Distance"], 0.0, 0.035, 1.0, 0.0, smooth=True), 0.18)
    col = _mix_rgb(nt, vein, col, tuple(c * 0.55 for c in lin(tint)))
    sc = _noise(nt, tc, 70.0, 2.0, 0.5)
    nt.links.new(_stretch(nt, tc, 'X', 0.08), sc.inputs["Vector"])
    col = _scale_col(nt, col, _madd(nt, sc.outputs["Fac"], 0.16, 0.92))
    nt.links.new(col, b.inputs["Base Color"])
    _set_rough(nt, b, _madd(nt, sc.outputs["Fac"], 0.14, 0.4))
    wr = _noise(nt, tc, 18.0, 4.0, 0.6)
    _chain_normal(nt, b, wr.outputs["Fac"], 0.25, distance=0.002)
    _chain_normal(nt, b, vein, 0.1, distance=0.0008)
    _chain_normal(nt, b, sc.outputs["Fac"], 0.06, distance=0.0008)
    glaze(m, (0.3, 0.2))
    edge_tint(m, (0.9, 0.76, 0.5), amount=0.45)
    _M[k] = m
    return m


def sinew(key="Sinew", tint=(0.72, 0.52, 0.28), axis='X'):
    """Dried collagen tendon (Sinew Strand; bowstrings, hafting lashings
    that shrink tight as they dry): translucent honey-amber, fine
    parallel fibres along `axis`; S1."""
    k = ("sinew", key, tint, axis)
    if k in _M:
        return _M[k]
    m, nt, b, tc = _new("Sinew_" + key)
    fb = _noise(nt, tc, 900.0, 2.0, 0.5)
    nt.links.new(_stretch(nt, tc, axis, 0.06), fb.inputs["Vector"])
    n = _noise(nt, tc, 40.0, 3.0, 0.5)
    col = _ramp(nt, n.outputs["Fac"], [(0.3, tuple(c * 0.62 for c in lin(tint))), (0.7, lin(tint))])
    col = _scale_col(nt, col, _madd(nt, fb.outputs["Fac"], 0.34, 0.8))
    col = _mix_rgb(nt, _math(nt, 'MULTIPLY', _cavity(nt, 0.004), 0.6), col, tuple(c * 0.4 for c in lin(tint)))
    nt.links.new(col, b.inputs["Base Color"])
    _set_rough(nt, b, _madd(nt, fb.outputs["Fac"], 0.14, 0.3))
    _chain_normal(nt, b, fb.outputs["Fac"], 0.22, distance=0.0004)
    glaze(m, (0.3, 0.22))
    edge_tint(m, (0.88, 0.7, 0.44), amount=0.4, radius=0.0004)
    _M[k] = m
    return m


def sinew(key="Sinew", tint=(0.8, 0.64, 0.42)):
    """Dried collagen tendon (Sinew Strand; bowstrings, hafting lashings
    that shrink tight as they dry): translucent amber, fine fibres; S1."""
    k = ("sinew", key, tint)
    if k in _M:
        return _M[k]
    m, nt, b, tc = _new("Sinew_" + key)
    fb = _noise(nt, tc, 900.0, 2.0, 0.5)
    nt.links.new(_stretch(nt, tc, 'X', 0.15), fb.inputs["Vector"])
    n = _noise(nt, tc, 40.0, 3.0, 0.5)
    col = _ramp(nt, n.outputs["Fac"], [(0.3, tuple(c * 0.72 for c in lin(tint))), (0.7, lin(tint))])
    col = _scale_col(nt, col, _madd(nt, fb.outputs["Fac"], 0.2, 0.9))
    col = _mix_rgb(nt, _math(nt, 'MULTIPLY', _cavity(nt, 0.004), 0.6), col, tuple(c * 0.45 for c in lin(tint)))
    nt.links.new(col, b.inputs["Base Color"])
    _set_rough(nt, b, _madd(nt, fb.outputs["Fac"], 0.14, 0.32))
    _chain_normal(nt, b, fb.outputs["Fac"], 0.15, distance=0.0004)
    glaze(m, (0.25, 0.25))
    edge_tint(m, (0.94, 0.83, 0.62), amount=0.5)
    _M[k] = m
    return m


def fibre_cord(key="Cord", tint=(0.66, 0.58, 0.43), scale=45.0):
    """Retted, reverse-wrap twined bast cord (Fiber Bundle / Binding
    Rope from Spiral Reed, Threadmold, fiber nodes): straw-tan satin with
    sparse phytolith glints from the silica-rich epidermis; S1."""
    k = ("cord", key, tint, scale)
    if k in _M:
        return _M[k]
    maps = _pbr().ambientcg("Rope001")
    m, nt, b, tc = _new("FibreCord_" + key)
    vec = _map(nt, tc, (scale, scale, scale))
    col = _dyed_scan(nt, vec, maps["diff"], tint)
    nt.links.new(col, b.inputs["Base Color"])
    _set_rough(nt, b, _scan_rough(nt, vec, maps["rough"], 0.5, 0.8))
    _scan_normal(nt, b, vec, maps["nor_gl"], 1.0)
    glaze(m, (0.12, 0.3))
    sparkle(m, cell_m=0.0015, density=0.03, gloss=0.4, strength=0.1)
    _M[k] = m
    return m


def fibre_weave(key="Fiberweave", tint=(0.64, 0.56, 0.41), scale=6.0):
    """Hand-woven native fibre cloth (Fiberweave rig, Field Satchel, sacks,
    Cloth Patch): straw-tan plain weave with the faint satin and sparse
    glints of silica-rich bast fibre; S1."""
    k = ("weave", key, tint, scale)
    if k in _M:
        return _M[k]
    maps = _pbr().polyhaven_texture("hessian_230", "1k")
    m, nt, b, tc = _new("FibreWeave_" + key)
    vec = _map(nt, tc, (scale, scale, scale))
    col = _dyed_scan(nt, vec, maps["diff"], tint)
    nt.links.new(col, b.inputs["Base Color"])
    if "rough" in maps:
        _set_rough(nt, b, _scan_rough(nt, vec, maps["rough"], 0.55, 0.85))
    else:
        b.inputs["Roughness"].default_value = 0.72
    if "nor_gl" in maps:
        _scan_normal(nt, b, vec, maps["nor_gl"], 1.0)
    glaze(m, (0.1, 0.3))
    sparkle(m, cell_m=0.0015, density=0.03, gloss=0.4, strength=0.1)
    _M[k] = m
    return m


def opal_bone(key="Bone", tint=(0.86, 0.83, 0.76), axis='X'):
    """Rift 'bone': opaque off-white opal-A + protein composite (silica
    laminae bonded by protein; pores and interfaces scatter, so never
    clear). Laminae along `axis`, satin glaze, milky thin edges, grime in
    the pores; S2."""
    k = ("bone", key, tint, axis)
    if k in _M:
        return _M[k]
    maps = _pbr().ambientcg("Ivory001A")
    m, nt, b, tc = _new("OpalBone_" + key)
    vec = _map(nt, tc, (6.0, 6.0, 6.0))
    col = _dyed_scan(nt, vec, maps["diff"], tint)
    wv = nt.nodes.new("ShaderNodeTexWave")
    wv.wave_type = 'RINGS'
    wv.rings_direction = axis
    wv.inputs["Scale"].default_value = 0.314 / 0.0011
    wv.inputs["Distortion"].default_value = 3.0
    wv.inputs["Detail Scale"].default_value = 0.05
    nt.links.new(_map(nt, tc, loc=(0.0, 0.0, 0.0)), wv.inputs["Vector"])
    lam = _madd(nt, wv.outputs["Fac"], 0.14, 0.9)
    col = _scale_col(nt, col, lam)
    on = _noise(nt, tc, 8.0, 4.0, 0.55)                 # milky opal / warm protein zones
    col = _mix_rgb(nt, _math(nt, 'MULTIPLY', _mr(nt, on.outputs["Fac"], 0.55, 0.72), 0.45), col,
                   lin((0.76, 0.8, 0.82)))
    col = _mix_rgb(nt, _math(nt, 'MULTIPLY', _mr(nt, on.outputs["Fac"], 0.25, 0.4, 1.0, 0.0), 0.4), col,
                   lin((0.74, 0.66, 0.52)))
    hp = _voronoi(nt, _stretch(nt, tc, axis, 0.25), 0.0012)   # canal pores along the laminae
    hs = _sep(nt, hp.outputs["Color"])
    pore = _math(nt, 'MULTIPLY', _math(nt, 'LESS_THAN', hs.outputs["Red"], 0.12),
                 _math(nt, 'LESS_THAN', hp.outputs["Distance"], 0.2))
    col = _mix_rgb(nt, _math(nt, 'MULTIPLY', pore, 0.7), col, lin((0.36, 0.32, 0.26)))
    col = _mix_rgb(nt, _math(nt, 'MULTIPLY', _cavity(nt, 0.01), 0.7), col, lin((0.42, 0.37, 0.29)))
    nt.links.new(col, b.inputs["Base Color"])
    _set_rough(nt, b, _scan_rough(nt, vec, maps["rough"], 0.3, 0.5) if "rough" in maps
               else _madd(nt, wv.outputs["Fac"], 0.08, 0.36))
    _chain_normal(nt, b, wv.outputs["Fac"], 0.06, distance=0.0006)
    b.inputs["IOR"].default_value = 1.5
    glaze(m, S2, ior=1.45)
    edge_tint(m, (0.95, 0.94, 0.9), amount=0.45)
    sparkle(m, cell_m=0.002, density=0.05, gloss=0.4, strength=0.12)
    _M[k] = m
    return m


_SANDS = {
    # grade: (grain m, per-grain colour stops (sRGB), glint density)
    "clear":  (0.0007, [(0.0, (0.55, 0.55, 0.53)), (0.35, (0.76, 0.76, 0.74)), (0.7, (0.88, 0.88, 0.86)),
                        (0.92, (0.8, 0.73, 0.6))], 0.3),
    "silica": (0.0004, [(0.0, (0.8, 0.8, 0.78)), (1.0, (0.93, 0.93, 0.91))], 0.18),
    "basalt": (0.0011, [(0.0, (0.11, 0.11, 0.11)), (0.6, (0.24, 0.235, 0.23)), (1.0, (0.37, 0.33, 0.29))], 0.05),
}


def sinter_sand(key="", grade="clear", binder=None):
    """Opaline sinter sand. grade 'clear' (Clear Grit: hot-spring /
    biogenic opal grit, n ~1.45 -- pale translucent grains that glint),
    'silica' (Silica Sand: the washed fine white grade), 'basalt' (Grit
    Sand: dark basaltic grains). binder=sRGB fills the gaps (e.g. the
    wax of an Abrasive Pad)."""
    k = ("sand", key, grade, binder)
    if k in _M:
        return _M[k]
    grain, stops, glint = _SANDS[grade]
    m, nt, b, tc = _new(f"Sand_{grade}{key}")
    vo = _voronoi(nt, tc.outputs["Object"], grain)
    ve = _voronoi(nt, tc.outputs["Object"], grain, 'DISTANCE_TO_EDGE')
    vs = _sep(nt, vo.outputs["Color"])
    col = _ramp(nt, vs.outputs["Red"], [(p, lin(c)) for p, c in stops])
    gap = _mr(nt, ve.outputs["Distance"], 0.0, 0.12, 1.0, 0.0, smooth=True)
    if binder:
        col = _mix_rgb(nt, gap, col, lin(binder))
    else:
        col = _mix_rgb(nt, _math(nt, 'MULTIPLY', gap, 0.55), col, (0.0, 0.0, 0.0))
    nt.links.new(col, b.inputs["Base Color"])
    dome = _mr(nt, vo.outputs["Distance"], 0.0, 0.75, 1.0, 0.0, smooth=True)
    _set_rough(nt, b, _madd(nt, vs.outputs["Green"], 0.2, 0.42 if grade != "basalt" else 0.6))
    _chain_normal(nt, b, dome, 0.5, distance=grain * 0.3)
    b.inputs["IOR"].default_value = 1.45
    sparkle(m, cell_m=grain, density=glint, gloss=0.2, strength=0.3)
    _M[k] = m
    return m
