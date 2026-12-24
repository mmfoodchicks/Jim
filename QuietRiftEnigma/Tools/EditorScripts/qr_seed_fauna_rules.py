"""
Quiet Rift: Enigma — seed UQRFaunaSpawnRule data assets per biome.

AQRWorldGenSpawner.FaunaRulesPerBiome is a TMap<FName, UQRFaunaSpawnRule*>.
Without entries, the spawner falls through to a 5% sparse fallback that
puts ~26 wildlife in an 8 km world — the "empty world" you noticed.

This script creates one UQRFaunaSpawnRule asset per canonical biome
under /Game/QuietRift/Data/FaunaRules/ and pre-populates each with the
existing AQRWildlife_* C++ classes, weighted by depth band:

  Surface  → grazers + scavengers, hardly a predator
  Mid      → grazers + a stalker or two, ambushers at the pools
  Deep     → mixed pack predators + heavy grazers
  Remnant  → high-tier predators, dense

How the numbers work (AQRFaunaStreamer, QRFaunaCells.h):
  weight   a species' share of the HEADS in its biome, not of the groups, so
           a swarm of small animals eats a big share. Hunters are thinned
           again: a fifth of their weight by day, two fifths at night.
  DENSITY  heads per km2 against the default 14. An animal added to a biome
           comes on top of what lived there: add its weight AND raise the
           biome's density by the same proportion.
  depth    the bible's B_depth lower bound (0 = the rim, where games start,
           1 = the middle of the map). Nearer the rim the animal is missing.
Tools/Tests/test_fauna_rosters.py checks the bible biomes, the old animals'
density and the live animal cap.

After this runs, drop an AQRWorldGenSpawner into your level and the
companion qr_create_test_maps update wires the map → rule lookup for you.

Run from the UE Python console:
  exec(open(r'<Project>/Tools/EditorScripts/qr_seed_fauna_rules.py').read())
"""

import unreal


RULES_DIR = "/Game/QuietRift/Data/FaunaRules"

# Wildlife class path -> short name for SpeciesId. Verified against
# /Source/QuietRiftEnigma/Public/Wildlife/.
WILDLIFE = {
    "AshbackBoar":       "/Script/QuietRiftEnigma.QRWildlife_AshbackBoar",
    "BasinTreader":      "/Script/QuietRiftEnigma.QRWildlife_BasinTreader",
    "BoneLantern":       "/Script/QuietRiftEnigma.QRWildlife_BoneLantern",
    "Crackrunner":       "/Script/QuietRiftEnigma.QRWildlife_Crackrunner",
    "DriftStalker":      "/Script/QuietRiftEnigma.QRWildlife_DriftStalker",
    "FogleechSwarm":     "/Script/QuietRiftEnigma.QRWildlife_FogleechSwarm",
    "GlasshornRunner":   "/Script/QuietRiftEnigma.QRWildlife_GlasshornRunner",
    "GlassjawCluster":   "/Script/QuietRiftEnigma.QRWildlife_GlassjawCluster",
    "GleamLarver":       "/Script/QuietRiftEnigma.QRWildlife_GleamLarver",
    "HookjawStalker":    "/Script/QuietRiftEnigma.QRWildlife_HookjawStalker",
    "IronstagStalker":   "/Script/QuietRiftEnigma.QRWildlife_IronstagStalker",
    "LatchfinMite":      "/Script/QuietRiftEnigma.QRWildlife_LatchfinMite",
    "MilkbladderHerdling": "/Script/QuietRiftEnigma.QRWildlife_MilkbladderHerdling",
    "NeedleMaw":         "/Script/QuietRiftEnigma.QRWildlife_NeedleMaw",
    "NestweaverDrifter": "/Script/QuietRiftEnigma.QRWildlife_NestweaverDrifter",
    "PebbleSkitter":     "/Script/QuietRiftEnigma.QRWildlife_PebbleSkitter",
    "PillarbackHauler":  "/Script/QuietRiftEnigma.QRWildlife_PillarbackHauler",
    "RidgeCourser":      "/Script/QuietRiftEnigma.QRWildlife_RidgeCourser",
    "RidgebackGrazer":   "/Script/QuietRiftEnigma.QRWildlife_RidgebackGrazer",
    "ShardbackGrazer":   "/Script/QuietRiftEnigma.QRWildlife_ShardbackGrazer",
    "ShellmawAmbusher":  "/Script/QuietRiftEnigma.QRWildlife_ShellmawAmbusher",
    "SiltHounds":        "/Script/QuietRiftEnigma.QRWildlife_SiltHounds",
    "SiltStrider":       "/Script/QuietRiftEnigma.QRWildlife_SiltStrider",
    "SutureWisp":        "/Script/QuietRiftEnigma.QRWildlife_SutureWisp",
    "TetherbackPackgrazer": "/Script/QuietRiftEnigma.QRWildlife_TetherbackPackgrazer",
    "ThornhideDray":     "/Script/QuietRiftEnigma.QRWildlife_ThornhideDray",
    "TrenchDiggers":     "/Script/QuietRiftEnigma.QRWildlife_TrenchDiggers",
    "VaneRippers":       "/Script/QuietRiftEnigma.QRWildlife_VaneRippers",
    "VaultbackDray":     "/Script/QuietRiftEnigma.QRWildlife_VaultbackDray",
}


