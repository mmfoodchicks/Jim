#!/usr/bin/env python3
"""Can a New Survival player reach everything?

Starts from what the C++ really hands out (mineral nodes, flora, carcasses,
wreck loot, the starter depot kit), then walks recipes, stations, research
nodes and build pieces to a fixed point. Unlike the importer's own check
(qr_import_datatables.validate_research_graph) this one also asks for:

  * the tool a gather needs (axe for logs, pick for ore, an edge for bark),
  * the tool that opens a minor wreck (pry bar, torch, key ...),
  * a station to be BUILT: its research node and its build cost,
  * a Research Bench before any project that takes supplies or parts,
  * every build piece's cost, and every item in DT_Items_Master,
  * mass: no recipe puts out more than it takes in (DT_ItemStats.csv),
  * handles: no tool, weapon, armour or ammunition is made from a whole log.

Anything unreachable fails the test unless it is in ACCEPTED below with a
reason. Run from anywhere:  python3 Tools/Tests/test_progression.py [-v]
"""
import ast
import io
import os
import re
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
PROJECT = os.path.dirname(os.path.dirname(HERE))
SCRIPTS = os.path.join(PROJECT, "Tools", "EditorScripts")
SOURCE = os.path.join(PROJECT, "Source")
GAME = os.path.join(SOURCE, "QuietRiftEnigma", "Private")
sys.path.insert(0, SCRIPTS)
import qr_import_datatables as imp   # noqa: E402  (offline-safe)

AXE, PICK, KNIFE = "Tool.Axe", "Tool.Pickaxe", "Tool.Knife"
# Items that count as each harvest tool (QRItemCatalog.cpp ToolTag).
TOOL_ITEMS = {AXE: {"WPN_STONE_AXE"}, PICK: {"TOL_STONE_PICK"}, KNIFE: {"TOL_STONE_FLAKE"}}

# ── Accepted exceptions: id -> reason. Keep this list honest: an entry
# here is a decision, not a way to make the test green. ─────────────────
ACCEPTED = {}
ACCEPTED_FILE = os.path.join(HERE, "progression_accepted.txt")


def _load_accepted():
    """progression_accepted.txt: 'ID<TAB or 2+ spaces>reason' per line."""
    if not os.path.isfile(ACCEPTED_FILE):
        return
    with io.open(ACCEPTED_FILE, encoding="utf-8") as f:
        for line in f:
            line = line.rstrip("\n")
            if not line.strip() or line.lstrip().startswith("#"):
                continue
            parts = re.split(r"\t+|\s{2,}", line.strip(), maxsplit=1)
            ACCEPTED[parts[0]] = parts[1] if len(parts) > 1 else "(no reason given)"


# Recipes that take up water, which is not an input item.
MASS_WATER = {
    "RC_MAT_SOUR_BRINE_JAR": "the jar is filled with brine",
    "RC_MAT_MORTAR_PASTE": "mixed with water",
}
# Fixed by an item mass, not by the recipe (Field Manual Table 13 keeps 4
# planks per log). Passes either way; printed while it still gains mass.
MASS_PENDING = {
    "RC_MAT_ASTERBARK_PLANK": "plank mass must be at most a quarter of the log",
    "RC_MAT_GLASSBARK_PLANK": "plank mass must be at most a quarter of the log",
    "RC_MAT_SLAGROOT_PLANK": "plank mass must be at most a quarter of the log",
    "RC_MAT_VELVETSPINE_PLANK": "plank mass must be at most a quarter of the log",
}
# Made from a log on purpose: a bow stave is one piece of wood.
LOG_ALLOWED = {"RC_WPN_SHORTBOW", "RC_WPN_RECURVE_BOW"}
LOG_FINISHED = ("WPN_", "TOL_", "AMO_", "ARM_", "EQP_", "ATT_")


def item_masses():
    import csv
    out = {}
    path = os.path.join(imp.DATA_DISK, "DT_ItemStats.csv")
    if not os.path.isfile(path):
        return out
    with io.open(path, encoding="utf-8-sig", newline="") as f:
        for row in csv.reader(f):
            try:
                out[row[0]] = float(row[1])
            except (ValueError, IndexError):
                pass
    return out


