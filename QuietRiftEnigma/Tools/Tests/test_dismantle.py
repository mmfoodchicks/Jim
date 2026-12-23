#!/usr/bin/env python3
"""Taking things apart: no round of building and taking apart gains anything.

Reads the table in QRDismantleRules.h and every recipe the importer makes of
DT_Recipes.csv, and checks:

  * worth: every item gets the least raw material (kg) it can be made from. A
    recipe never puts out more worth than went in, by definition; so if no
    row of the table gives more worth than the thing it takes, no sequence of
    crafting and taking apart can gain. Studies that add to a recipe's yield
    count at their highest level. A round of making a thing and taking it
    apart must lose at least 2 %, because making things earns research points.
  * stuff: the same for every raw material by itself, so nothing cheap turns
    into something rare: what comes out went in, whichever recipe was used.
    What stands in for a material (QRStandInRules.h) counts as that material,
    and any of it may have been used.
  * money: nothing bought at a camp, or made from what it sells, brings more
    there in pieces (prices from QRTradeRules.h, through trade_rules.cpp).
  * every id exists, a batch fits one stack, and every craftable thing has a
    row or a reason why not.
  * nothing worn comes out as new: no part has a condition, and a thing with
    one goes into no recipe but the pistol's kit, which is refused.
  * a gun's rounds are the ones UQRWeaponComponent and DT_ArmoryWeapons.csv
    give it.

Rough rounds (QRCartridgeRules.h) are the same item as good ones, but another
recipe makes them and they give less, so they are checked as a thing of their
own: AMO_PISTOL+ROUGH.

Run from anywhere:  python3 Tools/Tests/test_dismantle.py [-v]
"""
import csv
import io
import os
import re
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
PROJECT = os.path.dirname(os.path.dirname(HERE))
SOURCE = os.path.join(PROJECT, "Source")
DATA = os.path.join(PROJECT, "Content", "QuietRift", "Data")
sys.path.insert(0, os.path.join(PROJECT, "Tools", "EditorScripts"))
import qr_import_datatables as imp   # noqa: E402  (offline-safe)

RULES = os.path.join(SOURCE, "QRCraftingResearch", "Public", "QRDismantleRules.h")
MAGAZINES = os.path.join(PROJECT, "Source", "QRItems", "Public", "QRMagazineRules.h")
STAND_INS = os.path.join(SOURCE, "QRCraftingResearch", "Public", "QRStandInRules.h")
STUDIES = os.path.join(SOURCE, "QRCraftingResearch", "Public", "QRMicroResearchRules.h")
CRAFTING = os.path.join(SOURCE, "QRCraftingResearch", "Private", "QRCraftingComponent.cpp")
WEAPONS = os.path.join(SOURCE, "QRCombatThreat", "Private", "QRWeaponComponent.cpp")

# Craftable things with no row on purpose: nothing worth keeping is in them.
NOTHING_IN_IT = {
    "TOL_STONE_FLAKE": "one chip of stone",
    "TOL_RESIN_TORCH": "resin and fiber that have burned, on a charred stick",
    "WPN_BONE_KNIFE": "a carved bone does not grow back",
    "KIT_MILITIA_BASIC": "refused: a worn pistol packed in it would come out as new",
}

EPS = 1e-6
LEAST_LOSS = 0.02
VERBOSE = "-v" in sys.argv
problems = []


def bad(who, what):
    problems.append("{}: {}".format(who, what))


def read(path):
    with io.open(path, encoding="utf-8-sig") as f:
        return f.read()


WEARS = set()   # ids with a condition, filled by stats()


def stats():
    out = {}
    with io.open(os.path.join(DATA, "DT_ItemStats.csv"), encoding="utf-8-sig", newline="") as f:
        for row in csv.DictReader(f):
            try:
                out[row["ItemId"]] = (float(row["MassKg"]), int(float(row["Stack"] or 1)))
                if float(row["Durability"] or 0) > 0:
                    WEARS.add(row["ItemId"])
            except (KeyError, ValueError):
                pass
    return out


