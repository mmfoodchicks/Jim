"""
qr_import_datatables.py -- create UDataTable assets from every CSV in
Content/QuietRift/Data/, paired with the correct C++ row struct. No
editor dialogs, no struct-roulette: each table is created with its
known struct so the rows parse cleanly.

Why this exists: clicking "Reimport" in the editor on a CSV that has no
existing .uasset (the situation we're actually in) drops a "Choose Row
Type" dropdown listing every USTRUCT in the project. Picking wrong
corrupts the table. This script knows the right answer for each CSV.

Tables it knows about:
  DT_ArmoryAmmo        -> FQRArmoryAmmoRow
  DT_ArmoryWeapons     -> FQRArmoryWeaponRow
  DT_ArmoryAttachments -> FQRArmoryAttachmentRow
  DT_TechNodes         -> FQRTechNodeRow
  DT_ResearchGraph     -> FQRResearchGraphRow  (generated from DT_TechNodes
                                                + DT_Research)
  DT_Recipes           -> FQRRecipeTableRow    (generated from the design
                                                DT_Recipes.csv)
  DT_MissionTemplates  -> FQRMissionTemplateRow

The two generated tables land in Saved/QRDataTables/ along with
crafting_conversion_report.txt, which lists every name that didn't
resolve and every research node / recipe a fresh survival start can
never reach. Both counts must be 0.

Anything else in the Data folder is skipped (those CSVs are reference
docs / design appendices, not runtime tables -- they intentionally
don't have row structs).

Run from the UE Python console:
  exec(open(r'D:\\QuietRiftEnigma\\Jim\\QuietRiftEnigma\\Tools\\EditorScripts\\qr_import_datatables.py').read())
  run()                    # create missing, leave existing
  run(overwrite=True)      # delete + recreate every table

Offline (no editor) -- convert + validate only, nothing imported:
  python3 qr_import_datatables.py --check
"""

import csv
import io
import os
import re
import sys
import tempfile
from collections import OrderedDict

try:
    import unreal
except ImportError:
    # Offline check outside the editor:
    #   python3 qr_import_datatables.py --check
    unreal = None


DATA_PKG  = "/Game/QuietRift/Data"

# NOTE: when this file is run via `exec(open(...).read())` in the UE Python
# console, __file__ is NOT defined, so os.path.dirname(__file__) throws
# NameError. Derive the data folder from the project content dir instead --
# that always resolves regardless of how the script was launched. The
# __file__ branch only runs offline (no `unreal` module).
if unreal is not None:
    DATA_DISK = os.path.normpath(
        os.path.join(unreal.Paths.project_content_dir(), "QuietRift", "Data"))
    SOURCE_DISK = os.path.normpath(
        os.path.join(unreal.Paths.project_dir(), "Source"))
else:
    DATA_DISK = os.path.normpath(os.path.join(
        os.path.dirname(os.path.abspath(__file__)), "..", "..",
        "Content", "QuietRift", "Data"))
    SOURCE_DISK = os.path.normpath(os.path.join(
        os.path.dirname(os.path.abspath(__file__)), "..", "..", "Source"))


# (csv_basename, asset_name, row_struct_python_class_name, owning_module)
# Module is needed because UE 5.7's CSVImportSettings.import_row_struct
# wants the UScriptStruct object (load_object via /Script/<Module>.<F>Name),
# NOT the Python-exposed type (getattr(unreal, '<Name>')). The two look
# similar but the property's nativizer rejects the bare type with a
# "Cannot nativize ... as Object (allowed Class type: ScriptStruct)" error.
#
# DT_Research.csv (design format) and DT_Recipes.csv (design format) are
# both converted into struct-format CSVs under Saved/QRDataTables before import;
# see _build_crafting_tables below.
TABLES = [
    ("DT_ArmoryAmmo.csv",        "DT_ArmoryAmmo",        "QRArmoryAmmoRow",        "QRCombatThreat"),
    ("DT_ArmoryWeapons.csv",     "DT_ArmoryWeapons",     "QRArmoryWeaponRow",      "QRCombatThreat"),
    ("DT_ArmoryAttachments.csv", "DT_ArmoryAttachments", "QRArmoryAttachmentRow",  "QRCombatThreat"),
    ("DT_TechNodes.csv",         "DT_TechNodes",         "QRTechNodeRow",          "QRCombatThreat"),
    ("DT_Research.csv",          "DT_ResearchGraph",     "QRResearchGraphRow",     "QRCraftingResearch"),
    ("DT_Recipes.csv",           "DT_Recipes",           "QRRecipeTableRow",       "QRCraftingResearch"),
    ("DT_MissionTemplates.csv",  "DT_MissionTemplates",  "QRMissionTemplateRow",   "QuietRiftEnigma"),
]

# Must match FQRRecipeTableRow's Ingredient1..N slot count (QRRecipeDefinition.h).
RECIPE_INGREDIENT_SLOTS = 12


# ─────────────────────────────────────────────────────────────────────────
# Design-format conversion (pure python, no unreal API -- testable offline)
#
# DT_Recipes.csv is authored as
#   RecipeId,Output,Inputs,Time,Building / Station Required,Unlocked By,...
# with display names ("Fiber Bundle ×2; Cloth Patch ×2") and "60s" times.
# DT_Research.csv is the Field Manual research catalog ("Tools", tier 1,
# "Metalwork, Finishing" prerequisites, "Plate Panel ×2; ..." supply cost).
# DT_TechNodes.csv holds the TN_ nodes (ecology, remnant, crude arsenal).
#
# The converter merges TN_ and research rows into one research graph
# (DT_ResearchGraph, FQRResearchGraphRow), maps every recipe's
# "Unlocked By" to exactly one node id, every station name to a native
# Station.* gameplay tag, and every display name to an item id. Anything
# it cannot resolve is a line in the report -- never a silent drop.
# ─────────────────────────────────────────────────────────────────────────