def _read(path):
    with io.open(path, encoding="utf-8", errors="ignore") as f:
        return f.read()


# ── What the world hands out, and what it asks for first ───────────────
def world_sources():
    """[(item, frozenset(tool tags or item ids needed), where)]"""
    out = []
    # Mineral nodes: Y(TEXT("ID"), min, max, chance, Hand|Pick)
    text = _read(os.path.join(GAME, "QRMineralNode.cpp"))
    for iid, tool in re.findall(r'\bY\(TEXT\("([A-Z0-9_]+)"\)[^;]*?,\s*(Hand|Pick)\);', text):
        out.append((iid, frozenset([PICK]) if tool == "Pick" else frozenset(), "mineral node"))
    # Flora: a tree (anything with an axe yield) gives only sticks to bare
    # hands; the rest needs an edge (QRHarvestRules.h QRGateTreeYields).
    flora = os.path.join(GAME, "Flora")
    for fn in sorted(os.listdir(flora)):
        if not fn.endswith(".cpp"):
            continue
        rows = re.findall(r'HarvestYields\.Add\(\{\s*FName\("([A-Z0-9_]+)"\)[^;]*?'
                          r'(FGameplayTag\(\)|RequestGameplayTag\("([A-Za-z.]+)"\))', _read(os.path.join(flora, fn)))
        tree = any(tag in (AXE, "Tool.HeavyAxe") for _i, _t, tag in rows)
        for iid, _t, tag in rows:
            if tag in (AXE, "Tool.HeavyAxe"):
                need = frozenset([AXE])
            elif tag:
                need = frozenset([tag])
            elif tree and "BRANCH" not in iid and "STICK" not in iid:
                need = frozenset([KNIFE])
            else:
                need = frozenset()
            out.append((iid, need, "flora " + fn[8:-4]))
    # Carcasses: a kill is assumed possible (club, spear, stone axe).
    wild = os.path.join(GAME, "Wildlife")
    for fn in sorted(os.listdir(wild)):
        if fn.endswith(".cpp"):
            for iid in re.findall(r'\w*Drops\.Add\(\{\s*FName\("([A-Z0-9_]+)"\)', _read(os.path.join(wild, fn))):
                out.append((iid, frozenset(), "carcass " + fn[11:-4]))
    # Wreck loot, by the archetypes worldgen really places.
    spawner = _read(os.path.join(GAME, "QRWorldGenSpawner.cpp"))
    templates, block = {}, []
    for line in spawner.splitlines():
        m = re.search(r'MakeEntry\(TEXT\("([A-Z0-9_]+)"\)', line)
        if m and "T.Entries.Add" in line:
            block.append(m.group(1))
        m = re.search(r'CrashLootTemplates\.Add\(TEXT\("(\w+)"\),\s*T\)', line)
        if m:
            templates[m.group(1)] = block
            block = []
    for src, dst in re.findall(r'CopyTemplate\(TEXT\("(\w+)"\),\s*TEXT\("(\w+)"\)\)', spawner):
        templates[dst] = templates.get(src, [])
    sub = _read(os.path.join(GAME, "QRWorldGenSubsystem.cpp"))
    placed = {}
    for arch, tool in re.findall(r'\{\s*TEXT\("((?:Major|Minor)Crash_\w+)"\),\s*[\d.]+f,\s*(NAME_None|TEXT\("\w+"\))', sub):
        placed[arch] = None if tool == "NAME_None" else tool[6:-2]
    for arch, tool in sorted(placed.items()):
        for iid in templates.get(arch, []):
            out.append((iid, frozenset([tool]) if tool else frozenset(), "wreck " + arch))
    unplaced = sorted(t for t in templates if t not in placed and
                      not any(templates[t] is templates.get(a) for a in placed))
    # The starter depot, farm plots, remnant sites (the importer's list;
    # it checks each id is still a literal in Source/).
    report = []
    scanned = imp._scan_world_sources(SOURCE, report) or set()
    for iid, why in imp.EXTRA_WORLD_SOURCES.items():
        if iid in scanned:
            out.append((iid, frozenset(), why))
    return out, unplaced, placed