# Per-biome roster: (species_key, weight, min_group, max_group, predator[, depth]).
# Names match qr_seed_biome_profiles BIOMES dict; the BiomeTag is what
# AQRWorldGenSpawner.FaunaRulesPerBiome looks up. Where each of the twelve
# animals of 2026-12-22 lives and its depth are the bible's (BiomeTags,
# B_depth); weights are ours. Groups are the bible's, except: skitter swarms
# stop at 12 (bible 18), one Glassjaw is a chain of sixteen jaws, and the
# loners' ones, twos and threes are ours.
ROSTERS = {
    # ── Surface ───────────────────────────────────────────────
    "BasaltShelf":     [("ShardbackGrazer", 4.0, 2, 5, False),
                        ("RidgebackGrazer", 3.0, 2, 4, False),
                        ("AshbackBoar",     2.0, 1, 3, False),
                        ("FogleechSwarm",   1.0, 1, 1, False),
                        ("PebbleSkitter",   2.4, 6, 12, False),
                        ("TetherbackPackgrazer", 0.8, 1, 3, False, 0.20),
                        ("Crackrunner",     0.5, 1, 1, False, 0.10),
                        ("BoneLantern",     0.3, 1, 3, False)],
    "WindPlains":      [("RidgebackGrazer", 5.0, 3, 8, False),
                        ("GlasshornRunner", 4.0, 2, 6, False),
                        ("ShardbackGrazer", 2.0, 1, 3, False),
                        ("MilkbladderHerdling", 2.0, 4, 10, False, 0.05),
                        ("BasinTreader",    1.4, 2, 6, False, 0.20),
                        ("DriftStalker",    0.8, 1, 1, True, 0.25),
                        ("BoneLantern",     0.3, 1, 3, False)],
    "MeltlineEdges":   [("AshbackBoar",     3.0, 1, 3, False),
                        ("ShardbackGrazer", 2.0, 1, 2, False),
                        ("FogleechSwarm",   2.0, 1, 1, False),
                        ("HookjawStalker",  0.8, 1, 1, True),
                        ("MilkbladderHerdling", 1.8, 4, 10, False, 0.05),
                        ("GleamLarver",     0.7, 1, 3, False, 0.10),
                        ("Crackrunner",     0.3, 1, 1, False, 0.10),
                        ("BoneLantern",     0.3, 1, 3, False)],
    "CraterFloors":    [("AshbackBoar",     3.0, 1, 3, False),
                        ("SiltStrider",     2.0, 1, 2, False),
                        ("PebbleSkitter",   0.9, 6, 12, False),
                        ("TetherbackPackgrazer", 0.5, 1, 3, False, 0.20),
                        ("BoneLantern",     0.2, 1, 3, False)],

    # ── Mid ───────────────────────────────────────────────────
    "WetBasins":       [("ShellmawAmbusher", 2.5, 1, 2, True),
                        ("AshbackBoar",      2.0, 1, 2, False),
                        ("NestweaverDrifter",1.5, 1, 2, False),
                        ("SiltHounds",       4.0, 3, 7, True, 0.15),
                        ("GleamLarver",      0.6, 1, 3, False, 0.10),
                        ("LatchfinMite",     0.4, 1, 1, False),
                        ("Crackrunner",      0.3, 1, 1, False, 0.10),
                        ("BoneLantern",      0.3, 1, 3, False)],
    "ShallowFens":     [("SiltStrider",      3.0, 3, 6, False),
                        ("AshbackBoar",      1.5, 1, 2, False),
                        ("NestweaverDrifter",1.0, 1, 2, False),
                        ("FogleechSwarm",    1.0, 1, 1, False),
                        ("ShellmawAmbusher", 1.0, 1, 1, True),
                        ("SiltHounds",       4.0, 3, 7, True, 0.15),
                        ("GleamLarver",      0.5, 1, 3, False, 0.10),
                        ("LatchfinMite",     0.4, 1, 1, False),
                        ("BoneLantern",      0.3, 1, 3, False)],
    "ThermalCracks":   [("HookjawStalker",   2.0, 1, 1, True),
                        ("RidgeCourser",     2.5, 1, 2, False),
                        ("ThornhideDray",    1.7, 1, 1, False),
                        ("GlassjawCluster",  2.5, 3, 5, True, 0.20),
                        ("Crackrunner",      0.6, 1, 1, False, 0.10),
                        ("BoneLantern",      0.3, 1, 3, False)],
    # Low biomass: the exposure is the danger there. Stands in for the
    # bible's stone fields too, which worldgen does not have.
    "GlassDunes":      [("GlasshornRunner",  3.0, 2, 6, False),
                        ("RidgebackGrazer",  1.5, 2, 4, False),
                        ("RidgeCourser",     1.0, 1, 2, False),
                        ("PebbleSkitter",    1.0, 6, 12, False),
                        ("DriftStalker",     2.0, 1, 1, True, 0.25),
                        ("VaneRippers",      1.0, 1, 3, True),
                        ("BoneLantern",      0.3, 1, 3, False)],
    # Safe until it is not.
    "MossFields":      [("ShardbackGrazer",  3.0, 3, 7, False),
                        ("NestweaverDrifter",1.5, 1, 2, False),
                        ("AshbackBoar",      1.2, 1, 2, False),
                        ("NeedleMaw",        3.0, 1, 2, True, 0.05),
                        ("BoneLantern",      0.3, 1, 3, False)],
    "RidgeShadows":    [("IronstagStalker",  2.0, 1, 1, True),
                        ("PillarbackHauler", 1.5, 1, 1, False),
                        ("RidgeCourser",     2.5, 1, 2, False),
                        ("BoneLantern",      0.2, 1, 3, False)],
    "MagneticRidges":  [("VaultbackDray",    2.0, 1, 1, False),
                        ("PillarbackHauler", 2.0, 1, 1, False),
                        ("RidgeCourser",     1.5, 1, 2, False),
                        ("BoneLantern",      0.2, 1, 3, False)],

    # ── Deep ──────────────────────────────────────────────────
    "HighRims":        [("IronstagStalker",  2.5, 1, 2, True),
                        ("ThornhideDray",    2.0, 1, 1, False),
                        ("VaneRippers",      1.5, 1, 2, True),
                        ("PebbleSkitter",    1.2, 6, 12, False),
                        ("BoneLantern",      0.2, 1, 3, False)],
    "ColdBasins":      [("BasinTreader",     3.0, 2, 6, False, 0.20),
                        ("ThornhideDray",    1.5, 1, 1, False),
                        ("FogleechSwarm",    0.8, 1, 1, False),
                        ("NeedleMaw",        3.0, 1, 2, True, 0.05),
                        ("IronstagStalker",  0.8, 1, 1, True),
                        ("BoneLantern",      0.3, 1, 3, False)],
    # Low biomass again. Glassjaws for the abandoned camps of the canyons.
    "CanyonWebs":      [("NestweaverDrifter",2.5, 1, 2, False),
                        ("TrenchDiggers",    1.5, 2, 4, False),
                        ("SutureWisp",       2.0, 1, 2, True),
                        ("HookjawStalker",   1.0, 1, 1, True),
                        ("GlassjawCluster",  1.5, 3, 5, True, 0.20),
                        ("PebbleSkitter",    0.8, 6, 12, False),
                        ("BoneLantern",      0.3, 1, 3, False)],

    # ── Not in a worldgen band: for hand-made maps only ───────
    "TrenchSystems":   [("TrenchDiggers",    3.0, 2, 4, False),
                        ("ShellmawAmbusher", 2.0, 1, 2, True),
                        ("HookjawStalker",   1.5, 1, 1, True)],
    "ResonantCaverns": [("SutureWisp",       3.0, 1, 3, True),
                        ("FogleechSwarm",    2.0, 1, 1, False),
                        ("NestweaverDrifter",2.5, 1, 2, False)],
    "AshShelves":      [("ThornhideDray",    2.5, 1, 1, False),
                        ("AshbackBoar",      2.0, 1, 2, False),
                        ("VaneRippers",      1.0, 1, 1, True)],

    # ── Remnant ───────────────────────────────────────────────
    "HazardBelt":      [("SutureWisp",       3.0, 2, 4, True),
                        ("VaneRippers",      2.5, 1, 3, True),
                        ("IronstagStalker",  2.0, 1, 2, True)],
    "RiftEdge":        [("SutureWisp",       4.0, 2, 5, True),
                        ("VaneRippers",      3.0, 2, 4, True)],
}