_ID_TOKEN_RE  = re.compile(r'^[A-Z][A-Z0-9]{1,5}_[A-Z0-9_]+$')
_QTY_TOKEN_RE = re.compile(r'^(.*?)\s*[×xX]\s*(\d+)\s*$')
_NO_VALUE     = ('', '—', '–', '-', 'none')

TIER_ENUM = ["T0_Primitive", "T1_Basic", "T2_Intermediate", "T3_Advanced", "T4_Remnant"]
FAMILY_ENUM = ["Food", "Water", "Medicine", "Materials", "Metalwork",
               "Electronics", "Agriculture", "Ecology", "Military", "Remnant"]

# Station display name -> native gameplay tag (QRGameplayTags.h).
STATION_TAGS = {
    "camp workbench":    "Station.Workbench",
    "machine bench":     "Station.MachineBench",
    "anvil forge":       "Station.AnvilForge",
    "armory bench":      "Station.ArmoryBench",
    "chem bench":        "Station.ChemBench",
    "electronics bench": "Station.ElectronicsBench",
    "kiln furnace":      "Station.Kiln",
    "kiln oven":         "Station.KilnOven",
    "polymer vat":       "Station.PolymerVat",
    "remnant printer":   "Station.RemnantPrinter",
    "grinder":           "Station.Grinder",
    "sawbench":          "Station.Sawbench",
    "cookfire":          "Station.Cookfire",
    # Primitive tier (2026-12-11): crafted in the hands (B), no bench.
    "hand":              "Station.Hand",
    "by hand":           "Station.Hand",
}
# Named by DT_Research but without a build piece: skipped and logged. None
# today (the Polymer Vat and the Remnant Printer got theirs on 2026-12-22).
UNBUILT_STATIONS = set()
# Built at game start (the starter Camp Workbench) -- and the hands.
STARTER_STATIONS = {"Station.Workbench", "Station.Hand"}

# 2026-12-11 "everything should need researched": a recipe whose
# 'Unlocked By' is blank gets the node that owns its station (you research
# the Sawbench, you learn its planks). Camp Workbench rows are split by
# what they make. Every fallback is a report line, never silent.
STATION_DEFAULT_NODE = {
    "Station.Sawbench":         "RS_WOODWORK_T0",
    "Station.AnvilForge":       "RS_METALWORK_T0",
    "Station.Kiln":             "RS_CERAMICS_T0",
    "Station.KilnOven":         "RS_CERAMICS_T0",
    "Station.Grinder":          "RS_FINISHING_T0",
    "Station.ChemBench":        "RS_CHEMISTRY_T0",
    "Station.MachineBench":     "RS_MACHINING_T1",
    "Station.ElectronicsBench": "RS_ELECTRONICS_T1",
    "Station.ArmoryBench":      "RS_ARMORY_T0",
    "Station.Cookfire":         "RS_COOKING_T0",
    "Station.PolymerVat":       "RS_POLYMERS_T0",
    "Station.RemnantPrinter":   "RS_REMNANT_SYSTEMS_FAB_T4",
}
# Camp Workbench: (output id prefix or exact id, node). First match wins.
WORKBENCH_OUTPUT_NODE = [
    ("MAT_BINDING_ROPE",        "TN_PRIM_CORDAGE"),
    ("MAT_STONE_BLOCK",         "TN_PRIM_KNAPPING"),
    ("MAT_PITCH_JAR",           "TN_PRIM_FIRE"),
    ("MAT_CLOTH_PATCH",         "TN_TAILORING_T0"),
    ("MAT_ROPE_REEL",           "TN_TAILORING_T0"),
    ("MAT_LEATHER_SHEET",       "RS_TANNING_T0"),
    ("CMP_LEATHER_ROLL",        "RS_TANNING_T0"),
    ("MAT_SOUR_BRINE_JAR",      "RS_CHEMISTRY_T0"),
    ("MAT_MORTAR_PASTE",        "RS_CERAMICS_T0"),
    ("CON_FILTER_",             "TN_WATER_SAFETY"),
    ("EQP_WATER_FILTER",        "TN_WATER_SAFETY"),
    ("EQP_RESPIRATOR",          "TN_WATER_SAFETY"),
    ("EQP_SEWING_KIT",          "TN_TAILORING_T0"),
    ("EQP_FIELD_JACKET",        "TN_TAILORING_T1"),
    ("EQP_THERMAL_UNDERLAYER",  "TN_TAILORING_T1"),
    ("EQP_MULTI_TOOL",          "RS_TOOLS_T1"),
    ("CMP_",                    "TN_TAILORING_T0"),   # buckles, thread, cloth, liners
    ("CON_",                    "RS_FIELD_KIT_T0"),   # tapes, lubes, cleaners
    ("",                        "RS_FIELD_KIT_T0"),
]
# 'T0 Primitive' (the crude arsenal) is the hafting tier.
PRIMITIVE_NODE = "TN_PRIM_HAFTING"
# Stations a TN_ node unlocks (DT_TechNodes has no station column).
TN_STATION_UNLOCKS = {"TN_PRIM_FIRE": ["Station.Cookfire"]}
# DT_TechNodes uses "Energy", which EQRResearchFamily doesn't have.
TN_FAMILY_FIX = {"Energy": "Electronics"}
# Research-catalog name -> EQRResearchFamily.
RS_FAMILY = {
    "camp": "Metalwork", "tools": "Metalwork", "woodwork": "Metalwork",
    "metalwork": "Metalwork", "machining": "Metalwork",
    "finishing": "Metalwork", "field kit": "Metalwork",
    "cooking": "Food",
    "ceramics": "Materials", "chemistry": "Materials", "polymers": "Materials",
    "seals": "Materials", "tanning": "Materials",
    "electronics": "Electronics", "powergrid": "Electronics",
    "thermal": "Electronics", "optics": "Electronics",
    "armory": "Military", "accessories": "Military", "grip": "Military",
    "firearms": "Military", "muzzle": "Military", "magazines": "Military",
    "ammo": "Military", "ammo pistol": "Military", "ammo rifle": "Military",
    "armor": "Military", "wpn smg": "Military", "wpn carbine": "Military",
    "wpn dmr": "Military",
    "remnant systems fab": "Remnant",
}
# Display names used by DT_Recipes / DT_Research that differ from both
# DT_Items_Master and the armory tables' DisplayName.
NAME_ALIASES = {
    "rifle carbine":          "WPN_CARBINE",
    "field carbine":          "WPN_CARBINE",
    "marksman rifle":         "WPN_DMR",
    "dmr rounds":             "AMO_DMR",
    "marksman rounds":        "AMO_DMR",
    "subsonic pistol rounds": "AMO_SUBSONIC_PISTOL",
    "red dot":                "ATT_RED_DOT",
    "ext mag":                "ATT_EXT_MAG",
}

