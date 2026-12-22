"""
qr_append_animal_parts.py -- uses for what animals give (workshop part C,
2026-12-22, Audits/2026-12-22/26_workshop.md).

28 animal parts were in no recipe, study, trade or mission. Most of them now
stand in for something recipes already ask for (QRStandInRules.h: any hide for
raw hide, a Glasshorn for glass shards); the rest get five recipes for things
that exist and four new things. Per the project policy an item, its recipe, its
research entry and its numbers move together:

  DT_Items_Master.csv  a name and a use text for every part, for the four new
                       things and for the smoke, EMP and cryo arrows
  DT_ItemStats.csv     EQP_SHELL_VEST, WPN_SHELL_SHIELD, EQP_IRONSTAG_CUIRASS,
                       EQP_WISP_CLOAK (the parts have their rows)
  DT_Recipes.csv       wax from marrow; suture kits, broadheads, armour-piercing
                       and smoke arrows from parts; the four new things
  DT_TechNodes.csv     TN_FAUNA_MARROW  Field Notes: handle a big bone
                       TN_FAUNA_ARMS    fang, blade, tooth and sac
                       TN_FAUNA_SHELL   vest and shield
                       TN_FAUNA_TROPHY  cuirass and cloak

Nothing weighs more than what goes into it (test_progression.py).

Run from a shell (NOT inside UE -- writes the CSVs directly):
    cd D:\\QuietRiftEnigma\\Jim\\QuietRiftEnigma\\Tools\\EditorScripts
    python qr_append_animal_parts.py            # write what is missing
    python qr_append_animal_parts.py --check    # change nothing, verify

Idempotent. Every file is read at the moment it is written and only missing
rows are appended. Afterwards qr_update.run() imports the tables.
"""

import csv
import io
import os
import sys

try:
    HERE = os.path.dirname(os.path.abspath(__file__))
except NameError:   # exec(open(...).read()) inside UE has no __file__
    import unreal
    HERE = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()),
                        "Tools", "EditorScripts")
DATA = os.path.normpath(os.path.join(HERE, "..", "..", "Content", "QuietRift", "Data"))

RECIPES_CSV   = os.path.join(DATA, "DT_Recipes.csv")
TECHNODES_CSV = os.path.join(DATA, "DT_TechNodes.csv")
ITEMS_CSV     = os.path.join(DATA, "DT_Items_Master.csv")
STATS_CSV     = os.path.join(DATA, "DT_ItemStats.csv")

SECTION = "Animal parts (2026-12-22)"
BENCH = "Camp Workbench"
MARROW, ARMS, SHELL, TROPHY = "TN_FAUNA_MARROW", "TN_FAUNA_ARMS", "TN_FAUNA_SHELL", "TN_FAUNA_TROPHY"

