#!/usr/bin/env python3
"""The locked rooms of the wrecks: every thing in them is a real item of the
tier the table says, and every room belongs to a wreck the world places.

Run from anywhere:  python3 Tools/Tests/test_wreck_loot.py
"""
import csv
import io
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
PROJECT = os.path.dirname(os.path.dirname(HERE))
DATA = os.path.join(PROJECT, "Content", "QuietRift", "Data")
CODE = os.path.join(PROJECT, "Source", "QuietRiftEnigma", "Private")

fails = []


def check(ok, text):
    if not ok:
        fails.append(text)


def read(*path):
    with io.open(os.path.join(*path), encoding="utf-8-sig") as f:
        return f.read()


def table(name):
    return {r["ItemId"]: r for r in csv.DictReader(io.StringIO(read(DATA, name)))}


rules = read(CODE, "QRWreckRules.h")
items, stats = table("DT_Items_Master.csv"), table("DT_ItemStats.csv")

rows = re.findall(r'\{"([A-Z]{3,4}_\w+)",(\d+),(\d+),(\d+)(?:,"(\w+)",(\d+))?\}', rules)
check(len(rows) > 100, "only %d loot rows found: did the table's form change?" % len(rows))
for item, tier, low, high, along, count in rows:
    check(item in stats, item + ": no row in DT_ItemStats")
    # Ship salvage and tools have no tier in the item table: those are ours.
    listed = items[item]["Tier"].strip() if item in items else ""
    if listed.isdigit():
        check(listed == tier, "%s: tier %s here, %s in DT_Items_Master" % (item, tier, listed))
    check(1 <= int(low) <= int(high), item + ": counts the wrong way round")
    if along:
        check(along in stats, along + ": the rounds for %s do not exist" % item)
    # A gun without rounds is a club.
    if item.startswith("WPN_"):
        check(along and int(count) > 0, item + ": lies there without a single round")

# Tools the doors ask for, and the cells a dead lock is fed with.
for tool in re.findall(r'"(TOL_\w+|MAT_\w+)",[\d.]+f?,', rules) + re.findall(r'Cells\[\]=\{([^}]*)\}', rules)[0].replace('"', "").split(","):
    check(tool.strip() in stats, tool.strip() + ": a door asks for it and it does not exist")

# Every wreck with rooms is one the world places and the maps can name.
places = read(CODE, "QRWorldGenSubsystem.cpp")
names = read(CODE, "QRCrashSiteActor.cpp")
sites = set(re.findall(r'\{"[A-Z_]+","(M\w+Crash_\w+|BoreEight|AbandonedCamp)","', rules))
check(len(sites) == 13, "rooms in %d places, expected 13" % len(sites))
for site in sites - {"BoreEight", "AbandonedCamp"}:
    check(site in places, site + ": no such wreck in the world generator")
    check('TEXT("%s")' % site in names, site + ": has no name")

# The things worn against the dangers.
gear = read(CODE, "QRExposureComponent.cpp")
for item, where in (("EQP_RESPIRATOR", "Helm"), ("EQP_SEALED_SUIT", "Chest"), ("EQP_THERMAL_UNDERLAYER", "Legs")):
    check('"%s"' % item in gear, item + ": the player's code does not know it")
    check(item in stats and stats[item]["Wear"] == where, "%s: is not worn as %s" % (item, where))

for text in fails:
    print("FAIL " + text)
print("wreck loot: %d rows in %d wrecks%s" % (len(rows), len(sites), "" if not fails else ", %d problems" % len(fails)))
sys.exit(1 if fails else 0)