# What a fresh survival start can get without crafting, beyond the
# master table's non-"Crafted" rows. MUST mirror the C++ side:
#   STARTER_ITEMS  -> the starter depot (AQRGameMode colony seeding)
#   SALVAGE_EXTRA  -> bootstrap parts in crash loot by wreck type
# The validator uses these to prove every node and recipe is reachable.
STARTER_ITEMS = ["Survival Manual (Ripped Edition)", "Toolmaking Jig", "Fastener Set"]
SALVAGE_EXTRA = [
    # Engineering wrecks
    "Fastener Set", "Plate Panel", "Terminal Block",
    # MedBay / Galley wrecks
    "Sealant Tube", "Ceramic Tile", "Ceramic Crucible", "Charcoal Chunk",
    # Armory wrecks
    "Receiver Frame", "Barrel Blank", "Trigger Group",
]


# ── World sources (slice 6 diff review F6D-2) ──────────────────────────
# The reachability check used to trust DT_Items_Master's "How to Obtain"
# column, which promises sources the game never spawns (30 of 59 nodes were
# really unreachable). It now reads what the C++ hands out in the world:
_WORLD_SOURCE_PATTERNS = [
    r'MakeEntry\(TEXT\("([A-Z][A-Z0-9_]+)"\)',                 # crash loot
    r'HarvestYields\.Add\(\{\s*FName\("([A-Z][A-Z0-9_]+)"\)',  # flora
    r'\w*Drops\.Add\(\{\s*FName\("([A-Z][A-Z0-9_]+)"\)',        # wildlife (Death/DorsalMineral)
    r'\bY\(TEXT\("([A-Z][A-Z0-9_]+)"\)',                        # mineral nodes
]
# Ids handed out by code the patterns above don't match. Each must still
# appear as a literal somewhere in Source/, or the check reports drift.
EXTRA_WORLD_SOURCES = {
    "REF_SURVIVAL_MANUAL":        "QRGameMode.cpp starter research kit",
    "REF_TOOLMAKING_JIG":         "QRGameMode.cpp starter research kit",
    "CMP_FASTENER_SET":           "QRGameMode.cpp starter research kit",
    "FOD_LATTICE_TUBER":          "QRGameMode.cpp depot food + starter farm plots",
    "FOD_POTATO_EARTH":           "QRGameMode.cpp starter farm plots (QRFarmPlotActor.cpp PotatoId)",
    "FOD_POTATO_MUTATED":         "QRFarmPlotActor.cpp a contaminated potato bed",
    "REF_REMNANT_PRINTHEAD":      "QRRemnantSite.cpp study ladder",
    "REF_ENCRYPTED_CORE_CAPSULE": "QRRemnantSite.cpp study ladder",
    "LDR_PROOF_TOKEN":            "QRRemnantSite.cpp study ladder",
    "TEC_DATA_CORE":              "QRRemnantSite.cpp study ladder",
    "MAT_VOIDFILAMENT_STRAND":    "QRRemnantSite.cpp study ladder",
    "FOD_DRIFTER_EGG":            "tame drifters lay it (QRPenRules.h)",
    # In the spots and hearts of the Remnant sites (QRRemnantRules.h).
    "TEC_REMNANT_MODULE":         "heart of the Still Choir and the Coiled Chamber",
    "TEC_REMNANT_POWER_CORE":     "heart of the Cinderjaw Engine",
    "TEC_THERMAL_STABILIZER":     "Remnant sites, pit and cache",
    "TEC_LANGUAGE_FRAGMENT":      "Remnant sites, most at the Still Choir",
    "LDR_DOCTRINE_SEAL":          "Remnant sites, caches of the two named ones",
    # One of each in a locked wreck room of every world (QRWreckRules.h).
    "REF_LAUNCH_DRIVE":           "locked room in the Engineering Core",
    "REF_GUIDANCE_CORE":          "locked room in the Command Bridge",
    "REF_CRYO_CRADLE":            "locked room in the MedBay wreck",
}


def _scan_world_sources(source_dir, report):
    """Item ids the C++ actually spawns, or None if Source/ isn't there."""
    if not os.path.isdir(source_dir):
        report.append("VALIDATOR: Source/ not found at {} -- falling back to the "
                      "sheet's How to Obtain column (optimistic)".format(source_dir))
        return None
    found, literals = set(), set()
    for root, _dirs, files in os.walk(source_dir):
        for fn in files:
            if not fn.endswith(('.cpp', '.h')):   # loot tables live in *Rules.h
                continue
            with io.open(os.path.join(root, fn), encoding='utf-8', errors='ignore') as f:
                text = f.read()
            for pat in _WORLD_SOURCE_PATTERNS if fn.endswith('.cpp') else ():
                found.update(re.findall(pat, text))
            literals.update(re.findall(r'"([A-Z][A-Z0-9]*_[A-Z0-9_]+)"', text))
    for iid, why in EXTRA_WORLD_SOURCES.items():
        if iid in literals:
            found.add(iid)
        else:
            report.append("VALIDATOR: extra world source {} ({}) no longer appears "
                          "in Source/".format(iid, why))
    return found


def _parse_time_seconds(raw):
    raw = (raw or "").strip().lower()
    m = re.match(r'^(?:(\d+)m)?\s*(?:(\d+)s?)?$', raw)
    if not m or (m.group(1) is None and m.group(2) is None):
        return 5.0
    return float(m.group(1) or 0) * 60.0 + float(m.group(2) or 0)


