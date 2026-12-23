#!/usr/bin/env python3
"""python3 Tools/Tests/test_predators.py

The hunters that visit the camp (Public/Wildlife/QRPressureRules.h) against
the animals and food stores that exist: every visitor is a species with a
predator's role that can walk, and the stores that keep the smell in are real
build pieces.
"""

import glob
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
GAME = os.path.normpath(os.path.join(HERE, "..", "..", "Source", "QuietRiftEnigma"))


def read(*parts):
    with open(os.path.join(GAME, *parts), encoding="utf-8") as f:
        return f.read()


def main():
    wrong = []
    rules = read("Public", "Wildlife", "QRPressureRules.h")
    table = rules[rules.index("Visitors[] = {"):]
    table = table[:table.index("};")]
    visitors = re.findall(r'\{"(\w+)",\s*"([^"]+)",\s*"([^"]+)"', table)
    if len(visitors) < 7:
        wrong.append("only %d visitors read" % len(visitors))

    # Class source by species id.
    animals = {}
    for path in glob.glob(os.path.join(GAME, "Private", "Wildlife", "*.cpp")):
        with open(path, encoding="utf-8") as f:
            text = f.read()
        for body in re.split(r"\n(?=AQRWildlife_\w+::AQRWildlife_\w+\(\))", text):
            found = re.search(r'SpeciesId\s*=\s*(?:FName\()?(?:TEXT\()?"(\w+)"', body)
            if found:
                animals.setdefault(found.group(1), body)

    for species, one, many in visitors:
        body = animals.get(species)
        if body is None:
            wrong.append("%s is no animal" % species)
            continue
        if not re.search(r"BehaviorRole\s*=\s*EQRWildlifeBehaviorRole::Predator", body):
            wrong.append("%s does not hunt" % species)
        walk = re.search(r"MoveSpeedWalk\s*=\s*([^;]+);", body)
        if not walk or re.match(r"0(\.0)?f?$", walk.group(1).strip()):
            wrong.append("%s cannot walk to the camp" % species)
        if one == many:
            wrong.append("%s has no plural" % species)

    shut = re.findall(r'PieceId=="(PL_\w+)"', rules)
    pieces = "\n".join(read("Private", n) for n in os.listdir(os.path.join(GAME, "Private")) if n.endswith(".cpp"))
    pieces += "\n".join(read("Public", n) for n in os.listdir(os.path.join(GAME, "Public")) if n.endswith(".h"))
    stores = os.path.exists(os.path.join(GAME, "Public", "QRFoodStoreRules.h"))   # backlog 3.4
    for piece in shut:
        if stores and '"%s"' % piece not in pieces:
            wrong.append("%s is no build piece" % piece)
    if sorted(shut) != ["PL_COLD_STORE_T1", "PL_SEALED_CRATE_T0", "PL_SEED_VAULT_T1"]:
        wrong.append("the crate, the cold store and the seed vault keep the smell in, found %s" % shut)

    if wrong:
        print("test_predators: FAILED")
        for w in wrong:
            print("  " + w)
        return 1
    print("test_predators: ok (%d hunters, %d closed stores)" % (len(visitors), len(shut)))
    return 0


if __name__ == "__main__":
    sys.exit(main())