def table():
    """[(id, bench, batch, seconds, sure, [(part, count)])] from the header."""
    rows = []
    body = read(RULES).split("Row Table[] = {", 1)[1].split("RowCount", 1)[0]
    line_re = re.compile(r'^\s*\{"(\w+)",\s*(\w+),\s*(\d+),\s*(\d+),\s*(\d+),\s*\{(.+)\}\},', re.M)
    for m in line_re.finditer(body):
        parts = [(i, int(n)) for i, n in re.findall(r'\{"(\w+)",(\d+)\}', m.group(6))]
        rows.append((m.group(1), m.group(2), int(m.group(3)), int(m.group(4)), int(m.group(5)), parts))
    wanted = len(re.findall(r'^\s*\{"', body, re.M))
    if len(rows) != wanted:
        bad("table", "{} lines, {} understood: keep one row a line in the usual shape".format(wanted, len(rows)))
    return rows


def stand_ins():
    """[(wanted, used instead, how much of the wanted one piece counts for)]"""
    rows = [(w, u, int(n) / int(t)) for w, u, t, n in
            re.findall(r'\{"(\w+)",\s*"(\w+)",\s*(\d+),\s*(\d+)\}', read(STAND_INS))]
    if len(rows) < 20:
        bad("QRStandInRules.h", "only {} rows understood".format(len(rows)))
    return rows


def best_yield():
    """output id -> the most a finished study multiplies a recipe's yield by."""
    text = read(STUDIES)
    cpp = read(CRAFTING)
    func = cpp.split("static FName YieldStudy", 1)[1].split("return NAME_None;", 1)[0]
    names = dict(re.findall(r'static const FName (\w+)\(TEXT\("(\w+)"\)\)', func))
    out = {}
    for cond, stat in re.findall(r"if \((.+?)\) return (\w+);", func):
        m = re.search(r'"%s",\s*([\d.]+)f,\s*(\d+)' % names[stat], text)
        if not m:
            bad(names[stat], "study not found in QRMicroResearchRules.h")
            continue
        most = (1.0 + float(m.group(1))) ** int(m.group(2))
        for var in re.findall(r"OutputId == (\w+)", cond):
            out[names[var]] = most
    if len(out) < 4:
        bad("studies", "only {} yields found in YieldStudy".format(len(out)))
    return out


def recipes():
    report = []
    names, id_to_name, known, _found = imp._load_item_names(imp.DATA_DISK)
    resolve = imp._make_resolver(names)
    nodes, rs = imp._build_research_graph(imp.DATA_DISK, resolve, known, report)
    imp._FALLBACK_RIDS.clear()
    recs = imp._build_recipes(imp.DATA_DISK, resolve, id_to_name, nodes, rs, report)
    # The hand recipes that live in the C++ and not in the table.
    have = {r["id"] for r in recs}
    line = re.compile(r'\{ TEXT\("(RC_HAND_\w+)"\),\s*TEXT\("[^"]*"\),\s*TEXT\("\w+"\),\s*TEXT\("(\w+)"\),\s*(\d+),[^{]*'
                      r'\{((?:\s*\{ TEXT\("\w+"\), \d+ \},?)+)')
    for rid, out, qty, ins in line.findall(read(CRAFTING)):
        if rid not in have:
            ings = [(i, int(n)) for i, n in re.findall(r'TEXT\("(\w+)"\), (\d+)', ins)]
            recs.append({"id": rid, "ings": ings, "out": (out, int(qty))})
    return known, recs


def least(own, recs, more, apart, swaps):
    """Two tables, item id -> the least it can hold of something, whichever
    recipe made it and whatever stood in for its parts: the thing itself, and
    the same as a part of something else, where a stand-in may be in its place.
    own: how much of it a thing holds that nobody can make."""
    made = {}
    for r in recs:
        made.setdefault(r["out"][0], []).append(r)
    instead = {}
    for wanted, used, share in swaps:
        instead.setdefault(wanted, []).append((used, share))
    big = float("inf")
    held = {i: (big if i in made or i in apart else v) for i, v in own.items()}

    # As a part of something else it may be what stands in for it.
    def part(i):
        return min([held[i]] + [held[used] / share for used, share in instead.get(i, ())])

    changed = True
    while changed:
        changed = False
        for i, ways in made.items():
            v = min(sum(part(p) * n for p, n in r["ings"]) / (r["out"][1] * more.get(i, 1.0)) for r in ways)
            if v < held[i] - 1e-9:
                held[i], changed = v, True
        # A thing nobody can make holds at least what comes out of it.
        for i, row in apart.items():
            if i not in made:
                v = max(own[i], sum(held[p] * n for p, n in row[5]) / row[2])
                if v < held[i] - 1e-9:
                    held[i], changed = v, True
    return held, {i: part(i) for i in held}