def _parse_int(raw, default=0):
    m = re.search(r'\d+', raw or '')
    return int(m.group(0)) if m else default


def _read_csv(path):
    if not os.path.isfile(path):
        return []
    with io.open(path, newline='', encoding='utf-8-sig') as f:
        return list(csv.DictReader(f))


def _split(raw, seps):
    return [p.strip() for p in re.split(seps, raw or '') if p.strip()]


def _is_none(raw):
    return (raw or '').strip().lower() in _NO_VALUE


def _research_id(name, tier):
    return "RS_{}_T{}".format(re.sub(r'[^A-Z0-9]+', '_', name.upper()).strip('_'), tier)


def _fname_array(values):
    # TArray<FName> text import; quoted so dotted names (Station.X) parse.
    return "(" + ",".join('"{}"'.format(v) for v in values) + ")"


def _load_item_names(data_dir):
    """Display name -> item id from DT_Items_Master + the three armory
    tables + NAME_ALIASES. Also returns every known id, an id -> display
    name map, and the ids obtainable without crafting."""
    names, id_to_name, known, found = {}, {}, set(), set()
    for row in _read_csv(os.path.join(data_dir, "DT_Items_Master.csv")):
        rid = (row.get('ItemId') or '').strip()
        dn  = (row.get('Item') or '').strip()
        if not rid:
            continue
        # Armory rows are written "WPN_CARBINE — Rifle Carbine".
        if dn.startswith(rid) and ' — ' in dn:
            dn = dn.split(' — ', 1)[1].strip()
        known.add(rid)
        if dn:
            names.setdefault(dn.lower(), rid)
            id_to_name.setdefault(rid, dn)
        how = (row.get('How to Obtain') or '').strip().lower()
        if how and how not in ('crafted', 'processed / recipe-based', 'built'):
            found.add(rid)
    for fname, idcol in (("DT_ArmoryWeapons.csv", "WeaponId"),
                         ("DT_ArmoryAmmo.csv", "AmmoId"),
                         ("DT_ArmoryAttachments.csv", "AttachmentId")):
        for row in _read_csv(os.path.join(data_dir, fname)):
            rid = (row.get(idcol) or '').strip()
            dn  = (row.get('DisplayName') or '').strip()
            if not rid:
                continue
            known.add(rid)
            if dn:
                names.setdefault(dn.lower(), rid)
                id_to_name.setdefault(rid, dn)
    for alias, rid in NAME_ALIASES.items():
        names.setdefault(alias, rid)
    return names, id_to_name, known, found


def _make_resolver(names):
    def resolve(tok):
        tok = (tok or '').strip()
        m = _QTY_TOKEN_RE.match(tok)
        name, qty = ((m.group(1), int(m.group(2))) if m else (tok, 1))
        name = name.strip()
        if not name:
            return None, 0, name
        if _ID_TOKEN_RE.match(name):
            return name, qty, name
        return names.get(name.lower()), qty, name
    return resolve


def _build_research_graph(data_dir, resolve, known, report):
    """Merge DT_TechNodes (TN_) and DT_Research (RS_<NAME>_T<n>) rows."""
    nodes = OrderedDict()

    for row in _read_csv(os.path.join(data_dir, "DT_TechNodes.csv")):
        tid = (row.get('TechNodeId') or '').strip()
        if not tid.startswith('TN_'):
            continue
        if tid in nodes:
            report.append("GRAPH: duplicate tech node {} ignored".format(tid))
            continue
        tier = (row.get('Tier') or '').strip()
        if tier not in TIER_ENUM:
            report.append("GRAPH: {} unknown tier '{}' -> T1_Basic".format(tid, tier))
            tier = "T1_Basic"
        fam = (row.get('Family') or '').strip()
        fam = TN_FAMILY_FIX.get(fam, fam)
        if fam not in FAMILY_ENUM:
            report.append("GRAPH: {} unknown family '{}' -> Materials".format(tid, fam))
            fam = "Materials"
        nodes[tid] = {
            'id': tid,
            'name': (row.get('DisplayName') or '').strip().strip('"').strip() or tid,
            'tier': tier,
            'family': fam,
            'prereqs': _split(row.get('Prerequisites'), r'[+,;]'),
            'refs': _split(row.get('RequiredReferenceComponentId'), r'[+,;]'),
            'supply': [],
            'points': _parse_int(row.get('ResearchPointsRequired')),
            'recipes': [],
            'listed_recipes': [r for r in _split(row.get('UnlockedRecipeIds'), r'\+')
                               if r.startswith('RC_')],
            'stations': list(TN_STATION_UNLOCKS.get(tid, [])),
            'unlock_names': set(),
            'desc': (row.get('Notes') or '').strip(),
            'discover': _split(row.get('RequiredDiscoveries'), r'[+,;]'),
        }

    rs_by_name = {}
    raw_rs = []
    for row in _read_csv(os.path.join(data_dir, "DT_Research.csv")):
        name = (row.get('Research') or '').strip()
        if not name:
            continue
        tier = _parse_int(row.get('Tier'), -1)
        if tier < 0 or tier >= len(TIER_ENUM):
            report.append("GRAPH: research '{}' bad tier '{}'".format(name, row.get('Tier')))
            continue
        rid = _research_id(name, tier)
        if rid in nodes:
            report.append("GRAPH: duplicate research {} ignored".format(rid))
            continue
        nodes[rid] = None   # reserve the order slot
        rs_by_name.setdefault(name.lower(), []).append((tier, rid))
        raw_rs.append((rid, name, tier, row))
    for lst in rs_by_name.values():
        lst.sort()

    for rid, name, tier, row in raw_rs:
        prereqs = []
        for p in _split(row.get('Prerequisites'), r','):
            if _is_none(p):
                continue
            cands = rs_by_name.get(p.lower())
            if not cands:
                report.append("GRAPH: {} unknown prerequisite '{}'".format(rid, p))
                continue
            if p.lower() == name.lower():
                lower = [c for c in cands if c[0] < tier]
                if not lower:
                    report.append("GRAPH: {} lists itself as prerequisite with no lower tier".format(rid))
                    continue
                prereqs.append(lower[-1][1])
            else:
                prereqs.append(cands[0][1])

        refs = []
        for comp in _split(row.get('Required Components'), r';'):
            iid, _q, nm = resolve(comp)
            if iid:
                refs.append(iid)
            else:
                report.append("UNRESOLVED: {} required component '{}'".format(rid, nm))

        supply = []
        for tok in _split(row.get('Supply Cost'), r';'):
            iid, q, nm = resolve(tok)
            if iid:
                supply.append((iid, q))
            else:
                report.append("UNRESOLVED: {} supply item '{}'".format(rid, nm))

        stations, unlock_names = [], set()
        for seg in _split(row.get('Unlocks'), r'\|'):
            head, _, body = seg.partition(':')
            items = [i for i in _split(body, r',') if '…' not in i and not _is_none(i)]
            if head.strip().lower() == 'stations':
                for st in items:
                    tag = STATION_TAGS.get(st.lower())
                    if tag:
                        stations.append(tag)
                    elif st.lower() in UNBUILT_STATIONS:
                        report.append("GRAPH: {} station '{}' has no build piece yet -- skipped".format(rid, st))
                    else:
                        report.append("UNRESOLVED: {} station '{}'".format(rid, st))
            elif head.strip().lower() == 'recipes':
                unlock_names.update(i.lower() for i in items)

        fam = RS_FAMILY.get(name.lower())
        if not fam:
            report.append("GRAPH: {} has no family mapping -> Materials".format(rid))
            fam = "Materials"

        nodes[rid] = {
            'id': rid,
            'name': name if tier == 0 and len(rs_by_name[name.lower()]) == 1
                    else "{} T{}".format(name, tier),
            'tier': TIER_ENUM[tier],
            'family': fam,
            'prereqs': prereqs,
            'refs': refs,
            'supply': supply,
            'points': _parse_int(row.get('Research Effort')),
            'recipes': [],
            'listed_recipes': [],
            'stations': stations,
            'unlock_names': unlock_names,
            'desc': (row.get('Unlocks') or '').strip(),
            'discover': [],
        }

    for nid, n in nodes.items():
        for p in n['prereqs']:
            if p not in nodes:
                report.append("GRAPH: {} prerequisite {} is not a node".format(nid, p))
        for r in n['refs']:
            if r not in known:
                report.append("GRAPH: {} reference component {} is not an item".format(nid, r))
        for d in n['discover']:
            if d not in known:
                report.append("GRAPH: {} discovery {} is not an item".format(nid, d))
    return nodes, rs_by_name


