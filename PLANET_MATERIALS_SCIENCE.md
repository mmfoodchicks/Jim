# Rift Materials Science — what things are made of, and why they look that way

**Status:** draft 2 (2026-12-10). Canon from a full sweep of every bible in
`GDD_Dictionaries/` (citations: VB = Visual World & Ecology Bible v1.5,
XL = Dev Data Appendix v1.5 VISUAL_WORLD, ENC = Encyclopedia/Field Manual,
MG = Master GDD v1.5). Where CLAUDE.md (2026-05-24, the user's later
ruling) and a bible disagree, CLAUDE.md wins: the moon is **Earth-mass**,
so ignore VB's one "low gravity" phrase.

**Who reads this:** anyone authoring a creature, plant, item or material
for Quiet Rift: Enigma (Blender builders, UE materials, item text, codex
entries). It is the "accurate sci-fi" contract: every look in the game
should trace back to a real element, a real mineral, or real chemistry
that an invented organism is allowed to use.

---

## 0. Ground rules

1. **The periodic table is universal.** Spectroscopy shows the same
   elements, in the same ratios to within a factor of a few, in stars
   across the galaxy. Nothing in the game is made of an invented
   element. Stable elements stop at lead (Z = 82); there is no room for
   a new stable "unobtainium".
2. **Minerals are universal where conditions match.** Quartz, olivine,
   pyroxene, feldspar, magnetite, pyrite and calcite crystallise the same
   way wherever temperature, pressure and composition allow. Meteorites
   carry the same minerals as Earth rocks. A Rift rock is an Earth rock
   formed under Rift conditions.
3. **Biochemistry is where we invent, within real chemistry.**
   - Rift life is carbon-based and water-solvent. Carbon is the only
     element that builds long, varied chains, and liquid water is
     abundant here. Amino acids occur in meteorites (Murchison, 1969),
     so the building blocks are common.
   - What is ours to invent: the specific proteins, pigments and genetic
     polymer, and the choice of skeletal minerals.
4. **Colonist names stay; the science sits beside them.** Canon rule:
   "Natural resource naming avoids Earth ore names" (ENC Items addendum
   §1). The user rule: real chemistry. Both hold if item names stay
   colonist names (Sunwire, Strike Chip, Frostspark) and the real
   mineralogy goes in guidebook and codex text in canon's own voice:
   *"a sharp, glass-hard chip that throws sparks when struck; Earth would
   call it flint"* (ENC §4.7, Strike Chip). §3 gives the "Earth would call
   it" line for every material.
5. **No Earth animal reskins.** "Creature models are not Earth reskins"
   (MG §14); "no Earthlike clones" (ENC Bestiary §2); "photoreal
   materials, believable biomechanics" (ENC Mounts §1). No bible creature
   has fur, feathers, hooves, a muzzle or eyeballs. Faces are "flat
   sensor plates"; mouths are ring-mouths, tri-lobed scrapers, cilia
   rings, iris or trapdoor forms. Limb counts are 10, 8, 6, 3 and 0 as
   often as 4.

---

## 1. Why the planet is glassy

**Premise:** Rift life builds its hard parts from **biogenic silica**
(opal-A, SiO₂·nH₂O, roughly 4–12 wt% water). Earth's life uses calcium
carbonate and calcium phosphate for most of that job.

**Earth precedent.** Every mechanism below already exists on Earth:

| Earth organism | Silica use |
|---|---|
| Diatoms | Glass frustules; about 6.7 Gt of Si a year in the ocean |
| Radiolarians | Glass skeletons |
| Glass sponges (*Euplectella*) | Laminated silica spicules that also conduct light like optical fibre |
| Horsetails (*Equisetum*) | Up to ~25% dry-weight silica |
| Rice husk, grasses | Phytoliths |
| Nettles | Hollow silica-tipped stinging hairs |

**Why silica wins here:**

- **Silicon is abundant.** It is the second most abundant element in any
  rocky crust (~28 wt% of Earth's).
- **Heat keeps it dissolved.** An Earth-mass body keeps radiogenic heat
  (⁴⁰K, ²³²Th, ²³⁸U) and primordial heat. That drives volcanism and
  hydrothermal circulation, which keep groundwater and shallow seas rich
  in dissolved silicic acid, Si(OH)₄. Amorphous silica saturates near
  ~2 mM at 25 °C and much higher in hot springs.
  - Earth's modern ocean is undersaturated (surface water < 0.1 mM)
    because diatoms strip it.
  - On the Rift, groundwater stays near saturation, so making glass
    costs an organism almost nothing.
- **Silica is cheap to build with.**
  - Polymerising Si(OH)₄ into opal is a **condensation reaction**:
    Si(OH)₄ → SiO₂ + 2 H₂O. At near-neutral pH, protein templates
    (silicateins in sponges, silaffins in diatoms) catalyse it at room
    temperature.
  - It needs far less energy than secreting carbonate against an acid
    gradient.
  - Rift organisms are assumed to carry silicatein-like enzymes in
    every lineage, plant and animal.
- **Dim light rewards glass.**
  - At 5.2 AU the sun delivers ~1/27 of Earth's light (~2,800 lux
    peak).
  - Translucent silica tissue lets light reach deeper photosynthetic
    layers, and silica fibres pipe light inward the way sponge spicules
    do.
  - That explains the canon "light-pipe veins" in Rift leaves.