# Id, name, whose carcass, what it is good for. The counts are QRStandInRules.h's.
PARTS = [
    ("MAT_BOAR_TUSK", "Boar Tusk", "Ashback Boar",
     "Dense, and pointed already. Carves into a bone knife or the grip of a dagger."),
    ("MAT_BONE_LARGE", "Large Bone", "Ridgeback Grazer, Basin Treader",
     "Full of marrow. Boil two at a Cookfire and skim off a clump of wax. It also counts as two ordinary bones."),
    ("MAT_BONE_HEAVY", "Heavy Bone", "Tetherback Packgrazer, Vaultback Dray",
     "A beam of a bone. Boil two at a Cookfire for wax, or cut dense bone for two knives from it."),
    ("MAT_PILLAR_BONE", "Pillar Bone", "Pillarback Hauler",
     "As thick as a post. It holds as much marrow as two large bones: boiled at a Cookfire that is a clump of wax."),
    ("MAT_BUOYANT_SAC", "Buoyant Sac", "Silt Strider, Bone Lantern",
     "A bladder full of light gas. Two of them and some lime dust turn ten arrows into smoke arrows, without a Chem Bench."),
    ("MAT_CERAMIC_PLATE", "Ceramic Plate", "Shardback Grazer",
     "Fired hard by the animal itself. Four on a hide make a Shell Vest. No forge needed."),
    ("MAT_SHELLMAW_PLATE", "Shellmaw Plate", "Shellmaw Ambusher",
     "A curved lid of shell. Two make a Shell Shield, and it fits a Shell Vest as well."),
    ("MAT_DIGGER_CARAPACE", "Digger Carapace", "Trench Diggers",
     "Domed and thick. Takes the place of a shell plate in a vest or a shield."),
    ("MAT_CHEST_PLATE_IRON", "Ironstag Chest Plate", "Ironstag Stalker",
     "Iron grown into bone, and it still holds a charge. The front of an Ironstag Cuirass."),
    ("MAT_IRONSTAG_HIDE", "Ironstag Hide", "Ironstag Stalker",
     "Too good for straps, so nothing takes it for a common hide. Two of them line an Ironstag Cuirass."),
    ("MAT_BOAR_HIDE", "Boar Hide", "Ashback Boar",
     "Stiff with bristles. Counts as one raw hide. A study at the Research Bench asks for one."),
    ("MAT_RUNNER_HIDE", "Runner Hide", "Glasshorn Runner", "Thin and light. Counts as one raw hide."),
    ("MAT_STALKER_HIDE", "Stalker Hide", "Hookjaw Stalker", "Scarred but sound. Counts as one raw hide."),
    ("MAT_COURSER_HIDE", "Courser Hide", "Ridge Courser", "Supple and strong. Counts as one raw hide."),
    ("MAT_GRAZER_HIDE", "Grazer Hide", "Ridgeback Grazer", "A broad hide. Counts as two raw hides."),
    ("MAT_DRAY_HIDE", "Dray Hide", "Thornhide Dray", "A broad hide, once the quills are out. Counts as two raw hides."),
    ("MAT_VAULT_HIDE", "Vault Hide", "Vaultback Dray",
     "Skin in layers, like the tread of a tire. Cuts into four rubber strips, or counts as two raw hides."),
    ("MAT_HAULER_HIDE_HEAVY", "Heavy Hauler Hide", "Pillarback Hauler", "The largest hide there is. Counts as three raw hides."),
    ("MAT_FERRIC_ANTLER", "Ferric Antler", "Ironstag Stalker",
     "Iron and magnetite, grown in rings. Counts as two magnet grains."),
    ("MAT_FILAMENT_CORD", "Filament Cord", "Suture Wisp",
     "Finer and stronger than sinew. Counts as two sinew strands, and it is the best thread for a suture kit."),
    ("MAT_GLASSHORN", "Glasshorn", "Glasshorn Runner",
     "Clear to the core. Lens grinders value it: it counts as two glass shards."),
    ("MAT_HOOKJAW_FANG", "Hookjaw Fang", "Hookjaw Stalker",
     "Hollow, curved and sharp: a needle for suture kits, as it grew."),
    ("MAT_LEECH_MEMBRANE", "Leech Membrane", "Fogleech Swarm",
     "It lets water through and little else. Takes the place of a filter membrane."),
    ("MAT_MINERAL_CRUST", "Mineral Crust", "Shellmaw Ambusher", "Hard crystals from a Shellmaw's back. As good as clear grit."),
    ("MAT_MINERAL_SHARD", "Mineral Shard", "Pillarback Hauler", "A Pillarback stores these in its back. As good as a flux pebble."),
    ("MAT_MINERAL_TOOTH", "Mineral Tooth", "Trench Diggers, Glassjaw Cluster",
     "It bites through rock. Six of them tip ten arrows that go through armour."),
    ("MAT_VANE_BLADE", "Vane Blade", "Vane Rippers",
     "Thin and sharp as a knife. Three make ten broadheads at a Camp Workbench, without a forge."),
    ("MAT_VANE_QUILL", "Vane Quill", "Ridge Courser", "Straight and stiff. On an arrow it does what a membrane fin does."),
    ("MAT_WISP_RIBBON", "Wisp Ribbon", "Suture Wisp",
     "An oily sheen, and no clear outline once it moves. Six of them, sewn to cloth, make a Wisp Cloak."),
]