def prices(ids):
    """({id: ((asked, given) as a friend, as an ally)}, {camp kind: goods})"""
    grade = {}
    with io.open(os.path.join(DATA, "DT_Items_Master.csv"), encoding="utf-8-sig", newline="") as f:
        for row in csv.DictReader(f):
            words = ["Tier " + row["Tier"]] if (row["Tier"] or "").isdigit() else []
            if row["Rarity"] not in ("", "\u2014", "-"):
                words.append(row["Rarity"])
            grade[(row["ItemId"] or "").strip()] = "   \u2022   ".join(words)
    with tempfile.TemporaryDirectory() as tmp:
        exe = os.path.join(tmp, "trade")
        subprocess.run(["g++", "-std=c++20", "-I", os.path.join(SOURCE, "QuietRiftEnigma", "Public"),
                        os.path.join(HERE, "trade_rules.cpp"), "-o", exe], check=True)
        feed = "".join("%s\t%s\n" % (i, grade.get(i, "")) for i in ids)
        values = subprocess.run([exe, "--values"], input=feed, capture_output=True, text=True, check=True).stdout
        goods = subprocess.run([exe, "--goods"], capture_output=True, text=True, check=True).stdout
    price, shelf = {}, {}
    for line in values.splitlines():
        c = line.split("\t")
        price[c[0]] = ((int(c[3]), int(c[4])), (int(c[5]), int(c[6])))
    for line in goods.splitlines():
        who, item = line.split("\t")[:2]
        shelf.setdefault(who, set()).add(item)
    return price, shelf


def rough_rounds(rows, recs, mass, known):
    """What a recipe ending in _ROUGH makes becomes an id of its own, with a row."""
    m = re.search(r'Part RoughRounds = \{"(\w+)",\s*(\d+)\}', read(RULES))
    if not m:
        bad("RoughRounds", "not found in QRDismantleRules.h")
        return
    apart = {row[0]: row for row in rows}
    for r in recs:
        if not r["id"].endswith("_ROUGH"):
            continue
        item, count = r["out"]
        own = item + "+ROUGH"
        r["out"] = (own, count)
        if item not in apart:
            bad(item, "has a rough recipe and no row for the good round")
            continue
        _id, bench, batch, seconds, _sure, _parts = apart[item]
        rows.append((own, bench, batch, seconds, 1, [(m.group(1), int(m.group(2)))]))
        mass[own] = mass[item]
        known.add(own)


def money(rows, recs, mass, guns):
    price, shelf = prices(sorted(mass))
    for who, offered in sorted(shelf.items()):
        for ally in (0, 1):
            cost = {i: float(price[i][ally][0]) for i in offered if i in price}
            changed = True
            while changed:
                changed = False
                for r in recs:
                    if r["ings"] and all(i in cost for i, _n in r["ings"]):
                        one = sum(cost[i] * n for i, n in r["ings"]) / r["out"][1]
                        if one < cost.get(r["out"][0], 1e9) - EPS:
                            cost[r["out"][0]], changed = one, True
            back = {i: float(p[ally][1]) for i, p in price.items()}
            changed = True
            while changed:
                changed = False
                for item, _bench, batch, _s, _sure, parts in rows:
                    v = sum(back.get(p, 0.0) * n for p, n in parts) / batch
                    if v > back.get(item, 0.0) + EPS:
                        back[item], changed = v, True
            for item, _bench, batch, _s, _sure, parts in rows:
                v = sum(back.get(p, 0.0) * n for p, n in parts) / batch
                # A camp's gun comes with a full magazine, a bench's with none.
                if item in guns and item in offered:
                    v += back.get(guns[item][0], 0.0) * guns[item][1]
                if item in cost and v > cost[item] + EPS:
                    bad(item, "MONEY at camp kind {} ({}): costs {:.1f}, its parts bring {:.1f}".format(
                        who, "ally" if ally else "friend", cost[item], v))


