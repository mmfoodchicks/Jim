# Quiet Rift: Enigma — Patch 0.7.1 "Real Things"

*Every gun, blade, tool, round, ration, shirt, backpack and creature was
rebuilt. They are real size, made from real photo-scans, and lit like
real materials.*

---

## Headline changes

- **Everything you hold is the size it really is.** A pistol fills one
  hand. A .338 is long enough to need two. An axe has a real haft. Each
  item carries a grip point that sets the hold: long guns, handguns,
  polearms, hafted tools, shields and small items each sit in the hand
  their own way.
- **Photo-scanned gear.** Where a real object exists we use a 3D scan
  of it:
  - the service pistol and the bolt-action rifle;
  - the axes, hatchets, machete and pick;
  - the ammo cans;
  - the gas-mask respirators;
  - the pliers multi-tool;
  - the cleaner cans and bottles;
  - the ration can;
  - the tuber crate and the sweet-potato tubers in it;
  - the intel fragment (a snapped-off corner of a real circuit board);
  - the remnant module.
- **Everything else is modelled to spec.** Every other item is built
  from real dimensions. Its surfaces come from scanned materials:
  - gunmetal and anodised aluminium;
  - walnut, oak and pine;
  - leather, denim, jersey, fleece, linen, hessian and nylon webbing;
  - rubber, moulded plastic, rope, cardboard and rust.
- **The wildlife is alive.** All 37 creatures have new bodies:
  - **Skin:** smooth organic skin, darker on the back and paler on the
    belly, mottled, with wrinkles and pores.
  - **Skeletons:** spine, neck, jaw, a 3-bone tail and 3-bone legs.
  - **Gaits:** four-legged animals walk with a real lateral-sequence
    walk and trot when running. Six- and eight-legged animals ripple
    their legs in alternating groups. Floaters bob, and their tendrils
    trail behind. Swarms circle. Burrowers sway. Rollers roll.
  - **Deaths:** creatures collapse onto their side with their legs
    curling. They no longer just tip over.

---

## Weapons

- 7 firearms: service pistol, compact SMG, carbine, pump shotgun, DMR,
  bolt sniper, .338 long-range. Every one has a muzzle point, so shots
  and flashes come out of the barrel.
- **Crude arsenal:** dagger, bone knife, machete, stone axe, stone
  spear, wooden club and a knuckle duster.
- **Ranged:** shortbow, recurve bow, crossbow and sling.
- **Exotic-metal line:** axe, spear and sword in each of the seven
  metals. Blackglass, Ferric, Frostspark, Magnet, Remnant, Sparkstone and
  Sunwire each have their own finish.
- **Shields:** wooden, scrap, riot and plasma.
- **Tools:** hatchets and pickaxes in three tiers. Most are scans of
  real tools.
- **Ammo:** brass cartridges with real primers and shotgun shells.
  Calibres are pistol, subsonic pistol, SMG, rifle, DMR and sniper.
- **Attachments:**
  - Red dot, 4X, 8X and 16X scopes.
  - Suppressor, compensator, extended mag, vertical grip and stock pad.

## Items

- **Food:**
  - Raw meat is a marbled steak with a fat cap. Courser cuts keep the
    bone; Dray meat is lean and dark. Cooked meat has a seared crust.
  - Jerky strips, porridge and stew in a turned walnut bowl with a spoon,
    a grain sack, the mawcap mushroom, aroma pods, nullmint, and the field
    ration can.
- **Clothing:** tees, long-sleeves, button-ups, hoodies, bomber and
  denim jackets, cargo and jeans, shorts, underwear, hiking and
  tactical boots, running and tennis shoes. Each one is folded, in
  real fabric.
- **Vests, rigs and packs:**
  - Boiled-leather, composite and light-armour vests, and the recon
    plate carrier. Their MOLLE webbing follows the curve of the panel.
  - Patrol, scavenger and fibreweave chest rigs with magazine pouches,
    and a leather bandolier.
  - Seven backpacks, from the scrap backpack and field satchel to the
    expedition longhaul.
- **Field kit:**
  - Water filter, drag sled (a moulded sled with a towline), travois,
    pack-animal barding, sewing kit, wipes, tape, batteries, fuses.
  - Filter inserts, vials, the data core and the doctrine seal.

## Wildlife

- Real-size bodies built from each species' measurements. The skins
  are baked from a scanned leather relief, so up close the hide has
  wrinkles and pores.
- Heavy animals are built heavy. The Mire Ox has a deep barrel and
  thick legs.
- The **Crackrunner** is now a curled, armoured isopod. Its overlapping
  chitin plates have crystal spines on the rim and its legs are tucked
  inside the hoop. It used to look like a tyre.
- Floaters grew fleshy side lobes instead of flat card fins.
- Antlers, horns, tusks, dorsal crystal plates, mantle plates, maws
  with teeth, needle rings and shell domes are all modelled pieces.
  Each one rides its own bone.
- Every species also exports a static fallback mesh. A species without
  a skeletal class still shows the right animal.

## Under the hood

- The art pipeline is a set of headless Blender builders
  (`qr_build_photoreal_*.py`):
  - They download CC0 sources once and model everything else.
  - They bake one Base Colour / Normal / ORM texture set per mesh.
  - They record every mesh in a manifest that one UE script reads to
    import, build materials and assign slots.
- `regenerate_all_fbx.bat` now runs the item and creature builders too.
- All sources are CC0 (Poly Haven, ambientCG). They're listed in
  `ART_CREDITS.md`.

## Known issues

- Clothing is shown folded, the way it appears as a world pickup. Worn
  clothing on the body is unchanged.
- Some meshes skip tangent export because a few faces have more than
  four sides. UE computes tangents on import, and the shading is
  correct.
- Creatures are hide, not fur. Fur cards would be a later pass.

## Editor steps after pulling

In UE's Python console:

```
exec(open(r'D:\QuietRiftEnigma\Jim\QuietRiftEnigma\Tools\EditorScripts\qr_import_wildlife_rigged.py').read())
run(fresh=True)
```

```
exec(open(r'D:\QuietRiftEnigma\Jim\QuietRiftEnigma\Tools\EditorScripts\qr_apply_pbr_manifest.py').read())
run()
```