# Id, name, category, tier, rarity, station, node, seconds, inputs, stats, use
GEAR = [
    ("EQP_SHELL_VEST", "Shell Vest", "Equipment / Armor", "1", "Uncommon", BENCH, SHELL, "150s",
     "MAT_CERAMIC_PLATE x4; MAT_RAW_HIDE x1; MAT_SINEW_STRAND x3",
     {"MassKg": "5.4", "VolumeL": "8.6", "GridW": "3", "GridH": "3", "Durability": "200", "Wear": "Chest", "Protect": "0.19",
      "RepairWith": "MAT_CERAMIC_PLATE", "RepairCount": "1", "RepairPct": "50"},
     "Plates of grown shell on a hide. Better than leather and made without metal, but it chips."),
    ("WPN_SHELL_SHIELD", "Shell Shield", "Weapon", "1", "Uncommon", BENCH, SHELL, "120s",
     "MAT_SHELLMAW_PLATE x2; MAT_RAW_HIDE x1; MAT_SINEW_STRAND x2",
     {"MassKg": "3.2", "VolumeL": "3.5", "GridW": "2", "GridH": "2", "Durability": "220", "TwoHanded": "0",
      "RepairWith": "MAT_SHELLMAW_PLATE", "RepairCount": "1", "RepairPct": "50"},
     "Raise it with the right mouse button. It stops more than half of a blow or a shot from the front: "
     "more than wood or scrap, less than a riot shield."),
    ("EQP_IRONSTAG_CUIRASS", "Ironstag Cuirass", "Equipment / Armor", "2", "Rare", "Anvil Forge", TROPHY, "240s",
     "MAT_CHEST_PLATE_IRON x1; MAT_IRONSTAG_HIDE x2; CMP_BUCKLE_SET x2; CMP_RIVET_SET x1",
     {"MassKg": "8.6", "VolumeL": "13.8", "GridW": "3", "GridH": "3", "Durability": "460", "Wear": "Chest", "Protect": "0.29",
      "RepairWith": "MAT_SCRAP_METAL", "RepairCount": "2", "RepairPct": "35"},
     "An Ironstag's own chest plate, lined with its hide. Heavy, and it outlasts every other vest."),
    ("EQP_WISP_CLOAK", "Wisp Cloak", "Equipment / Armor", "2", "Rare", BENCH, TROPHY, "150s",
     "MAT_WISP_RIBBON x6; CMP_CLOTH_BOLT x1; MAT_SINEW_STRAND x2",
     {"MassKg": "1.2", "VolumeL": "2.4", "GridW": "2", "GridH": "2", "Durability": "140", "Wear": "Chest", "Protect": "0.02",
      "RepairWith": "MAT_WISP_RIBBON", "RepairCount": "1", "RepairPct": "40"},
     "Worn instead of armour. Your outline breaks up: animals and raiders pick you out only at little more than half "
     "the distance. They hear you as before."),
]

ARROWS = [
    ("AMO_ARROW_SMOKE", "Smoke Arrow", "RC_AMO_ARROW_SMOKE", "Chem Bench", "TN_CHEMISTRY_T1", "1",
     "Bursts into a cloud nine metres wide that stands for about twenty seconds. Nobody sees through it, and whoever is "
     "after you loses you. They still hear you."),
    ("AMO_ARROW_EMP", "EMP Arrow", "RC_AMO_ARROW_EMP", "Machine Bench", "TN_ELECTRONICS_T1", "1",
     "Whatever runs on power within six metres goes dark for 15 seconds. It does little harm by itself. "
     "An Ironstag stands locked for a moment."),
    ("AMO_ARROW_CRYO", "Cryo Arrow", "RC_AMO_ARROW_CRYO", "Chem Bench", "TN_CRYO_T2", "2",
     "Whoever it hits is slow and cold for eight seconds; the heavier the animal, the less. It puts out a fire."),
]

