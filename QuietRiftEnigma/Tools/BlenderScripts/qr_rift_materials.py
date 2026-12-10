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