def _map_one_unlock(tok, out_name, nodes, rs_by_name):
    """One 'Unlocked By' token -> (node id or None, note or None)."""
    if tok in nodes:
        return tok, None
    m = re.match(r'^TECH_([A-Z0-9_]+)_T(\d)$', tok)
    if m:
        key, tier = m.group(1).replace('_', ' ').lower(), int(m.group(2))
        exact = _research_id(key, tier)
        if exact in nodes:
            return exact, None
        cands = rs_by_name.get(key)
        if cands:
            best = min(cands, key=lambda c: abs(c[0] - tier))[1]
            return best, "'{}' has no exact research tier -> {}".format(tok, best)
        return None, None
    m = re.match(r'^(.*\S)\s+T(\d)$', tok)
    if m:
        key, tier = m.group(1), int(m.group(2))
        tn = "TN_{}_T{}".format(re.sub(r'[^A-Z0-9]+', '_', key.upper()), tier)
        if tn in nodes:
            return tn, None
        rs = _research_id(key, tier)
        if rs in nodes:
            return rs, None
        return None, None
    cands = rs_by_name.get(tok.lower())
    if not cands:
        return None, None
    if len(cands) == 1:
        return cands[0][1], None
    for _tier, cid in cands:
        if out_name in nodes[cid]['unlock_names']:
            return cid, None
    return cands[0][1], "'{}' tier ambiguous for '{}' -> lowest {}".format(tok, out_name, cands[0][1])


_FALLBACK_RIDS = set()


def _break_fallback_cycles(nodes, recipes, found, known, names, strict, report):
    """A fallback can close a loop: RS_CERAMICS_T0's supply cost wants
    Mortar Paste, whose fallback node was RS_CERAMICS_T0. Re-run the
    reachability check and demote each unreachable FALLBACK recipe that is
    blocked on its node: Camp Workbench rows to the start research
    (RS_CAMP_T0), others to their station's own gate (no extra node)."""
    for _pass in range(12):
        scratch = []
        validate_research_graph(nodes, recipes, found, known, names, scratch, strict=strict)
        blocked = set()
        for line in scratch:
            m = re.match(r'^UNREACHABLE recipe (\S+): (.*)$', line)
            if m and m.group(1) in _FALLBACK_RIDS and 'node ' in m.group(2):
                blocked.add(m.group(1))
        if not blocked:
            return
        for r in recipes:
            if r['id'] not in blocked:
                continue
            old = r['node']
            new = 'RS_CAMP_T0' if (r['station'] == 'Station.Workbench' and 'RS_CAMP_T0' in nodes) else ''
            if old == new:
                new = ''
            if old in nodes and r['id'] in nodes[old]['recipes']:
                nodes[old]['recipes'].remove(r['id'])
            r['node'] = new
            r['tier'] = nodes[new]['tier'] if new else 'T0_Primitive'
            if new:
                nodes[new]['recipes'].append(r['id'])
            _FALLBACK_RIDS.discard(r['id'])
            report.append("CYCLE: {} fallback {} would lock itself out -> {}".format(
                r['id'], old, new or 'station gate only'))


