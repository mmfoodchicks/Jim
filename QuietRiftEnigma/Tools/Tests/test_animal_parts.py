#!/usr/bin/env python3
"""Everything a carcass gives is good for something.

Reads what animals drop (Private/Wildlife/*.cpp) and checks that every material
is asked for by a recipe or a colony study, or stands in for something that is
(QRStandInRules.h), and that the item table says so in a sentence.

Run from anywhere:  python3 Tools/Tests/test_animal_parts.py [-v]
"""
import csv
import io
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
PROJECT = os.path.dirname(os.path.dirname(HERE))
SOURCE = os.path.join(PROJECT, "Source")
DATA = os.path.join(PROJECT, "Content", "QuietRift", "Data")
WILD = os.path.join(SOURCE, "QuietRiftEnigma", "Private", "Wildlife")
RULES = os.path.join(SOURCE, "QRCraftingResearch", "Public")
sys.path.insert(0, os.path.join(PROJECT, "Tools", "EditorScripts"))
import qr_import_datatables as imp   # noqa: E402  (offline-safe)


def read(path):
    with io.open(path, encoding="utf-8-sig") as f:
        return f.read()


def main():
    drops = {}
    for name in sorted(os.listdir(WILD)):
        if name.endswith(".cpp"):
            for item in re.findall(r'\w*Drops\.Add\(\{\s*FName\("(MAT_[A-Z0-9_]+)"\)', read(os.path.join(WILD, name))):
                drops.setdefault(item, set()).add(name[11:-4])

    report = []
    names, id_to_name, known, _found = imp._load_item_names(imp.DATA_DISK)
    resolve = imp._make_resolver(names)
    nodes, rs = imp._build_research_graph(imp.DATA_DISK, resolve, known, report)
    imp._FALLBACK_RIDS.clear()
    recipes = imp._build_recipes(imp.DATA_DISK, resolve, id_to_name, nodes, rs, report)
    used = {}
    for r in recipes:
        for item, _n in r["ings"]:
            used.setdefault(item, []).append(r["id"])
    # Hand recipes and the prices of studies stand in the code.
    crafting = read(os.path.join(SOURCE, "QRCraftingResearch", "Private", "QRCraftingComponent.cpp"))
    studies = read(os.path.join(RULES, "QRMicroResearchRules.h"))
    for item in drops:
        if re.search(r'\{ TEXT\("%s"\), \d+ \}' % item, crafting):
            used.setdefault(item, []).append("a hand recipe")
        if '{"%s",' % item in studies:
            used.setdefault(item, []).append("a colony study")
    instead = re.findall(r'\{"(\w+)",\s*"(\w+)",\s*\d+,\s*\d+\}', read(os.path.join(RULES, "QRStandInRules.h")))
    for wanted, part in instead:
        if used.get(wanted):
            used.setdefault(part, []).append("{} ({} uses)".format(wanted, len(used[wanted])))

    notes = {r["ItemId"]: r["Notes / Primary Use"].strip()
             for r in csv.DictReader(io.StringIO(read(os.path.join(DATA, "DT_Items_Master.csv"))))}
    problems = []
    if len(drops) < 35:
        problems.append("only {} parts found in the animals' tables".format(len(drops)))
    for item in sorted(drops):
        who = ", ".join(sorted(drops[item]))
        if not used.get(item):
            problems.append("{} ({}) is good for nothing".format(item, who))
        elif "-v" in sys.argv:
            print("{:24} {:46} {}".format(item, who[:46], ", ".join(used[item])[:90]))
    for _wanted, part in instead:
        if not notes.get(part):
            problems.append("{} has no sentence in DT_Items_Master.csv".format(part))
    for p in problems:
        print("  " + p)
    print("animal parts: {} problem(s)".format(len(problems)) if problems else
          "animal parts ok: {} materials from animals, all of use".format(len(drops)))
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())