def station_pieces():
    """{station tag: (piece id, node, [(item, qty)])} from the catalog seeder
    (read with ast: the script imports unreal)."""
    tree = ast.parse(_read(os.path.join(SCRIPTS, "qr_seed_data_tables.py")))
    rows = []
    for node in tree.body:
        if isinstance(node, ast.Assign) and getattr(node.targets[0], "id", "") == "STATION_PIECES":
            rows = ast.literal_eval(node.value)
    out = {}
    for row_id, pretty, _mesh, node, cost in rows:
        tag = imp.STATION_TAGS.get(pretty.lower(), "Station." + pretty.replace(" ", ""))
        out[tag] = (row_id, node, list(cost))
    return out


def _seeder_list(name):
    tree = ast.parse(_read(os.path.join(SCRIPTS, "qr_seed_data_tables.py")))
    for node in tree.body:
        if isinstance(node, ast.Assign) and getattr(node.targets[0], "id", "") == name:
            return ast.literal_eval(node.value)
    return []


def power_rules():
    """Electric power, read from the code the game runs.

    Returns (pieces, makers, required_tags, native):
      pieces         {piece id: (node, [(item, qty)])} from the catalogue seeder
      makers         piece ids that put power on a grid (QRPowerRules.h)
      required_tags  station tags that cannot work without power
      native         {piece id: (node, [(item, qty)])} from AQRPowerPiece::Plans
    """
    pieces = {r[0]: (r[3], list(r[4])) for r in _seeder_list("POWER_PIECES")}
    rules = _read(os.path.join(SOURCE, "QRLogistics", "Public", "QRPowerRules.h"))
    makers = set()
    for pid, kind in re.findall(r'\{"(PL_[A-Z0-9_]+)",\s*"[^"]+",\s*Kind::(\w+)', rules):
        if kind in ("Generator", "Solar", "Wind"):
            makers.add(pid)
    body = rules[rules.index("constexpr Need StationNeed"):]
    body = body[:body.index("return Need::None")]
    required = set(re.findall(r'Tag == "(Station\.\w+)"', body[body.index("Need::Optional;"):]))
    native = {}
    cpp = _read(os.path.join(GAME, "QRPowerPiece.cpp"))
    for pid, node, costs in re.findall(
            r'Row\(TEXT\("(PL_[A-Z0-9_]+)"\), TEXT\("(\w+)"\),\s*\{(.*?)\}\)\);', cpp, re.S):
        native[pid] = (node, [(i, int(q)) for i, q in re.findall(r'TEXT\("(\w+)"\), (\d+)', costs)])
    return pieces, makers, required, native


def board_pieces(rows="BOARD_PIECES", cls="QRCartographyBoard"):
    """The map board, from the seeder and from AQRCartographyBoard::Plan.
    The escape craft is written the same way (CRAFT_PIECES, AQREscapeCraft)."""
    seeded = {r[0]: (r[3], list(r[4])) for r in _seeder_list(rows)}
    head = _read(os.path.join(SOURCE, "QuietRiftEnigma", "Public", cls + ".h"))
    cpp = _read(os.path.join(GAME, cls + ".cpp"))
    pid = re.search(r'PieceId\(\) \{ return FName\(TEXT\("(\w+)"\)\)', head)
    node = re.search(r'TechId\(\)\s+\{ return FName\(TEXT\("(\w+)"\)\)', head)
    costs = [(i, int(q)) for i, q in re.findall(r'MaterialCost\.Add\(\{FName\(TEXT\("(\w+)"\)\),(\d+),false\}\)', cpp)]
    native = {pid.group(1): (node.group(1), costs)} if pid and node else {}
    return seeded, native


def food_pieces():
    """The food stores, from the seeder and from AQRFoodStore::Plans, and the
    nodes QRFoodStoreRules.h names for them."""
    seeded = {r[0]: (r[3], list(r[4])) for r in _seeder_list("FOOD_PIECES")}
    native = {}
    for pid, node, costs in re.findall(
            r'Row\(TEXT\("(PL_[A-Z0-9_]+)"\), TEXT\("(\w+)"\),\s*\{(.*?)\}\)\);',
            _read(os.path.join(GAME, "QRFoodStore.cpp")), re.S):
        native[pid] = (node, [(i, int(q)) for i, q in re.findall(r'TEXT\("(\w+)"\), (\d+)', costs)])
    rules = _read(os.path.join(SOURCE, "QuietRiftEnigma", "Public", "QRFoodStoreRules.h"))
    named = dict(re.findall(r'\{"(PL_[A-Z0-9_]+)",\s*"[^"]+",\s*"(\w+)"', rules))
    return seeded, native, named