def _fallback_node(rid, out_id, station, nodes, report):
    """A node for a recipe the table left unassigned (see STATION_DEFAULT_NODE)."""
    nid = ''
    if station == "Station.Workbench":
        for prefix, cand in WORKBENCH_OUTPUT_NODE:
            if out_id.startswith(prefix):
                nid = cand
                break
    else:
        nid = STATION_DEFAULT_NODE.get(station, '')
    if nid and nid in nodes:
        report.append("FALLBACK: {} ({} at {}) had no 'Unlocked By' -> {}".format(
            rid, out_id, station or 'no station', nid))
        _FALLBACK_RIDS.add(rid)
        return nid
    report.append("UNGATED: {} ({} at {}) has no research node".format(rid, out_id, station or 'no station'))
    return ''


def _map_unlocked_by(rid, ub, out_name, nodes, rs_by_name, tn_listed, report,
                     out_id='', station=''):
    ub = (ub or '').strip()
    if _is_none(ub) or ub.lower() == 't0 primitive':
        tn = tn_listed.get(rid)
        if tn:
            report.append("{}: no 'Unlocked By' but listed under {} -> {}".format(rid, tn, tn))
            return tn
        if ub.lower() == 't0 primitive' and PRIMITIVE_NODE in nodes:
            return PRIMITIVE_NODE
        return _fallback_node(rid, out_id, station, nodes, report)
    parts = _split(ub, r',')
    for p in parts:
        nid, note = _map_one_unlock(p, out_name, nodes, rs_by_name)
        if nid:
            if note:
                report.append("{}: {}".format(rid, note))
            if len(parts) > 1:
                report.append("{}: '{}' needs several nodes; gated on {} only".format(rid, ub, nid))
            return nid
    report.append("UNRESOLVED: {} 'Unlocked By' '{}'".format(rid, ub))
    return _fallback_node(rid, out_id, station, nodes, report)


def _build_recipes(data_dir, resolve, id_to_name, nodes, rs_by_name, report):
    tn_listed = {}
    for nid, n in nodes.items():
        for rc in n['listed_recipes']:
            tn_listed.setdefault(rc, nid)

    recipes = []
    seen = set()
    for row in _read_csv(os.path.join(data_dir, "DT_Recipes.csv")):
        rid = (row.get('RecipeId') or '').strip()
        if not rid:
            continue
        if rid in seen:
            report.append("DUPLICATE: recipe {} repeated -- first row kept".format(rid))
            continue
        seen.add(rid)

        out_id, out_qty, out_nm = resolve(row.get('Output'))
        if not out_id:
            report.append("UNRESOLVED: {} output '{}' -- recipe dropped".format(rid, out_nm))
            continue

        ings = []
        for tok in _split(row.get('Inputs'), r';'):
            iid, iqty, nm = resolve(tok)
            if iid:
                ings.append((iid, iqty))
            else:
                report.append("UNRESOLVED: {} input '{}' -- ingredient dropped".format(rid, nm))
        if len(ings) > RECIPE_INGREDIENT_SLOTS:
            report.append("OVERFLOW: {} has {} inputs, only {} fit".format(
                rid, len(ings), RECIPE_INGREDIENT_SLOTS))
            ings = ings[:RECIPE_INGREDIENT_SLOTS]

        st_raw = (row.get('Building / Station Required') or '').strip()
        station = ''
        if st_raw and not _is_none(st_raw):
            station = STATION_TAGS.get(st_raw.lower(), '')
            if not station:
                report.append("UNRESOLVED: {} station '{}'".format(rid, st_raw))

        node = _map_unlocked_by(rid, row.get('Unlocked By'), out_nm.lower(),
                                nodes, rs_by_name, tn_listed, report,
                                out_id=out_id, station=station)
        if node:
            nodes[node]['recipes'].append(rid)

        recipes.append({
            'id': rid,
            'display': id_to_name.get(out_id) or out_nm,
            'station': station,
            'node': node,
            'tier': nodes[node]['tier'] if node else 'T0_Primitive',
            'ings': ings,
            'out': (out_id, out_qty),
            'time': _parse_time_seconds(row.get('Time')),
        })

    for nid, n in nodes.items():
        for rc in n['listed_recipes']:
            if rc not in seen:
                report.append("GRAPH: {} lists recipe {} which DT_Recipes doesn't have".format(nid, rc))
    return recipes


def validate_research_graph(nodes, recipes, found, known, names, report,
                            strict=False):
    """Fixpoint reachability from a fresh survival start: which research
    nodes and recipes can never be completed. Points are assumed earnable
    (passive + bench); items, reference parts and stations are not.

    strict=True (found = the ids Source/ really spawns): an ingredient
    with no item row, no world source and no recipe is a PHANTOM, not an
    obtainable seeder-only drop."""
    def ids_of(display_names):
        out = set()
        for dn in display_names:
            rid = names.get(dn.lower())
            if rid:
                out.add(rid)
            else:
                report.append("VALIDATOR: starter/salvage name '{}' is not an item".format(dn))
        return out

    # Ids referenced by recipes that are neither in a table nor crafted
    # are seeder-only drops (crude arsenal, flora yields) -- obtainable.
    outputs = {r['out'][0] for r in recipes}
    external = {}
    for r in recipes:
        for iid, _q in r['ings']:
            if iid not in known and iid not in outputs:
                external.setdefault(iid, []).append(r['id'])
    if strict:
        for iid in sorted(external):
            if iid not in found:
                users = external[iid]
                report.append("PHANTOM: {} (used by {}{}) has no item row, world "
                              "source or recipe".format(
                                  iid, ", ".join(users[:3]),
                                  " +{}".format(len(users) - 3) if len(users) > 3 else ""))
        external = {}

    have = set(found) | set(external) | ids_of(STARTER_ITEMS) | ids_of(SALVAGE_EXTRA)
    stations = set(STARTER_STATIONS)
    unlocked = {'RS_CAMP_T0'} if 'RS_CAMP_T0' in nodes else set()
    for nid in unlocked:
        stations.update(nodes[nid]['stations'])
    done = set()

    changed = True
    while changed:
        changed = False
        for nid, n in nodes.items():
            if nid in unlocked:
                continue
            if (all(p in unlocked for p in n['prereqs'])
                    and all(r in have for r in n['refs'])
                    and all(d in have for d in n.get('discover', []))
                    and all(i in have for i, _q in n['supply'])):
                unlocked.add(nid)
                stations.update(n['stations'])
                changed = True
        for r in recipes:
            if r['id'] in done:
                continue
            if ((not r['node'] or r['node'] in unlocked)
                    and (not r['station'] or r['station'] in stations)
                    and all(i in have for i, _q in r['ings'])):
                done.add(r['id'])
                have.add(r['out'][0])
                changed = True

    bad_nodes, bad_recipes = [], []
    for nid, n in nodes.items():
        if nid in unlocked:
            continue
        why = (["prereq " + p for p in n['prereqs'] if p not in unlocked] +
               ["ref " + x for x in n['refs'] if x not in have] +
               ["discover " + d for d in n.get('discover', []) if d not in have] +
               ["supply " + i for i, _q in n['supply'] if i not in have])
        bad_nodes.append("UNREACHABLE node {}: {}".format(nid, ", ".join(why)))
    for r in recipes:
        if r['id'] in done:
            continue
        why = []
        if r['node'] and r['node'] not in unlocked:
            why.append("node " + r['node'])
        if r['station'] and r['station'] not in stations:
            why.append("station " + r['station'])
        why += ["input " + i for i, _q in r['ings'] if i not in have]
        bad_recipes.append("UNREACHABLE recipe {}: {}".format(r['id'], ", ".join(why)))
    report.extend(bad_nodes)
    report.extend(bad_recipes)
    return len(bad_nodes), len(bad_recipes)