# Heads per km2 against the default (1.0). In a biome that had animals before,
# this is its new weight total over its old one, so none of them got rarer.
DENSITY = {
    "BasaltShelf":    1.40,   # 14.0 / 10
    "WindPlains":     1.40,   # 15.5 / 11
    "MeltlineEdges":  1.40,   # 10.9 / 7.8
    "CraterFloors":   1.32,   # 6.6 / 5
    "WetBasins":      1.93,   # 11.6 / 6, more than half of it hunters
    "ShallowFens":    1.70,
    "ThermalCracks":  1.60,   # 9.6 / 6
    "GlassDunes":     0.90,
    "MossFields":     1.20,
    "RidgeShadows":   1.03,   # 6.2 / 6
    "MagneticRidges": 1.04,   # 5.7 / 5.5
    "HighRims":       1.23,   # 7.4 / 6
    "ColdBasins":     1.10,
    "CanyonWebs":     0.90,
}


def _ensure_dir(path):
    if not unreal.EditorAssetLibrary.does_directory_exist(path):
        unreal.EditorAssetLibrary.make_directory(path)


def _create_rule(biome_tag, roster):
    asset_name = "FR_{}".format(biome_tag)
    asset_path = "{}/{}".format(RULES_DIR, asset_name)

    # A rule that is there gets new values. Deleting it first fails while the
    # open map still holds it, and then Unreal asks "Overwrite the existing
    # object?" for every single one. All four fields are set below.
    rule = None
    if unreal.EditorAssetLibrary.does_asset_exist(asset_path):
        rule = unreal.load_asset(asset_path)
    if not isinstance(rule, unreal.QRFaunaSpawnRule):
        factory = unreal.DataAssetFactory()
        factory.set_editor_property('data_asset_class', unreal.QRFaunaSpawnRule)
        tools = unreal.AssetToolsHelpers.get_asset_tools()
        rule = tools.create_asset(asset_name, RULES_DIR, unreal.QRFaunaSpawnRule, factory)
    if not rule:
        print("[fauna] failed to create " + asset_path)
        return None

    rule.set_editor_property('biome_tag', unreal.Name(biome_tag))

    entries = []
    for species_key, weight, mn, mx, predator, *depth in roster:
        cls_path = WILDLIFE.get(species_key)
        if not cls_path:
            print("[fauna]   unknown species '{}' for {}".format(species_key, biome_tag))
            continue
        cls = unreal.load_class(None, cls_path)
        if not cls:
            print("[fauna]   class not loadable: {}".format(cls_path))
            continue
        entry = unreal.QRFaunaEntry()
        entry.set_editor_property('species_id', unreal.Name(species_key))
        # TSoftClassPtr UPROPERTY: Python wants the loaded Class directly,
        # not a SoftClassPath wrapper (raises "Cannot nativize SoftClassPath
        # as Class"). The TSoftClassPtr stores a soft ref internally.
        entry.set_editor_property('actor_class', cls)
        entry.set_editor_property('weight', float(weight))
        entry.set_editor_property('min_group_size', int(mn))
        entry.set_editor_property('max_group_size', int(mx))
        # UE Python strips the C++ "b" prefix on bool UPROPERTYs.
        entry.set_editor_property('is_predator', bool(predator))
        entry.set_editor_property('min_depth', float(depth[0]) if depth else 0.0)
        entries.append(entry)

    rule.set_editor_property('entries', entries)
    rule.set_editor_property('spawn_density_multiplier', float(DENSITY.get(biome_tag, 1.0)))
    rule.set_editor_property('max_predator_fraction', 0.25)

    unreal.EditorAssetLibrary.save_asset(asset_path)
    print("[fauna] wrote {} ({} entries)".format(asset_name, len(entries)))
    return rule


def run():
    _ensure_dir(RULES_DIR)
    print("[fauna] seeding {} fauna rules under {}".format(len(ROSTERS), RULES_DIR))
    created = 0
    for biome_tag, roster in ROSTERS.items():
        if _create_rule(biome_tag, roster):
            created += 1
    print("[fauna] done — {} / {} rule assets written".format(created, len(ROSTERS)))


if __name__ == "__main__":
    run()