def defence_pieces():
    """The places to defend from and the timber gate, from the seeder and from
    AQRDefencePiece::Plans and AQRFramePiece::Plans."""
    seeded = {r[0]: (r[3], sorted(r[4])) for r in _seeder_list("DEFENCE_PIECES") + _seeder_list("GATE_PIECES")}
    native = {}
    for pid, node, costs in re.findall(
            r'Row\(TEXT\("(\w+)"\), TEXT\("(\w+)"\),\s*\{(.*?)\}\)\);',
            _read(os.path.join(GAME, "QRDefencePiece.cpp")), re.S):
        native[pid] = (node, sorted((i, int(q)) for i, q in re.findall(r'TEXT\("(\w+)"\), (\d+)', costs)))
    head = _read(os.path.join(SOURCE, "QuietRiftEnigma", "Public", "QRFramePiece.h"))
    cpp = _read(os.path.join(GAME, "QRFramePiece.cpp"))
    pid = re.search(r'GateId\(\)\s*\{ return (?:FName\()?TEXT\("(\w+)"\)', head)
    logs = re.search(r'GateId\(\),Kind::Gate,TEXT\("[^"]+"\),(\d+)\}', cpp)
    own = re.search(r'No gate model yet.*?RequiredTechNodeId=[^;]*;', cpp, re.S)
    if pid and logs and own:
        node = re.search(r'RequiredTechNodeId=TEXT\("(\w+)"\)', own.group(0))
        extra = re.findall(r'FName\(TEXT\("(\w+)"\)\),(\d+),false', own.group(0))
        native[pid.group(1)] = (node.group(1) if node else "",
                                sorted([(i, int(q)) for i, q in extra] + [("MAT_GLASSBARK_LOG", int(logs.group(1)))]))
    for pid, node, costs in re.findall(
            r'\{TEXT\("(BLD_\w+)"\),TEXT\("(\w*)"\),TEXT\("/Game/[^"]+"\),\s*\{(.*?)\}\},\n', cpp, re.S):
        native[pid] = (node, sorted((i, int(q)) for i, q in re.findall(r'TEXT\("(\w+)"\),(\d+)', costs)))
    return seeded, native


def pen_pieces():
    """Pens, troughs and the rest, from the seeder and from AQRPenPiece::Plans."""
    seeded = {r[0]: (r[3], sorted(r[4])) for r in _seeder_list("PEN_PIECES")}
    native = {}
    for pid, node, costs in re.findall(
            r'Out\.Add\(TEXT\("(\w+)"\), Row\(TEXT\("[^"]+"\), \w+, TEXT\("(\w+)"\),\s*\{(.*?)\}\)\);',
            _read(os.path.join(GAME, "QRPenPiece.cpp")), re.S):
        native[pid] = (node, sorted((i, int(q)) for i, q in re.findall(r'TEXT\("(\w+)"\), (\d+)', costs)))
    return seeded, native


def camp_pieces():
    """Water, sickbed, table, from the seeder and from AQRCampPiece::Plans."""
    seeded = {r[0]: (r[3], sorted(r[4])) for r in _seeder_list("CAMP_PIECES")}
    native = {}
    for pid, node, costs in re.findall(
            r'Out\.Add\(TEXT\("(\w+)"\), Row\(TEXT\("[^"]+"\), \w+, TEXT\("(\w+)"\),\s*\{(.*?)\}\)\);',
            _read(os.path.join(GAME, "QRCampPiece.cpp")), re.S):
        native[pid] = (node, sorted((i, int(q)) for i, q in re.findall(r'TEXT\("(\w+)"\), (\d+)', costs)))
    return seeded, native