def _write_research_graph_csv(nodes, out_path):
    header = ['---', 'DisplayName', 'Description', 'Tier', 'Family',
              'Prerequisites', 'RequiredReferenceIds', 'SupplyCost',
              'ResearchPoints', 'UnlockedRecipeIds', 'UnlockedStationIds',
              'RequiredDiscoveries']
    with io.open(out_path, 'w', newline='', encoding='utf-8') as f:
        w = csv.writer(f)
        w.writerow(header)
        for nid, n in nodes.items():
            w.writerow([
                nid, n['name'], n['desc'], n['tier'], n['family'],
                _fname_array(n['prereqs']),
                _fname_array(n['refs']),
                "+".join("{}:{}".format(i, q) for i, q in n['supply']),
                n['points'],
                _fname_array(n['recipes']),
                _fname_array(n['stations']),
                _fname_array(n.get('discover', [])),
            ])


def _write_recipes_csv(recipes, out_path):
    header = ['---', 'DisplayName', 'RequiredStation', 'RequiredTier',
              'RequiredTechNodeId', 'RequiredReferenceComponentId']
    for i in range(RECIPE_INGREDIENT_SLOTS):
        header += ['Ingredient{}'.format(i + 1), 'Ingredient{}Qty'.format(i + 1),
                   'Ingredient{}Reusable'.format(i + 1)]
    header += ['OutputItemId', 'OutputQty', 'Output2ItemId', 'Output2Qty',
               'Output2YieldChance', 'CraftTimeSeconds', 'bNPCOnly']
    with io.open(out_path, 'w', newline='', encoding='utf-8') as f:
        w = csv.DictWriter(f, fieldnames=header)
        w.writeheader()
        for r in recipes:
            rec = {
                '---':                          r['id'],
                'DisplayName':                  r['display'],
                'RequiredStation':              ('(TagName="{}")'.format(r['station'])
                                                 if r['station'] else ''),
                'RequiredTier':                 r['tier'],
                'RequiredTechNodeId':           r['node'],
                'RequiredReferenceComponentId': '',
                'OutputItemId':                 r['out'][0],
                'OutputQty':                    r['out'][1],
                'Output2ItemId':                '',
                'Output2Qty':                   0,
                'Output2YieldChance':           0.0,
                'CraftTimeSeconds':             r['time'],
                'bNPCOnly':                     'False',
            }
            for i in range(RECIPE_INGREDIENT_SLOTS):
                iid, iqty = (r['ings'][i] if i < len(r['ings']) else ('', 0))
                rec['Ingredient{}'.format(i + 1)]         = iid
                rec['Ingredient{}Qty'.format(i + 1)]      = iqty
                # Reference components and tools are kept, not consumed.
                rec['Ingredient{}Reusable'.format(i + 1)] = (
                    'True' if iid.startswith(('REF_', 'TOL_')) else 'False')
            w.writerow(rec)


def _build_crafting_tables(data_dir, out_dir):
    """Convert DT_Research + DT_TechNodes + DT_Recipes into
    out_dir/DT_ResearchGraph_struct.csv and out_dir/DT_Recipes_struct.csv.
    Returns (paths dict, report lines, (unreachable nodes, recipes))."""
    report = []
    names, id_to_name, known, found = _load_item_names(data_dir)
    resolve = _make_resolver(names)
    nodes, rs_by_name = _build_research_graph(data_dir, resolve, known, report)
    _FALLBACK_RIDS.clear()
    recipes = _build_recipes(data_dir, resolve, id_to_name, nodes, rs_by_name, report)
    world = _scan_world_sources(SOURCE_DISK, report)
    _break_fallback_cycles(nodes, recipes, found if world is None else world,
                           known, names, world is not None, report)
    counts = validate_research_graph(nodes, recipes,
                                     found if world is None else world,
                                     known, names, report,
                                     strict=world is not None)

    os.makedirs(out_dir, exist_ok=True)
    paths = {
        "DT_Research.csv": os.path.join(out_dir, "DT_ResearchGraph_struct.csv"),
        "DT_Recipes.csv":  os.path.join(out_dir, "DT_Recipes_struct.csv"),
    }
    _write_research_graph_csv(nodes, paths["DT_Research.csv"])
    _write_recipes_csv(recipes, paths["DT_Recipes.csv"])
    with io.open(os.path.join(out_dir, "crafting_conversion_report.txt"), 'w',
                 encoding='utf-8') as f:
        f.write("\n".join(report))
    print("[dt-import] research graph: {} nodes; recipes: {}; report lines: {}".format(
        len(nodes), len(recipes), len(report)))
    print("[dt-import] unreachable from a fresh start: {} nodes, {} recipes".format(*counts))
    loud = [l for l in report if l.startswith(("UNRESOLVED", "UNREACHABLE", "OVERFLOW", "VALIDATOR", "PHANTOM", "UNGATED"))]
    for line in loud[:15]:
        print("[dt-import]   " + line)
    if len(loud) > 15:
        print("[dt-import]   ... ({} more in crafting_conversion_report.txt)".format(len(loud) - 15))
    return paths, report, counts