**What this predicts visually.** These are the rules the art follows:

| Real property | Visual consequence |
|---|---|
| Opal-A has a refractive index of 1.43–1.46 and is micro-porous | Frosted, satin, milky-translucent rather than clear like window glass |
| Water fills the pores and matches index (hydrophane opal is clearer wet) | Wet tissue looks clearer and glossier than dry |
| Silica is hard (Mohs 5.5–6) but brittle | Edges chip in conchoidal arcs; worn surfaces polish to a shine |
| Thin silica layers over pigmented tissue | A glassy **clear coat** over a coloured body: the "silicate sheen" |
| Laminated spicules (silica + organic interlayers) | Fine growth lines; light catches as parallel micro-glints |
| Silica fibres guide light | Veins and spines that glow at their tips when backlit |

**What canon already says.** Canon never states a biochemistry. It does
name silica once ("edges silica-hardened like sharpened acrylic",
Knifeleaf Fan, ENC PLT-06). It also describes "frosted translucent bark"
(Glassbark), "frosted glass skin" (Lattice Bulb) and "ceramic back
plates" (Shardback), and lists "translucent organics" in the world's
master look (VB §2). Crystal Lichen "looks mineral until it sweats gel
along edges": a hydrated silica gel at a growing edge is exactly how
real biosilica is laid down. So the premise is **permitted and
supported by canon, and stated here for the first time.**

**Why silica and not calcium carbonate?** Calcium exists (Lime Powder,
mortar).

- **The main reason is supply plus enzymes.** Hydrothermal waters keep
  dissolved silica near saturation everywhere, and every Rift lineage
  carries silicatein-like enzymes, so glass is the cheapest hard
  material to grow.
- **Acid reinforces it, regionally.** In some districts surface waters
  are cold acid-sulfate brines: canon's Sour Brine and Bitter Crystal
  crusts. Oxidising iron sulfide makes sulfuric acid (FeS₂ + 3.5 O₂ +
  H₂O → Fe²⁺ + 2 SO₄²⁻ + 2 H⁺; acid mine drainage). Acid dissolves
  carbonate (CaCO₃ + 2 H⁺ → Ca²⁺ + CO₂ + H₂O) but leaves silica stable.
- **Other basins are alkaline.** That is where trona (Flux Pebble) and
  travertine calcite (the Lime Powder source) form.

**Iron is the second biomineral, by region.** Canon is explicit:
- Ironstag "ferric blade growths"
- Ferric Bloom "metallic petals with a dull red magnetic sheen"
- Asterbark "silver sparkle, iron red undertones"
- Vaultback Dray "iron flecks"