def build_piece_costs():
    """{piece: set(item ids)} for the cabin plans and the camp pieces."""
    out = {}
    for fn in ("QRFramePiece.cpp", "QRBuildModeComponent.cpp"):
        ids = set(re.findall(r'TEXT\("((?:MAT|CMP|CON)_[A-Z0-9_]+)"\)', _read(os.path.join(GAME, fn))))
        out[fn] = ids
    return out


def micro_research():
    """[(id, [(item, qty)])] from DT_MicroResearch.csv."""
    import csv
    out = []
    with io.open(os.path.join(imp.DATA_DISK, "DT_MicroResearch.csv"), encoding="utf-8-sig", newline="") as f:
        for row in csv.DictReader(f):
            cost = []
            for part in row["RequiredItems"].split("+"):
                if part.strip():
                    iid, _, qty = part.strip().partition(":")
                    cost.append((iid, int(qty or 1)))
            out.append((row["MicroResearchId"], cost))
    return out


def main():
    verbose = "-v" in sys.argv
    _load_accepted()
    data = imp.DATA_DISK
    report = []
    names, id_to_name, known, found = imp._load_item_names(data)
    resolve = imp._make_resolver(names)
    nodes, rs_by_name = imp._build_research_graph(data, resolve, known, report)
    imp._FALLBACK_RIDS.clear()
    recipes = imp._build_recipes(data, resolve, id_to_name, nodes, rs_by_name, report)
    scanned = imp._scan_world_sources(SOURCE, report)
    imp._break_fallback_cycles(nodes, recipes, scanned, known, names, True, report)

    sources, unplaced, placed = world_sources()
    stations_by_tag = station_pieces()
    pieces = build_piece_costs()
    RESEARCH = "Station.ResearchBench"
    # Electric power: a station that needs it counts as built only once a
    # piece that makes power has been built. If the only road to that piece
    # runs through such a station, neither is ever reached and both fail.
    power_pieces, power_makers, power_tags, power_native = power_rules()
    POWER = "(electric power)"
    board_seeded, board_native = board_pieces()
    craft_seeded, craft_native = board_pieces("CRAFT_PIECES", "QREscapeCraft")
    wash_seeded, wash_native = board_pieces("WASH_PIECES", "QRWashStand")
    food_seeded, food_native, food_nodes = food_pieces()
    defence_seeded, defence_native = defence_pieces()
    pen_seeded, pen_native = pen_pieces()
    camp_seeded, camp_native = camp_pieces()
    placed = set()

    have, why = set(), {}
    built = {"Station.Hand", "Station.Workbench"}     # hands + the starter bench
    unlocked = {n for n in nodes if n == "RS_CAMP_T0"}
    done = set()

    def tool_ok(need):
        for t in need:
            if t in TOOL_ITEMS:
                if not (TOOL_ITEMS[t] & have):
                    return False
            elif t not in have:
                return False
        return True

    changed = True
    while changed:
        changed = False
        for iid, need, where in sources:
            if iid not in have and tool_ok(need):
                have.add(iid); why[iid] = where; changed = True
        for pid, (node, cost) in {**power_pieces, **board_seeded, **wash_seeded, **craft_seeded, **food_seeded,
                                  **defence_seeded, **pen_seeded, **camp_seeded}.items():
            if pid not in placed and (not node or node in unlocked) and all(i in have for i, _q in cost):
                placed.add(pid); changed = True
                if pid in power_makers and POWER not in built:
                    built.add(POWER)
        for tag, (_pid, node, cost) in stations_by_tag.items():
            if tag in built:
                continue
            if tag in power_tags and POWER not in built:
                continue
            # Cookfire: the camp piece (TN_PRIM_FIRE) is the one players use.
            gate = "TN_PRIM_FIRE" if tag == "Station.Cookfire" and "TN_PRIM_FIRE" in nodes else node
            if (not gate or gate in unlocked) and all(i in have for i, _q in cost):
                built.add(tag); changed = True
        for nid, n in nodes.items():
            if nid in unlocked:
                continue
            bench = bool(n["refs"] or n["supply"] or not n.get("discover"))
            if (all(p in unlocked for p in n["prereqs"])
                    and all(r in have for r in n["refs"])
                    and all(d in have for d in n.get("discover", []))
                    and all(i in have for i, _q in n["supply"])
                    and (not bench or RESEARCH in built)):
                unlocked.add(nid); changed = True
        for r in recipes:
            if r["id"] in done:
                continue
            if ((not r["node"] or r["node"] in unlocked)
                    and (not r["station"] or r["station"] in built)
                    and all(i in have for i, _q in r["ings"])):
                done.add(r["id"])
                if r["out"][0] not in have:
                    have.add(r["out"][0]); why[r["out"][0]] = r["id"]
                changed = True

    problems = {}

    def bad(key, text):
        problems[key] = text

    for nid, n in sorted(nodes.items()):
        if nid in unlocked:
            continue
        miss = ([("prerequisite " + p) for p in n["prereqs"] if p not in unlocked]
                + [("reference part " + r) for r in n["refs"] if r not in have]
                + [("discovery " + d) for d in n.get("discover", []) if d not in have]
                + [("supply " + i) for i, _q in n["supply"] if i not in have])
        bad(nid, "research node: needs " + (", ".join(miss) or "a Research Bench"))
    for r in recipes:
        if r["id"] in done:
            continue
        miss = [("input " + i) for i, _q in r["ings"] if i not in have]
        if r["node"] and r["node"] not in unlocked:
            miss.append("research " + r["node"])
        if r["station"] and r["station"] not in built:
            miss.append("station " + r["station"])
        bad(r["id"], "recipe: needs " + ", ".join(miss))
    if not power_pieces or not power_makers or not power_tags:
        bad("QRPowerRules.h", "power: could not read the pieces, the makers or the stations that need power")
    if power_native != power_pieces:
        for pid in sorted(set(power_native) | set(power_pieces)):
            if power_native.get(pid) != power_pieces.get(pid):
                bad(pid, "power piece: AQRPowerPiece::Plans and POWER_PIECES in qr_seed_data_tables.py differ")
    if not board_seeded or board_seeded != board_native:
        bad("PLACE_CARTOGRAPHY_BOARD", "map board: AQRCartographyBoard::Plan and BOARD_PIECES in qr_seed_data_tables.py differ")
    if not wash_seeded or wash_seeded != wash_native:
        bad("BLD_WASH_STAND", "wash stand: AQRWashStand::Plan and WASH_PIECES in qr_seed_data_tables.py differ")
    if not craft_seeded or craft_seeded != craft_native:
        bad("BLD_ESCAPE_CRAFT", "escape craft: AQREscapeCraft::Plan and CRAFT_PIECES in qr_seed_data_tables.py differ")
    if not food_seeded or food_seeded != food_native or food_nodes != {p: v[0] for p, v in food_seeded.items()}:
        bad("PL_DRYING_RACK_T0", "food stores: AQRFoodStore::Plans, QRFoodStoreRules.h and FOOD_PIECES in qr_seed_data_tables.py differ")
    if not defence_seeded or defence_seeded != defence_native:
        for pid in sorted(set(defence_seeded) | set(defence_native) | {"BLD_WATCH_POST"}):
            if not defence_seeded or defence_seeded.get(pid) != defence_native.get(pid):
                bad(pid, "place to defend from: the C++ plan and DEFENCE_PIECES or GATE_PIECES in "
                         "qr_seed_data_tables.py differ")
    if not pen_seeded or pen_seeded != pen_native:
        bad("PL_CORRAL_T1", "pens: AQRPenPiece::Plans and PEN_PIECES in qr_seed_data_tables.py differ")
    if not camp_seeded or camp_seeded != camp_native:
        bad("BLD_WATER_CASK", "camp pieces: AQRCampPiece::Plans and CAMP_PIECES in qr_seed_data_tables.py differ")
    others = {**board_seeded, **wash_seeded, **craft_seeded, **food_seeded, **defence_seeded, **pen_seeded, **camp_seeded}
    for pid in sorted(set(others) - placed):
        node, cost = others[pid]
        bad(pid, "build piece: needs " + ", ".join([i for i, _q in cost if i not in have]
                                                 + (["research " + node] if node not in unlocked else [])))
    if POWER not in built:
        bad(POWER, "power loop: no generator, solar array or wind spire can be built without a bench that needs power")
    for pid in sorted(set(power_pieces) - placed):
        node, cost = power_pieces[pid]
        miss = [i for i, _q in cost if i not in have]
        if node and node not in unlocked:
            miss.append("research " + node)
        bad(pid, "power piece: needs " + ", ".join(miss))
    used_stations = {r["station"] for r in recipes if r["station"]} | {RESEARCH}
    for tag in sorted(used_stations - built):
        if tag in stations_by_tag:
            pid, node, cost = stations_by_tag[tag]
            miss = [i for i, _q in cost if i not in have]
            if tag in power_tags and POWER not in built:
                miss.append("electric power")
            if node and node not in unlocked:
                miss.append("research " + node)
            bad(pid, "station {}: needs {}".format(tag, ", ".join(miss)))
        else:
            bad(tag, "station: recipes use it but no build piece exists")
    for fn, ids in sorted(pieces.items()):
        for iid in sorted(ids - have):
            bad(fn + ":" + iid, "build cost item in {} cannot be obtained".format(fn))
    # Micro-research (DT_MicroResearch.csv): every stack is paid at a
    # Research Bench with items a player can get. "ID:0" is a part that
    # must be present and is kept.
    for mid, cost in micro_research():
        miss = [i for i, _q in cost if i not in have]
        if miss:
            bad(mid, "micro-research: cost item cannot be obtained: " + ", ".join(miss))
    masses = item_masses()
    pending = []
    if not masses:
        bad("DT_ItemStats.csv", "mass rule: the stats table is missing")
    for r in recipes:
        out_id, out_qty = r["out"][0], r["out"][1]
        if any(i.endswith("_LOG") for i, _q in r["ings"]) and out_id.startswith(LOG_FINISHED) \
                and r["id"] not in LOG_ALLOWED:
            bad(r["id"], "handle rule: {} is made from a whole log; use a plank or branches".format(out_id))
        if not masses or r["id"] in MASS_WATER:
            continue
        unknown = [i for i in [out_id] + [i for i, _q in r["ings"]] if i not in masses]
        if unknown:
            bad(r["id"], "mass rule: no DT_ItemStats row for " + ", ".join(unknown))
            continue
        m_in = sum(masses[i] * q for i, q in r["ings"])
        m_out = masses[out_id] * out_qty
        if m_out > m_in + 1e-6:
            if r["id"] in MASS_PENDING:
                pending.append("{} ({:.2f} kg in, {:.2f} kg out): {}".format(r["id"], m_in, m_out, MASS_PENDING[r["id"]]))
            else:
                bad(r["id"], "mass rule: {:.2f} kg in, {:.2f} kg out ({} x{})".format(m_in, m_out, out_id, out_qty))
    outputs = {r["out"][0]: r["id"] for r in recipes}
    for iid in sorted(known - have):
        via = outputs.get(iid)
        bad(iid, "item: " + ("only from blocked recipe " + via if via else "no world source and no recipe"))

    fresh = {k: v for k, v in problems.items() if k not in ACCEPTED}
    stale = sorted(k for k in ACCEPTED if k not in problems)
    print("progression: {} items reachable of {} in the item table; {}/{} recipes; "
          "{}/{} research nodes; stations built: {}; power pieces: {}/{}".format(
              len(known & have), len(known), len(done), len(recipes),
              len(unlocked), len(nodes), len(built - {POWER}), len(placed), len(power_pieces)))
    for line in pending:
        print("pending (item mass, not the recipe): " + line)
    if unplaced:
        print("note: loot templates no placed wreck uses: " + ", ".join(unplaced))
    if verbose:
        for k in sorted(problems):
            if k in ACCEPTED:
                print("  accepted  {:34s} {}  [{}]".format(k, problems[k], ACCEPTED[k]))
    print("accepted exceptions: {}".format(len(problems) - len(fresh)))
    for k in stale:
        print("STALE exception (now reachable, remove it): " + k)
    for k in sorted(fresh):
        print("FAIL {:34s} {}".format(k, fresh[k]))
    if fresh or stale:
        print("progression FAILED: {} problem(s), {} stale exception(s)".format(len(fresh), len(stale)))
        return 1
    print("progression ok")
    return 0


if __name__ == "__main__":
    sys.exit(main())