def check(out_dir=None):
    """Offline/dry run: convert + validate without touching assets."""
    out_dir = out_dir or tempfile.mkdtemp(prefix="qr_dt_")
    paths, report, counts = _build_crafting_tables(DATA_DISK, out_dir)
    print("[dt-import] wrote {}".format(out_dir))
    return report, counts


_converted = {}


def generated_dir():
    """Where the converted CSVs go: <Project>/Saved/QRDataTables. It used to
    be Content/QuietRift/Data/_generated, which showed up in git status
    after every import."""
    if unreal is not None:
        saved = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir())
    else:
        saved = os.path.join(DATA_DISK, "..", "..", "..", "Saved")
    return os.path.normpath(os.path.join(saved, "QRDataTables"))


def with_row_names(csv_path, out_dir):
    """UE's CSV import takes the FIRST column as the row name and does not
    also fill a property from it. The armory sheets start with their id
    column (AmmoId, WeaponId, AttachmentId), which is a struct property
    too, so that field came in empty on every row. For such a sheet write
    a copy with a leading '---' column that repeats the id and return its
    path; a sheet that already starts with '---' is returned as it is."""
    with io.open(csv_path, 'r', encoding='utf-8-sig', newline='') as f:
        rows = list(csv.reader(f))
    if not rows or not rows[0] or rows[0][0] == "---":
        return csv_path
    os.makedirs(out_dir, exist_ok=True)
    out = os.path.join(out_dir, os.path.basename(csv_path)[:-4] + "_struct.csv")
    with io.open(out, 'w', encoding='utf-8', newline='') as f:
        w = csv.writer(f, lineterminator="\n")
        w.writerow(["---"] + rows[0])
        for r in rows[1:]:
            if r:
                w.writerow([r[0]] + r)
    return out


def _resolve_struct(struct_name, module):
    """Return the UScriptStruct OBJECT for /Script/<module>.F<name>. UE
    5.7's CSVImportSettings.import_row_struct expects a ScriptStruct
    pointer, which load_object hands back; getattr(unreal, name) returns
    the Python TYPE which the nativizer rejects."""
    path = "/Script/{}.{}".format(module, struct_name)
    obj = unreal.load_object(None, path)
    if obj is None:
        print("[dt-import] WARN: struct {} not found at {}. Recompile "
              "the module that owns it, then reopen the editor.".format(struct_name, path))
    return obj


def _delete_asset_if_exists(asset_path):
    if unreal.EditorAssetLibrary.does_asset_exist(asset_path):
        unreal.EditorAssetLibrary.delete_asset(asset_path)


def _import_one(csv_basename, asset_name, struct_name, module, overwrite):
    csv_path = os.path.join(DATA_DISK, csv_basename)
    if not os.path.isfile(csv_path):
        print("[dt-import] SKIP {} (CSV not on disk)".format(csv_basename))
        return False

    # Research + recipes are converted from the design CSVs first (see
    # _build_crafting_tables). One conversion serves both tables.
    if csv_basename in _converted:
        csv_path = _converted[csv_basename]
    else:
        csv_path = with_row_names(csv_path, generated_dir())

    asset_path = "{}/{}".format(DATA_PKG, asset_name)
    exists = unreal.EditorAssetLibrary.does_asset_exist(asset_path)
    if exists and not overwrite:
        print("[dt-import] {} already exists -- skipping (use overwrite=True)".format(asset_name))
        return False

    # Resolve the struct BEFORE deleting: with the C++ not built yet the
    # old order removed the table and then could not make it again.
    struct = _resolve_struct(struct_name, module)
    if struct is None:
        return False
    if exists:
        _delete_asset_if_exists(asset_path)

    # CSVImportFactory drives DataTable creation from CSV. The factory's
    # AutomatedAssetImportData carries the destination path and row struct.
    factory = unreal.CSVImportFactory()
    opts = factory.get_editor_property("automated_import_settings")
    opts.import_row_struct = struct

    task = unreal.AssetImportTask()
    task.set_editor_property("filename",         csv_path)
    task.set_editor_property("destination_path", DATA_PKG)
    task.set_editor_property("destination_name", asset_name)
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("save",             True)
    task.set_editor_property("automated",        True)
    task.set_editor_property("factory",          factory)

    tools = unreal.AssetToolsHelpers.get_asset_tools()
    tools.import_asset_tasks([task])

    if not unreal.EditorAssetLibrary.does_asset_exist(asset_path):
        print("[dt-import] FAILED to create {}".format(asset_path))
        return False

    print("[dt-import] {} <- {}".format(asset_name, csv_basename))
    return True


def run(overwrite=False):
    print("\n=== qr_import_datatables ===")
    print("[dt-import] data folder: {}".format(DATA_DISK))
    _converted.clear()
    paths, _report, _counts = _build_crafting_tables(DATA_DISK, generated_dir())
    _converted.update(paths)
    created = 0
    skipped = 0
    for csv_name, asset_name, struct_name, module in TABLES:
        if _import_one(csv_name, asset_name, struct_name, module, overwrite):
            created += 1
        else:
            skipped += 1
    print("[dt-import] done. created/replaced: {}, skipped: {}.".format(created, skipped))
    print("[dt-import] Reference / design CSVs (DT_LeaderConditions, DT_MainQuests,")
    print("[dt-import]   DT_FoodNutritionStats, etc.) are intentionally not imported")
    print("[dt-import]   -- they don't have a runtime row struct yet.")


if __name__ == "__main__":
    if unreal is None or "--check" in sys.argv:
        check()
    else:
        run()