FOUND = "Found/harvested in the world."
# ItemId, Item, Category, Tier, Rarity, How to Obtain, Where to Find / Source,
# Crafted At, Recipe Unlocked By, Notes / Primary Use, Source Section, Referenced In
ITEMS = [
    [p[0], p[1], "Material", "—", "—", FOUND, "Carcass: " + p[2], "", "—", p[3], SECTION, ""] for p in PARTS
] + [
    [g[0], g[1], g[2], g[3], g[4], "Crafted", "Crafted at: " + g[5], g[5], g[6], g[10], SECTION,
     "Recipe Output: RC_" + g[0]] for g in GEAR
] + [
    [a[0], a[1], "Ammo", a[5], "Uncommon", "Crafted", "Crafted at: " + a[3], a[3], a[4], a[6], SECTION,
     "Recipe Output: " + a[2]] for a in ARROWS
]

# DT_ItemStats.csv cells by column; the rest of the row stays empty.
STATS = {g[0]: dict(g[9], Stack="1", Source="set") for g in GEAR}

# RecipeId, Output, Inputs, Time, Building / Station Required, Unlocked By, Source Section
RECIPES = [
    ["RC_MAT_WAX_FROM_MARROW", "MAT_WAX_CLUMP x1", "MAT_BONE_LARGE x2", "60s", "Cookfire", MARROW, SECTION],
    ["RC_MED_SUTURE_KIT_FANG", "MED_SUTURE_KIT x2", "MAT_HOOKJAW_FANG x1; MAT_FILAMENT_CORD x2", "40s", BENCH, ARMS, SECTION],
    ["RC_AMO_ARROW_BROADHEAD_VANE", "AMO_ARROW_BROADHEAD x10",
     "MAT_BRANCH x2; MAT_MEMBRANE_FIN x4; MAT_VANE_BLADE x3; MAT_SCRAP_METAL x1", "45s", BENCH, ARMS, SECTION],
    ["RC_AMO_ARROW_PIERCING_TOOTH", "AMO_ARROW_ARMOR_PIERCING x10",
     "MAT_BRANCH x2; MAT_MEMBRANE_FIN x4; MAT_MINERAL_TOOTH x6", "60s", BENCH, ARMS, SECTION],
    ["RC_AMO_ARROW_SMOKE_SAC", "AMO_ARROW_SMOKE x10",
     "AMO_ARROW_STANDARD x10; MAT_BUOYANT_SAC x2; MAT_LIME_POWDER x1", "45s", BENCH, ARMS, SECTION],
] + [["RC_" + g[0], g[0] + " x1", g[8], g[7], g[5], g[6], SECTION] for g in GEAR]


def _made(node):
    return "+".join(r[0] for r in RECIPES if r[5] == node)


# ---, TechNodeId, DisplayName, Tier, Family, Prerequisites,
# RequiredReferenceComponentId, ResearchPointsRequired, UnlockedRecipeIds,
# Notes, RequiredDiscoveries
TECH = [
    [MARROW, MARROW, "Marrow Wax", "T0_Primitive", "Ecology", "", "", "0", _made(MARROW),
     "Field Notes: a big bone is full of fat. Boil two of them and skim off a clump of wax.", "MAT_BONE_LARGE"],
    [ARMS, ARMS, "Fang and Blade", "T1_Basic", "Ecology", "TN_ECOLOGY_FAUNA", "", "90", _made(ARMS),
     "A fang for a needle, a vane for a broadhead, a digger's tooth for a tip that goes through armour, "
     "a gas sac for a cloud of smoke. All of it at a Camp Workbench.", ""],
    [SHELL, SHELL, "Shell Work", "T1_Basic", "Ecology", "TN_ECOLOGY_FAUNA", "", "100", _made(SHELL),
     "A vest and a shield from plates that animals grow. No metal in either.", ""],
    [TROPHY, TROPHY, "Trophy Gear", "T2_Intermediate", "Ecology", SHELL + "+TN_TAILORING_T1", "", "220", _made(TROPHY),
     "What only one kind of animal gives: a cuirass from an Ironstag, a cloak from a Suture Wisp.", ""],
]


