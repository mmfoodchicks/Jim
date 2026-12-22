#!/usr/bin/env python3
"""python3 Tools/Tests/test_trade_values.py [-v]   (needs g++)

Trade with the other camps, against the real data tables:

  * every item in DT_ItemStats.csv has a value or is refused on purpose,
  * the documented values are the ones in the header (none was mistyped),
  * every good a camp offers is a real item,
  * no recipe, and no chain of recipes, turns into money at one camp: what a
    player can make from things bought there never sells back for more than
    those things cost. Checked for each kind of camp, as a friend and as an
    ally, with everything the camp could ever offer on the shelf at once.

Prices come from Public/QRTradeRules.h itself, through trade_rules.cpp.
"""
import csv
import io
import os
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
PROJECT = os.path.dirname(os.path.dirname(HERE))
sys.path.insert(0, os.path.join(PROJECT, "Tools", "EditorScripts"))
import qr_import_datatables as imp   # noqa: E402  (offline-safe)

KINDS = ("Commonwealth", "Science", "Engineers", "Scavengers", "Splinter", "Concordat")
# Never traded: progress, keys, kits (QRTradeRules.h Refused).
REFUSED = ("REF_", "LDR_", "KIT_", "PLACE_")
# Spot checks from the encyclopedia's item tables (Value column).
DOCUMENTED = {"MAT_ASTERBARK_LOG": 55, "MAT_VOIDFILAMENT_STRAND": 260, "CMP_GEAR_SET": 22, "CMP_OPTIC_LENS": 110,
              "CON_FILTER_MEMBRANE": 28, "EQP_COMPOSITE_VEST": 520, "ATT_16X_SCOPE": 620, "TEC_DATA_CORE": 450}


def read(name):
    with io.open(os.path.join(imp.DATA_DISK, name), encoding="utf-8-sig", newline="") as f:
        return list(csv.DictReader(f))


def main():
    verbose = "-v" in sys.argv
    problems = []

    # The grade line as FQRItemCatalog::Grade writes it.
    grade = {}
    for row in read("DT_Items_Master.csv"):
        iid = (row["ItemId"] or "").strip()
        if not iid:
            continue
        parts = []
        if row["Tier"].isdigit():
            parts.append("Tier " + row["Tier"])
        if row["Rarity"] not in ("", "—", "-"):
            parts.append(row["Rarity"])
        grade[iid] = "   •   ".join(parts)
    items = [r["ItemId"].strip() for r in read("DT_ItemStats.csv") if r["ItemId"].strip()]

    with tempfile.TemporaryDirectory() as tmp:
        exe = os.path.join(tmp, "trade")
        subprocess.run(["g++", "-std=c++20", "-Wall", "-Wextra", "-Werror", "-I",
                        os.path.join(PROJECT, "Source", "QuietRiftEnigma", "Public"),
                        os.path.join(HERE, "trade_rules.cpp"), "-o", exe], check=True)
        feed = "".join("%s\t%s\n" % (i, grade.get(i, "")) for i in items)
        values = subprocess.run([exe, "--values"], input=feed, capture_output=True, text=True, check=True).stdout
        goods = subprocess.run([exe, "--goods"], capture_output=True, text=True, check=True).stdout

    worth, price = {}, {}
    for line in values.splitlines():
        cells = line.split("\t")
        worth[cells[0]] = int(cells[1])
        # (asked, given) for a friend and for an ally
        price[cells[0]] = ((int(cells[3]), int(cells[4])), (int(cells[5]), int(cells[6])))
    for iid in items:
        refused = iid.startswith(REFUSED) or iid == "TOL_MED_KEY"
        if refused != (worth[iid] == 0):
            problems.append("%s: worth %d, %s" % (iid, worth[iid], "refused" if refused else "no value"))
    for iid, want in DOCUMENTED.items():
        if worth.get(iid) != want:
            problems.append("%s: %s in the documents, %s here" % (iid, want, worth.get(iid)))

    shelf = {}
    for line in goods.splitlines():
        who, iid, _least, _most, _of = line.split("\t")
        if iid not in worth:
            problems.append("%s offers %s, which is not an item" % (KINDS[int(who)], iid))
            continue
        shelf.setdefault(int(who), set()).add(iid)

    # Recipes as the importer resolves them.
    report = []
    names, id_to_name, known, _found = imp._load_item_names(imp.DATA_DISK)
    resolve = imp._make_resolver(names)
    nodes, by_name = imp._build_research_graph(imp.DATA_DISK, resolve, known, report)
    recipes = imp._build_recipes(imp.DATA_DISK, resolve, id_to_name, nodes, by_name, report)

    closest = None
    for who, offered in sorted(shelf.items()):
        for ally in (0, 1):
            # cheapest way to hold one of each thing using only this camp
            cost = {i: float(price[i][ally][0]) for i in offered}
            made = {}
            changed = True
            while changed:
                changed = False
                for r in recipes:
                    if not r["ings"] or any(i not in cost for i, _q in r["ings"]):
                        continue
                    out, qty = r["out"]
                    one = sum(cost[i] * q for i, q in r["ings"]) / float(max(qty, 1))
                    if one < cost.get(out, 1e9) - 1e-6:
                        cost[out] = one
                        made[out] = r["id"]
                        changed = True
            for iid, rid in sorted(made.items()):
                back = price.get(iid, ((0, 0), (0, 0)))[ally][1]
                gain = back - cost[iid]
                if closest is None or gain > closest[0]:
                    closest = (gain, KINDS[who], rid)
                if verbose:
                    print("%-12s %-6s %-34s costs %7.1f, sells for %d" % (KINDS[who], ("friend", "ally")[ally], rid, cost[iid], back))
                if gain > 0.0:
                    problems.append("%s (%s): %s costs %.1f to make from their own goods and sells back for %d" %
                                    (KINDS[who], ("friend", "ally")[ally], rid, cost[iid], back))

    for p in problems:
        print("FAIL", p)
    if problems:
        sys.exit(1)
    print("trade values ok: %d items, %d goods, %d recipes; closest call %s" %
          (len(items), sum(len(s) for s in shelf.values()), len(recipes), closest))


if __name__ == "__main__":
    main()