Most live on MagneticRidges / IronBasalt ground ("metallic dust, ferric
blooms"). Basalt itself is about 10% FeO, so the Vaultback Dray's iron
flecks on BasaltShelf are explained too. Earth precedent:
magnetite-capped chiton teeth; limpet teeth (goethite nanofibres in a
chitin matrix, ~4.9 GPa tensile); iron-sulfide scales on the scaly-foot
snail; magnetite chains in magnetotactic bacteria.

**Rule: silica is the default skeleton; iron cues go only where the
canon palette says iron or rust.** That means Ironstag, Vaultback Dray,
Trench Diggers, Crackrunner, Ferric Bloom and Asterbark, plus the
legacy Ironmantle Beetle. Every other species has no iron cue.

**"Bone".** Canon uses the word often ("three bone-hooks", "bone white",
"dirty bone teeth"; hunting yields "bones"). Rift bone is an **opaque,
off-white opal-A and protein composite**: silica laminae bonded by
protein, like a glass-sponge spicule but with a much higher protein and
pore fraction. Pores and interfaces scatter light, so it is opaque. That
is why canon bone is always pale and never clear glass.

**Floaters need a lifting gas at 1 g.** Bone Lantern, Carrion Choir and
Nestweaver Drifter ("short gas bursts") hold **hydrogen** in bladders.
Microbial hydrogenases make H₂ on Earth, and H₂ is the best biogenic
lifting gas: about 1.1 g of lift per litre in N₂/O₂ air, against about
0.5 g/L for methane. The Bone Lantern yields 0.15 kg of meat, so its
body is *at least* 150 g. That needs a bladder of at least ~140 L,
about 65 cm across, which is why these animals are mostly bladder with
tiny bodies. Never argue from low gravity.

The Suture Wisp is not a floater: it is a tall, grounded ribbon
hunter.

**Clear vs frosted.** Real biogenic opal is milky to translucent unless
very thin. Canon's hard-part words are frosted, ceramic, mirror, smoked
glass, translucent and bone. Only Knifeleaf is "clear smoky glass", and
only the Glasshorn's optics-grade horn is meant to be clear. **No
gem-clear, ice-blue crystal growths on animals.**

**What is NOT glass:**

- Soft tissue: muscle, fat, organs, blood, milk ("nutrient gel"), eggs,
  wax, tendon. It is ordinary carbon chemistry: canon animals yield meat,
  fat and tannable hide in kg, and toxins are GI, neuro and hemo
  classes.
- Wood, sap, resin, fibre. It all burns. Glassbark is "clean-burning"
  and is the charcoal feedstock, so silica stays at grass and bamboo
  levels *inside* the wood. Only the bark skin is frosted.
- Iron parts: see above.
- Membranes and sacs: protein and polysaccharide, thin, translucent but
  not glassy.
- Smelted metals: iron, copper, alloys. They are metals; silica belongs
  in the slag. Sunwire is a native metal.
- Human salvage (2057 crash): polymers, steel, aluminium, glass fibre.
  It looks human. **Colonist glass** (kiln-made bottles, tubes, sheets)
  is man-made and looks it; keep it visually distinct from biogenic
  silica.
- Remnant material: "stone-metal composites", "impossible seam
  tolerances", "austere and sacred". It is neither native nor
  biological. Voidfilament ("light-drinking") is the opposite of glass
  on purpose.

---

## 2. Biominerals the Rift uses (all real)

| Biomineral | Formula | Earth example | Rift use | Look |
|---|---|---|---|---|
| Opal-A (biogenic silica) | SiO₂·nH₂O | Diatoms, sponges, horsetails | Default skeleton, plates, spines, bark cuticle, leaf veins | Frosted satin; milky; clear coat; IOR ~1.45 |
| Magnetite | Fe₃O₄ | Chiton radula teeth, magnetotactic bacteria | Tooth caps, drill collars, cutting edges | Black-grey, metallic lustre, ~20% reflectance: render metallic 1 on a dark base (~0.2 linear) |
| Goethite | α-FeO(OH) | Limpet teeth: goethite nanofibres in chitin, ~4.9 GPa tensile, the strongest biological material measured | Rust-edged spines and blade edges | Rust-brown to yellow-brown; earthy dielectric (metallic 0) |
| Greigite / pyrite | Fe₃S₄ / FeS₂ | Scaly-foot snail (*Chrysomallon squamiferum*) armour at hydrothermal vents | Vent-dwelling armour scales | Brassy-gold (pyrite) to blue-black (greigite); metallic |
| Hydroxyapatite | Ca₅(PO₄)₃(OH) | Vertebrate bone and enamel | Minor: tooth cores, some legacy-species bone | Ivory; IOR ~1.63; dense, slightly waxy |
| Calcite / aragonite | CaCO₃ | Shells, nacre | Rare on the Rift (silica out-competes it); some aquatic shells | Nacre: iridescent thin-film |
| Guanine crystals | C₅H₅N₅O | Fish silvering, spider and chameleon iridophores | Structural colour: oil sheen, silver bellies; under an opal plate it makes the Gleam Larver's **mirror plates** | Thin-film iridescence (multilayer reflector) |
| Chitin + silica | (C₈H₁₃O₅N)ₙ + SiO₂ | Insect cuticle; opal-capped copepod mandible teeth | Arthropod-analog shells, mites, beetles | Dark; coat on the cue only |
| Calcium oxalate | CaC₂O₄·H₂O | Plant raphides (needle crystals) | Irritant needles in some flora | Tiny glints |

**Pigments and glow (real chemistry):**

- **Blood pigments.**
  - Iron porphyrin (haemoglobin-type) blood is red: wet red interiors.
  - Copper haemocyanin blood is colourless deoxygenated and **blue-teal
    when oxygenated** (real in molluscs and arthropods). It explains the
    canon teal sacs and wet sheen on aquatic species.
  - Vanadium (vanabins in sea squirts, not oxygen carriers) is a real
    route to yellow-green tints.
- **Melanins** (eumelanin black-brown, pheomelanin red-tan) give dull
  earth tones.
- **Carotenoid-like polyenes** give yellow to orange.
- **Bioluminescence** is luciferin + O₂ + luciferase → oxyluciferin* →
  light.
  - Real emission peaks: coelenterazine systems ~460–490 nm (cold blue);
    firefly ~560 nm (yellow-green); GFP-like fluorescent proteins
    re-emit at ~509 nm (green).
  - Cold blue (~470–490 nm) is canon for Bone Lantern and Carrion Choir;
    faint green (~509 nm) for Fogleech.
  - Bioluminescence is far dimmer than a daylit surface: a 2,800 lux
    Rift noon makes a pale rock about 250 cd/m² and more. The pipeline
    bakes glow at **~30 cd/m²**. That is a *design choice*, not a measured
    animal value: it vanishes at noon and reads clearly under Jovianlight
    and in caves (§6).
- **Structural colour** comes from guanine or opal multilayers and
  thin-film interference (`λ = 2 n d cos θ / m`). It shifts with view
  angle. Precious opal's play-of-colour comes from ordered silica
  spheres 150–300 nm across, a diffraction grating made of glass. Rare
  Rift tissues grow ordered opal and flash spectral colours.

---

## 3. The colonist material list → "Earth would call it…"

Canon descriptions are quoted from ENC §4.7 (Guidebook) unless noted.
Each row gives the item, what canon says, the real substance, how it is
worked, and how it renders (S-stop from §4).

### 3.1 Rock, ore and mineral (abiotic; same minerals as anywhere)

| Item(s) | Canon | Earth would call it | Worked by | Render |
|---|---|---|---|---|
| Stone Chunk, Cut Stone Block, Sharp Gravel, Stone Dust | "Rough stone for basic builds"; world rock is "black basalts" (VB §2) | **Basalt**: plagioclase + pyroxene + olivine, ~45–52% SiO₂, fine-grained, iron-rich | Masonry: split, dress, crush | Matte charcoal grey; S0; vesicles; iron-red weathering on IronBasalt |
| Darkglass Chunk, Blackglass Plate | "obsidian-like, but more conductive"; Blackglass = "dense black glass plate", substrate of the circuit board | **Tachylite**: basaltic volcanic glass. Darkglass is the grade crowded with **magnetite nanocrystals**; magnetite is a semiconductor (~10⁴ S/m), so a percolating network makes the glass weakly conductive, which rhyolitic obsidian is not. **Blackglass** is the dense, tabular, **magnetite-poor** grade, an insulator, which is why it can be a circuit substrate. One mineral family | Knapped (conchoidal fracture); Blackglass sawn and lapped flat | S3: black, rough 0.05–0.08, ripple (hackle) marks; thin edges brown-black, never clear |
| Razor Shard | "Edge-holding stone shards for blades, scrapers" (Razorstone) | **Chert**: microcrystalline quartz | Percussion and pressure flaking | S2: waxy lustre, grey-brown, conchoidal |
| Strike Chip | "glass-hard chip that throws sparks when struck; Earth would call it flint" | **Flint**: chert in nodules. The spark comes from steel or pyrite shaved off by the flint and burning, not from the flint itself | Knapping | S2: grey-black, waxy |
| Sparkstone Shard, Core | "Flint-like shard that throws sparks"; in Conductive Paste; Sawbench and Grinder build cost | **Marcasite** (FeS₂, orthorhombic): it forms nodules that break into shards, unlike pyrite's cubes. Brass-grey, metallic, semiconducting; struck with flint it throws hot sparks (the original strike-a-light). It is softer than chert (Mohs 6–6.5) and decays in damp air, so it is **not an abrasive**: in the Sawbench and Grinder the Core is the dense, conductive spark-and-ground element, not the cutting face. Its weathering feeds the acid brines (§1) | Cobbing; ground for paste | Metallic brass-grey, radiating fibrous fracture faces, tarnish brown-iridescent. **Not** an amber crystal |
| Frostspark Nodule, Crystal | "Cold-reactive crystal nodules used in sensors, batteries, and high-grade power parts"; "cut... used in sensors and tuning" | **Elbaite tourmaline**, a Li-Na-Al borosilicate. It is **pyroelectric**: a temperature change charges it ("cold-reactive"). It is **piezoelectric**, so it works as a sensor and a resonator ("tuning"). It carries ~1–2% Li₂O: a minor lithium source, not an ore, so "batteries" means the crystals serve in cell assemblies. It forms in **granitic pegmatites**, small felsic intrusions, which basaltic worlds do have (Iceland's rhyolites). Found as prisms in pegmatite pockets, weathered out as rounded nodules | Lapidary: cut and polished | S3: pale ice-blue to colourless (achroite / indicolite); striated trigonal prisms with a rounded-triangle section |
| Sunwire Vein, Ingot | "Copper-like conductor that grows as natural filaments" | **Native copper** in its wire / dendritic habit | Cold-hammer, anneal, smelt to ingot, draw | S0 metal: salmon copper; veins tarnish brown (cuprite), and green brochantite in sulfate water |
| Magnet Grain, Ingot | "Magnetic mineral grains used in coils, latches" | **Magnetite** Fe₃O₄ (lodestone) | Bloomery (canon "iron bloom"): magnetite + charcoal at ~1,150–1,250 °C; Fe₃O₄ + 4 CO → 3 Fe + 4 CO₂; fayalite slag (Fe₂SiO₄) | Grain: black, sub-metallic (metallic 0.55). Ingot: dark forged iron |
| Clear Grit | "Fine, clear mineral grit... backbone of glass" | **Opaline sinter sand**: biogenic and hot-spring silica grit (opal-A / opal-CT, n ≈ 1.45), the Rift's diatomite analog. On a basalt world this, not quartz, is the abundant clear silica | Sieve, wash | Pale translucent grains, sparkle |
| Silica Sand | Ceramic-insulator input | The **washed, sorted fine grade** of the same opaline sand | Sieve, wash, settle | White |
| Grit Sand | "Coarse sand for mortar and glass" | **Basaltic sand** | — | Dark grey grains |
| Flux Pebble | "lowers melt temperatures and helps stubborn materials flow"; in glass and forge | **Trona** (Na₂CO₃·NaHCO₃·2H₂O), a soda evaporite from alkaline basins (natron, Na₂CO₃·10H₂O, is its hydrous cousin). Soda fluxes both glass and metal (slag former) | Crushed | White-grey crusty pebble |
| Bitter Crystal | "sharp-tasting mineral crystal used for preservation, electrolytes"; Tanning Salts input | **Evaporite crust of alum** (KAl(SO₄)₂·12H₂O) **and epsomite** (MgSO₄·7H₂O, literally "bitter salt"). Alum is the real mineral tanning agent (**tawing**) | Scraped from brine crust | Colourless to white, octahedral (alum) and fibrous (epsomite), S2 sparkle |
| Sour Brine Jar | "Concentrated brine drawn from crust pools" | **Acid sulfate brine**, from pyrite oxidation | Drawn, decanted | Rust-tinged liquid |
| Vitrified Nodule | "A naturally glassed lump formed by heat events" | **Impact glass / fulgurite** | Remelted to glass stock | Frothy dark green-black glass, S3 |
| Tar Glob | "sticky dark glob that burns hot" (Tar Seep) | **Natural bitumen**: old buried organic carbon, so the biosphere is old | Heated, strained | Black, S3 wet gloss |
| Binding Clay, ceramics, bricks | "Sticky clay"; "Kiln-fired" | **Kaolinite** Al₂Si₂O₅(OH)₄ → metakaolin (~550 °C) → mullite + glass (>1,000 °C) | Kiln firing | Terracotta to stoneware |
| Lime Powder, Mortar | "Reactive powder used in masonry" | **Quicklime** CaO from calcined calcite (vent travertine); slaked Ca(OH)₂; mortar re-carbonates | Lime burning (~900 °C) | Chalk white, S0 |

### 3.2 Biological materials (Rift biochemistry; real chemistry)

| Item(s) | Canon | What it is | Worked by | Render |
|---|---|---|---|---|
| **Glassbark** Log / Plank / Bark / Sap | "frosted translucent bark; internal ribs shimmer; small glassy flakes shed when struck"; "springy, clean-burning"; palette milky white, pale cyan, grey wood core | Cellulose–lignin wood (**grey core**, burns clean, makes charcoal) under a **silica-rich bark**. The epidermis is phytolith-packed like horsetail (*Equisetum*), with opal light-pipe ribs | Felling, splitting, sawing; bark peeled for tinder and bindings | Wood S1 pale grey, tight grain. Bark S3 frosted milky-cyan with internal ribs |
| **Slagroot** | "fused root base; bark looks heat-crazed and dark; smells faintly mineral"; dark brown, black, rust orange; dense rootwood; hot-burning sap | Dense rootwood from thermal ground, **iron-oxide stained** (goethite from iron-rich water). Crazed bark = heat-checked cuticle | Sawing, carving | Wood S1 dark brown-black, rust-orange streaks; bark crazed black |
| **Velvetspine** | "soft-looking ridges; hidden stiff spines; grain pulls into long, tough ribbons"; deep brown, dusty mauve, pale ridges; **the tool-handle wood**; clear sap "for coatings" | Long-fibred, flexible wood (ash / hickory-like toughness). Spines are **opal needles** (nettle-hair precedent). *Invented, on real chemistry:* free silicic acid saturates at ~2 mM, far too dilute to make a film. Instead the clear sap carries silicon bound in **organic complexes** (silicon-catecholates are real), and these release silica as the sap cures. The result is a resin–silica hybrid varnish: the glaze on crafted gear | Splitting into ribbons, shaping | Wood S1 deep brown-mauve, long ribbon grain; varnished handles S2 |
| **Asterbark** | "Dark bark with star-speckled flecks that glint"; black-brown, silver sparkle, iron red undertones; MagneticRidges | Wood that takes up iron. The flecks are **specular haematite** (specularite, α-Fe₂O₃): flat silver mirror flakes, red-brown in powder | Woodworking; holds fasteners | Wood S1 black-brown, red undertone; silver specular flecks |
| Resin Nodule, saps, Pitch Jar | "hardened resin bead"; Pitch = "concentrated resin" | **Terpenoid resin**; pitch by dry distillation (the birch-tar technique, Neanderthal ~200 ka) | Tapping; distillation | Resin S3 amber–honey (n ~1.54); pitch black gloss |
| Wax Clump | "natural wax used for waterproofing" | **Wax esters** (long-chain acid + alcohol), secreted by nest builders | Melting, straining | Waxy cream, S1 |
| Raw Hide | "tough hide stripped from local fauna" | Collagen-analog dermis whose epidermis carries **opal platelets**. **No fur**: hides are "matte, pebble-grain with reflective seams" (Courser), "layered like tire tread with mineral flecks" (Dray), "rope-friendly hide ridges" (Tetherback) | Fleshing, scraping the platelet layer | Pebble-grain, S1, glinting seams |
| Leather Sheet | "Tanned hide sheet"; Tanning Salts = Bitter Crystal + Wood Ash + Sour Brine | **Mineral-tanned (tawed) leather**: aluminium and sulfate salts cross-link the collagen. Tawed leather is pale | Tawing, then oiling | Pale tan, matte S1, sparse platelet glints |
| Sinew Strand | "Fibrous tendon strands with high tensile strength" | Collagen-analog tendon | Dried, pounded, split | Translucent amber, S1 |
| Fiber Bundle, rope | from Spiral Reed, Threadmold, Fiber nodes | Cellulose bast fibre, silica-rich epidermis (nettle and ramie precedent) | **Retting**, scutching, twisting | Straw-tan satin, sparse glints, S1 |
| "Bone" (hooks, teeth, plates) | "bone white", "dirty bone teeth" | Opal-A + protein composite (§1) | Sawing, grinding | S2 satin, opaque, laminae |
| Charcoal, Wood Ash | "Clean-burning carbonized wood"; "ash for lye" | Pyrolysed carbon; ash = **potash** (K₂CO₃) + **silica-rich phytolith ash**, a real route to glass with Flux Pebble | Carbonising (Kiln) | Charcoal black, sub-metallic sheen |

### 3.3 Not native

- Colonist glass (Glass Shard / Dust / Sheet / Tempered / Tube / Bottle): kiln glass from Clear Grit + Flux Pebble (soda) ± lime. Slight green from iron impurity. S3 but **clearly man-made**: smooth, uniform, no laminae.
- Polymer, rubber, scrap metal: 2057 wreck salvage.
- Voidfilament: Remnant, "light-drinking" (real analog: a carbon-nanotube forest, ~99.9% absorptance). Near-black, almost no specular.

---

## 4. The silica gloss scale, and where it goes

**The cue rule** (VB §2, §8): "Every animal should be identifiable from
silhouette, gait, and **one signature material cue**." If every surface
shines, nothing reads. So:

- **Creatures:** the signature part gets its full stop (S2 or S3).
  Bodies stay matte, S0–S1, with "pebble-grain with reflective seams"
  (Courser) as the template: matte skin, glints only along seams and
  plate edges.
- **Crafted natural gear:** the material's own stop. Bark, bone, chert,
  darkglass and resin glint. Wood and hide are mostly matte with a
  varnish or tawed sheen. Metal and salvage stay S0.

| Stop | What | Clear coat (weight, rough) | Base roughness | Notes |
|---|---|---|---|---|
| **S0** | Smelted metal, salvage, polymer, cloth, basalt, most creature skin | none | per material | Stays as it is |
| **S1** | Wood, tawed leather, rope, sinew, fibre, wax, pebble-grain hide | 0–0.25, 0.3 | 0.5–0.8 | Micro-sparkle only |
| **S2** | Bone, ceramic plates, chert, varnished handles, mirror plates, raw bark | 0.4–0.8, 0.08–0.2 | 0.35–0.6 | Satin glaze, laminae glints |
| **S3** | Darkglass / Blackglass, Frostspark, Glassbark bark, resin, tar, glassy spines and vanes | 1.0, 0.02–0.08 | 0.05–0.2 | Thin-edge colour, conchoidal chips |

Specular stays physical: F0 = ((n−1)/(n+1))². That gives 0.034 for opal
(n 1.45), 0.040 for obsidian (1.50), 0.045 for quartz (1.54) and 0.058
for apatite (1.63). UE's default Specular 0.5 is F0 0.04, which is
correct for all of them. Never fake glassiness with metalness; glass is
a dielectric.

---

## 5. Crafting techniques (real names, for recipes, codex and item text)

**Stone and glass:**

- Knapping: hard- and soft-hammer **percussion**, then **pressure
  flaking**. Chert, flint and volcanic glass break by **conchoidal
  fracture**, so edges are sharper than surgical steel.
  - Canon names knapping for stone and flint (Strike Chip, Razor Shard).
  - Pressure-flaking Blackglass is our addition. It is real for
    obsidian, and tachylite knaps more poorly, which is why the T3
    Blackglass heads are sawn and lapped rather than flaked.
- **Heat treatment of chert:** slow-heat to ~250–350 °C to make it
  glassier and easier to flake.
- **Glassmaking:** silica + flux (potash from wood ash, or soda) +
  stabiliser (lime). Melt, gather, blow or cast, then **anneal** (slow
  cool through ~500 °C) or **temper** (air-quench for surface
  compression).

**Fibre and hide:**

- **Hafting:** socket or split haft, **pitch** adhesive (dry-distilled
  tar), **sinew lashing** that shrinks tight as it dries.
- **Cordage:** **retting** (microbial pectin breakdown), scutching,
  **reverse-wrap twining**.
- **Hide:** fleshing, then scraping off the opal-platelet epidermis,
  then **tawing**: the canon Tanning Salts (Bitter Crystal alum +
  Wood Ash + Sour Brine), where aluminium sulfate cross-links the
  collagen. Real alum-tawed leather is pale and soft. Brain or bark
  tanning are Earth alternatives the colonists could also know.
  **Rawhide** is untanned and dried hard (the Boiled Leather Vest is
  hardened hide).

**Fire and metal:**

- **Charcoal burning:** a clamp kiln, pyrolysis with little oxygen.
- **Bloomery smelting:** magnetite or haematite + charcoal at
  ~1,150–1,250 °C, CO reduction (Fe₃O₄ + 4 CO → 3 Fe + 4 CO₂). This
  yields a spongy **bloom** plus **fayalite slag** (Fe₂SiO₄; silica-rich
  ore makes more slag). Forge-weld the bloom to consolidate it.
- **Steel:** carburise, **quench** (austenite → martensite), then
  **temper** (~200–400 °C).
- **Lime burning:** CaCO₃ → CaO + CO₂ at ~900 °C. **Slake** it to
  Ca(OH)₂; mortar sets by **carbonation**.
- **Firing ceramics:** bisque at ~900 °C, then vitrification above
  ~1,100 °C.

**Rift-specific (invented, using real chemistry):**

- **Silica sol curing:** sap rich in Si(OH)₄ cures into a resin–silica
  hybrid. Used as a varnish that gives crafted gear its glassy coat. It
  is the same chemistry as sol-gel coatings (TEOS) on Earth.

---

## 6. Glow and night

- Exposure is bounded auto (EV −2 to 14; `qr_setup_sky.py`). The older
  "LOCKED, EV 13" note is stale. Daylight runs about EV 10–12;
  Jovianlight nights (~500× a full Moon, ~100 lux) about EV 4–6.
- Glow organs bake to `T_*_E.png`. Their UE intensity is
  `EmissiveStrength` in cd/m² (manifest `e_nits`, default 30).
- At 30 cd/m², glow is lost at noon, plainly visible under Jovianlight,
  and vivid in caves and on dark nights.
- Mineral **glints** at night are specular, not emissive. They come from
  coat plus sparkle normals catching Jovianlight.
- Exception: light-pipe veins and spine tips carry a little emissive.
  They pipe stored and ambient light, a gameplay exaggeration of the
  sponge-spicule effect.

---

## 7. Fauna tissue map: one signature cue each

Canon body plans are summarised (VB §6, XL:Visual_Fauna). **Bold** is
the signature cue, the only part that gets S2/S3 shine. The chemistry
column is ours.

| Species | Canon plan, palette | Signature cue → chemistry | Glow |
|---|---|---|---|
| Pebble Skitter | Palm-sized radial disc, **10 stilt legs**, ring-mouth underneath; stone grey, pale underflesh | **The pebble disc**: a frosted ceramic-opal dorsal shield that passes for a pebble at rest | — |
| Gleam Larver | Segmented burrowing tube, **mirror plates**, three bone-hooks; oil silver, pale bone, wet beige | **Mirror plates**: a thin opal plate over a guanine multilayer reflector, the fish-silvering mechanism | — |
| Shardback Grazer | **Low-slung** hexapod, overlapping **ceramic** back plates, tri-lobed scraping mouth; bone white, muted tan, dark joint tissue | **Ceramic plates**: opal-protein composite, opaque bone-white; reads as "moving armoured stones" | — |
| Silt Strider | Tripod: 3 spring limbs + stabilizer fins; buoyant belly sac; mud brown, teal sacs, pale underside | **Teal sac**: a buoyant *gas* sac whose thin walls are laced with haemocyanin (copper) blood, blue-teal when oxygenated | — |
| Pillarback Hauler | Tall slow quadruped of **stacked column vertebrae**; dorsal cavities hold mineral nodules; basalt black, dusty tan, faint mineral glints | **Column spine**: opal-cored vertebrae. The cavities hold silica nodules. Built ~6 m long, 4.2 m tall, a tall but lean frame: much of its height is hollow mineral column, so it yields less meat (95 kg) than the bulkier Dray | Base: none. Titan: amber cavities |
| Basin Treader | Wide disc on **8 piston legs**, underside cilia ring; slate grey, pale cilia, moss staining | **Piston legs**: telescoping ceramic-sheathed segments, "reads like machinery" | — |
| Nestweaver Drifter | Soft glider with **4 membrane fins**, short gas bursts, "a living kite"; soft grey, cream membrane, warm belly | **Membrane fins**: protein membrane with opal light-pipe veins; H₂ bladder | — |
| Milkbladder Herdling | Six-limbed crawler, **ventral milk sac**, blunt grazing face; tan, pale sac, reed-green staining | **Milk sac**: lipid-protein emulsion seen through a pale membrane | — |
| Bone Lantern | Floating **H₂ gas bladder**, dangling tendrils; pale ivory | **Cold blue light**: luciferin–luciferase, ~480 nm (coelenterazine-type) | Cold blue |
| Latchfin Mite | **Legless** fingernail puck (~1–1.5 cm), adhesive fins; dark brown | **Translucent fin rim**: thin opal-edged suction fins | — |
| Crackrunner | Rigid spine-wheel that curls into a hoop; black, rust edges | **Rust-edged rim**: goethite-capped spines (limpet-tooth chemistry) on black silicified cuticle | — |
| Ridge Courser | Long, **6 limbs** (2 spring fore, 2 drive hind, 2 outriggers); **flat sensor-plate head** with lateral slit nostrils; **stiff vane tail**; matte pebble-grain skin with reflective seams; dust tan, charcoal | **Pale faceplate**: opal sensor plate (an opal window over sensory tissue) | — |
| Vaultback Dray | Massive oval body, 4 stump legs + **2 rear brace-limbs**; **concave dorsal vault** with anchor ribs; tread-layered skin with mineral flecks; breath vents | **Vault + ribs**; skin carries magnetite flecks (iron-ground animal) | — |
| Tetherback Packgrazer | Massive oval body, **dorsal anchor ridges** (convex, where the Dray is concave); warm grey, tan | **Anchor ridges**: ceramic knuckles a load can be lashed to | — |
| Suture Wisp | Tall ribbon-bodied hunter; filament tail; black oil sheen, violet edge light | **Oil-sheen refraction**: thin-film structural colour (stacked silica or guanine layers). Violet edges are reflected, **not emitted** | — |
| Needle Maw | **Buried cone**, ring of needle **plates**, black slit mouth, wet red interior; idle it reads as rock | **Needle plates**: bone-opal, opaque beige | — |
| Drift Stalker | Low **sled** body, vent vanes, surfs gusts tracking heat; dust grey, smoked glass, warm vent glow | **Smoked-glass vanes**: opal with dispersed carbon. The warm vent glow is **red bioluminescence** (~620 nm, as in the railroad worm *Phrixothrix*) at the vents only. Body heat cannot make visible light; amber stays the Titan's | Red-orange, vents only |
| Vane Rippers | Knife-thin, dorsal steering vanes, **flat sensor-plate faces**; grey-black, pale faceplate, sand-scuffed vanes | **Vanes**: dark opal, sand-abraded matte with bright worn edges | — |
| Glassjaw Cluster | Dozens of small **hinged jaw pods** on **semi-transparent pink tendon cables**; ground-bound | **Glassy jaws**: translucent beige opal pods; pink collagen tendons | — |
| Silt Hounds | **Flat swimmers**, 4 retractable stabbing limbs, dorsal breathing slits; mud black, teal wet sheen | **Teal wet sheen**: haemocyanin under thin skin plus a mucus film | — |
| Trench Diggers | **Segmented cylinder, no walking legs**; rotating mineral-tooth collar; basalt black, dirty bone teeth, iron dust | **Tooth collar**: bone-opal teeth with magnetite caps (chiton radula) | — |
| Carrion Choir | Hovering **bladder flock**, layered subsonic tones; pale sickly beige, cold blue sacs | **Blue resonator sacs**: bioluminescent, Bone Lantern kin | Cold blue |
| Fogleech Swarm | Thumb-sized leech-like flyers in a drifting cloud; grey-black, faint green dots | **Green dots**: photophores with a GFP-like fluorescent protein (~509 nm) | Faint green |
| Ironstag Stalker | Tall four-legged hunter, **ferric blade antlers**, rigid chest plate that catches spark-static; iron red, black, silver sparks | **Ferric blades**: goethite–haematite with magnetite edges (iron-ground animal). Sparks are storm static, an effect rather than a material | — |
| Shellmaw Ambusher | **Broad low** shell hump; **trapdoor maw**; mud and mineral encrustation; mud brown, black shell, fleshy beige maw | **Encrusted black shell**: silicified cuticle crusted with mud and opal sinter | — |

**Legacy ANM_ species** (project-only, no bible entry): same rules.

- No mammal heads or hooves.
- One cue each.
- Iron cues only where the palette says iron: Ironmantle Beetle, Ironstag.
- Glasshorn Runner is the one animal with clear, lens-grade horn: the
  "optics resource".

**Elites** (VB §7) differ by "altered proportion, accent lighting, or
enhanced material features rather than a cheap colour swap". They take
the deep-band palette (wet obsidian, magnetic red, cold electric blue):

| Elite | Change |
|---|---|
| Pillarback Titan | Taller stacks, amber cavity glow |
| Courser Stormline | Longer vane tail, stiff outriggers, pale vane edges |
| Dray Bastion | Deeper vaults, heavier folds, broader stance |
| Wisp Prime | Denser ribbon, harder violet |
| Galepack | Larger vanes, pale edges |
| Sapper | Larger collars, reinforced head plates, iron red |

---

## 7b. Flora tissue map

Plants are carbon and cellulose. Silica sits in their skins, edges and
veins.

- **Lattice Bulb.** Hollow polygon bulbs; "frosted glass skin with dark
  internal ribs". The skin is a phytolith-packed epidermis; the ribs are
  lignified vascular bundles. It clicks in wind because hollow silica
  shells ring.
- **Knifeleaf Fan.** "edges silica-hardened like sharpened acrylic",
  clear smoky glass. Leaf margins carry continuous opal bands, the grass
  leaf-edge mechanism taken to the limit. This is the one canon *clear*
  silica, alongside the Glasshorn.
- **Rift leaves** (CLAUDE.md "prismatic cellulose, stained glass").
  - Leaf panes are cellulose cells walled with thin opal.
  - Veins are opal light-pipes that carry the dim sunlight (1/27 of
    Earth's) into the leaf's deeper chlorophyll-analog layers.
  - Each pane takes its colour from a different pigment and depth;
    lead-like lines are the veins. That gives the stained-glass look.
- **Meltpod Rind.** "ceramic rind with seam-lines" on warm rock: an
  opal-protein rind like Shardback plate, splitting along growth seams.
  The interiors are wet gel (carbohydrate).
- **Crystal Lichen.** "looks mineral until it sweats gel along edges".
  Plates are opal laid down from a silica gel front at the growing edge,
  which is the real biosilica pathway.
- **Ferric Bloom.** Petals with a dull red magnetic sheen that align
  with fields.
  - Petals are thin magnetite-goethite laminae on cellulose (iron
    country).
  - Fine magnetite and plant-oil dust is pyrophoric enough to need a
    **NonSparkTool**: real fine iron and organic dusts can ignite.
- **Ironbrine Cups.** Cups that collect rust-coloured brine, salt rims:
  Fe³⁺ sulfate brine with evaporite (alum / epsomite) crystals at the
  rim.
- **Spiral Reed.** Banded fibres with tips that glow faintly teal at
  night: silica-banded stems with luciferin-luciferase tips.

---

## 8. Pipeline hooks (how the art implements this)

- **Clear coat** = the silica cuticle.
  - Blender: Principled `Coat Weight` / `Coat Roughness`.
  - Bake: coat weight goes into **ORM alpha**, and the slot gets a
    `"coat": <roughness>` key in the manifest.
  - UE: `qr_apply_pbr_manifest.py` parents those slots to
    **M_QR_PBR_Coat** (MSM_ClearCoat; ClearCoat = ORM.A × CoatScale,
    ClearCoatRoughness = CoatRoughness).
- **Emissive** = glow organs and light-pipe tips.
  - Blender: Principled `Emission Color` / `Strength`.
  - Bake: `T_*_E.png` plus `"e_nits"`.
  - UE: `EmissiveTex × EmissiveStrength`.
- **Sparkle** = phytolith glints: a high-frequency Voronoi in normals and
  roughness at grain scale (0.1–0.5 mm).
- **Edge translucency:** opaque UE materials cannot transmit light.
  Thin edges are lightened and warmed in base colour (from baked
  curvature / AO), the way thin opal reads.