def main():
    mass = stats()
    rows = table()
    known, recs = recipes()
    known = set(known)
    rough_rounds(rows, recs, mass, known)
    more = best_yield()
    swaps = stand_ins()
    made = {}
    for r in recs:
        made.setdefault(r["out"][0], []).append(r)

    # ── worth ── the least raw mass (kg) a thing can be made from.
    apart = {row[0]: row for row in rows}
    ids = set(known) | set(mass) | {i for r in recs for i, _n in r["ings"]} | set(made)
    for wanted, used, _share in swaps:
        if wanted not in mass or used not in mass:
            bad(used, "stands in for {}: one of them is no item".format(wanted))
        if used in made:
            bad(used, "stands in for {} and can be crafted: only what is found may".format(wanted))
        # Below, a part that comes out counts as what may have been in its
        # place. That holds as long as nobody can take the part apart again.
        if wanted in apart and any(p == wanted for row in rows for p, _n in row[5]):
            bad(wanted, "has a stand-in, comes out of a thing and can be taken apart itself")
    worth, in_part = least({i: mass.get(i, (1.0, 1))[0] for i in ids}, recs, more, apart, swaps)
    never = sorted(i for i, v in worth.items() if v == float("inf"))
    if never:
        bad("worth", "no recipe chain ends in raw material for " + ", ".join(never))
        worth.update({i: 0.0 for i in never})
        in_part.update({i: 0.0 for i in never})

    # ── stuff ── the same for every raw material by itself: what comes out went
    # in, whichever recipe made the thing.
    for raw in sorted(i for i in ids if i not in made):
        own = {i: float(i == raw) for i in ids}
        own.update({used: share for wanted, used, share in swaps if wanted == raw})
        held, as_part = least(own, recs, more, apart, swaps)
        for item, _bench, batch, _s, _sure, parts in rows:
            if item in made and all(p in held for p, _n in parts):
                got = sum(as_part[p] * n for p, n in parts)
                if got > held[item] * batch + EPS:
                    bad(item, "STUFF: holds {:.2f} {} and gives {:.2f}".format(held[item] * batch, raw, got))

    seen = set()
    tight = []
    for item, bench, batch, seconds, sure, parts in rows:
        if item in seen:
            bad(item, "two rows")
        seen.add(item)
        if item not in mass:
            bad(item, "no such item in DT_ItemStats.csv")
            continue
        if bench not in ("Wb", "Ar", "Gr", "El"):
            bad(item, "unknown bench " + bench)
        units = sum(n for _p, n in parts)
        if not parts or len(parts) > 5 or not 1 <= sure <= units or batch < 1 or seconds < 1:
            bad(item, "bad numbers")
        if batch > mass[item][1]:
            bad(item, "a batch of {} does not fit a stack of {}".format(batch, mass[item][1]))
        if len({p for p, _n in parts}) != len(parts):
            bad(item, "a part is named twice")
        for part, _n in parts:
            if part not in mass:
                bad(item, "gives {}, which is no item".format(part))
            if part == item:
                bad(item, "gives itself")
        if any(p not in worth for p, _n in parts) or item not in worth:
            bad(item, "no worth")
            continue
        got = sum(in_part[p] * n for p, n in parts)
        had = worth[item] * batch
        if got > had + EPS:
            bad(item, "GAIN: worth {:.2f} kg gives {:.2f} kg".format(had, got))
        elif item in made and got > had * (1.0 - LEAST_LOSS) + EPS:
            bad(item, "FREE: worth {:.2f} kg gives {:.2f} kg, a round costs next to nothing".format(had, got))
        elif item in made:
            tight.append((got / had, item))
        # A thing nobody can make has no worth to compare: its own weight, then.
        else:
            w = sum(mass[p][0] * n for p, n in parts)
            if w > mass[item][0] * batch + EPS:
                bad(item, "MASS: {:.2f} kg gives {:.2f} kg".format(mass[item][0] * batch, w))

    # ── nothing worn comes out as new ──
    for item, _bench, _batch, _s, _sure, parts in rows:
        for part, _n in parts:
            if part in WEARS:
                bad(item, "gives {}, which wears and would come out new".format(part))
    for r in recs:
        for part, _n in r["ings"]:
            if part in WEARS and r["out"][0] in seen:
                bad(r["id"], "takes a worn {} and its product can be taken apart".format(part))

    # ── everything craftable has an answer ──
    raw_words = ("FOD_", "MED_", "MAT_", "REF_")
    for item in sorted(made):
        if item not in seen and not item.startswith(raw_words) and item not in NOTHING_IN_IT:
            bad(item, "can be crafted, but QRDismantleRules.h has no row for it (or a reason in this test)")
    for item in NOTHING_IN_IT:
        if item in seen:
            bad(item, "has a row now: take it off NOTHING_IN_IT")

    # ── magazines ──
    text = read(RULES).split("Magazine Magazines[] = {", 1)[1].split("};", 1)[0]
    both = {g: (r, int(n)) for g, r, n in re.findall(r'\{"(\w+)",\s*"(\w+)",\s*(\d+)\}', text)}
    guns = {g: v for g, v in both.items() if not g.startswith("MAG_")}
    # Spare magazines: the same in both lists, and each holds what its gun holds.
    spares = {m: (r, int(n)) for m, r, n in re.findall(r'\{"(MAG_\w+)",\s*"(\w+)",\s*(\d+)\}', read(MAGAZINES))}
    if spares != {m: v for m, v in both.items() if m.startswith("MAG_")} or not spares:
        bad("MAG_", "QRMagazineRules.h and QRDismantleRules.h disagree about spare magazines")
    for magazine, holds in spares.items():
        if holds not in guns.values():
            bad(magazine, "no gun holds {} x{}".format(*holds))
    money(rows, recs, mass, guns)
    with io.open(os.path.join(DATA, "DT_ArmoryWeapons.csv"), encoding="utf-8-sig", newline="") as f:
        for row in csv.DictReader(f):
            gun = row["WeaponId"]
            if row.get("AmmoId") and gun in mass and guns.get(gun) != (row["AmmoId"], int(float(row["Mag"]))):
                bad(gun, "magazine {} but DT_ArmoryWeapons.csv says {} x{}".format(guns.get(gun), row["AmmoId"], row["Mag"]))
    config = read(WEAPONS).split("::ConfigureForWeaponId(FName WeaponId)", 1)[1].split("::IsFirearmId", 1)[0]
    branches = re.split(r"\n\t(?:else )?if\s+\(", config)
    for gun, (rounds, holds) in guns.items():
        for branch in branches[1:]:
            tokens = re.findall(r'S\.Contains\(TEXT\("(\w+)"\)\)', branch.split("\n", 1)[0])
            either = "||" in branch.split("\n", 1)[0]
            if tokens and (any if either else all)(t in gun for t in tokens):
                m = re.search(r"\bMag\((\d+),", branch)
                a = re.search(r'AmmoItemId = TEXT\("(\w+)"\)', branch)
                if not m or int(m.group(1)) != holds or not a or a.group(1) != rounds:
                    bad(gun, "magazine {} x{} but the weapon component says {} x{}".format(
                        rounds, holds, a and a.group(1), m and m.group(1)))
                break
        else:
            bad(gun, "the weapon component does not know it")

    if VERBOSE:
        for share, item in sorted(tight, reverse=True)[:25]:
            print("{:5.1f} %  {}".format(100 * share, item))
    if problems:
        print("dismantle: {} problem(s)".format(len(problems)))
        for p in problems:
            print("  " + p)
        return 1
    print("dismantle ok: {} rows, {} recipes, nothing gains; {} craftable things keep nothing".format(
        len(rows), len(recs), len(NOTHING_IN_IT)))
    return 0


if __name__ == "__main__":
    sys.exit(main())