def _read(path):
    with open(path, "r", newline="", encoding="utf-8") as f:
        return f.read()


def _line(row, newline):
    buf = io.StringIO()
    csv.writer(buf, lineterminator=newline).writerow(row)
    return buf.getvalue()


def _append(path, rows, key_col, check):
    text = _read(path)
    parsed = list(csv.reader(io.StringIO(text)))
    width = len(parsed[0])
    have = {r[key_col] for r in parsed[1:] if len(r) > key_col}
    newline = "\r\n" if "\r\n" in text else "\n"
    missing = [r for r in rows if r[key_col] not in have]
    for r in missing:
        assert len(r) == width, "{}: row {} has {} cells, header has {}".format(
            os.path.basename(path), r[key_col], len(r), width)
    if missing and not check:
        with open(path, "a", newline="", encoding="utf-8") as f:
            if not text.endswith(("\n", "\r")):
                f.write(newline)
            f.write("".join(_line(r, newline) for r in missing))
    print("[parts] {}: {} {}, {} already present".format(
        os.path.basename(path), len(missing), "missing" if check else "added", len(rows) - len(missing)))
    return len(missing)


def _stats_rows():
    header = next(csv.reader(io.StringIO(_read(STATS_CSV))))
    out = []
    for item, cells in STATS.items():
        assert set(cells) <= set(header), "unknown stats column"
        out.append([item] + [cells.get(column, "") for column in header[1:]])
    return out


def verify():
    """Every id named here is real, every new thing has its other rows."""
    ok = True

    def bad(text):
        nonlocal ok
        ok = False
        print("[parts] ERR: " + text)

    table = [r for r in csv.reader(io.StringIO(_read(ITEMS_CSV))) if r]
    items = {r[0] for r in table}
    names = [r[1].strip().lower() for r in table]
    stats = {r[0]: r for r in csv.reader(io.StringIO(_read(STATS_CSV))) if r}
    recipes = {r[0]: r for r in csv.reader(io.StringIO(_read(RECIPES_CSV))) if r}
    nodes = {r[1]: r for r in csv.reader(io.StringIO(_read(TECHNODES_CSV))) if len(r) > 1}

    def kilos(cell):
        total = 0.0
        for token in cell.split(";"):
            item, count = token.strip().rsplit(" x", 1)
            if item not in stats:
                bad("{} has no stats row".format(item))
                return 0.0
            total += float(stats[item][1]) * int(count)
        return total

    for row in ITEMS:
        if row[0] not in stats or row[0] not in items:
            bad("{} has no stats or no item row".format(row[0]))
        if names.count(row[1].lower()) != 1:
            bad("two items are called {}".format(row[1]))
    for rid, out, inputs, _t, _s, unlock, _src in RECIPES:
        if rid not in recipes:
            bad("{} missing".format(rid))
        elif kilos(out) > kilos(inputs) + 1e-6:
            bad("{} weighs more than what goes in".format(rid))
        if unlock not in nodes or rid not in nodes[unlock][8].split("+"):
            bad("{} is not unlocked by {}".format(rid, unlock))
    for row in TECH:
        for need in filter(None, row[5].split("+")):
            if need not in nodes:
                bad("{} needs {}, which is no node".format(row[1], need))
    print("[parts] " + ("all rows agree" if ok else "rows DO NOT agree"))
    return ok


def run(check=False):
    left = _append(ITEMS_CSV, ITEMS, 0, check)
    left += _append(STATS_CSV, _stats_rows(), 0, check)
    left += _append(RECIPES_CSV, RECIPES, 0, check)
    left += _append(TECHNODES_CSV, TECH, 1, check)
    return verify() and not (check and left)


if __name__ == "__main__":
    sys.exit(0 if run(check="--check" in sys.argv[1:]) else 1)
