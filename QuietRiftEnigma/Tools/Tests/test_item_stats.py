#!/usr/bin/env python3
"""DT_ItemStats.csv: every item has sane numbers, and the game reads them all.

Run from anywhere:  python3 Tools/Tests/test_item_stats.py
"""
import csv
import glob
import io
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
PROJECT = os.path.dirname(os.path.dirname(HERE))
DATA = os.path.join(PROJECT, "Content", "QuietRift", "Data")
SOURCE = os.path.join(PROJECT, "Source")

# Ids that code or an old data row names on purpose without them being items.
NOT_ITEMS = {
    "CMP_REPAIR_KIT_BASIC", "MAT_FLINT", "MAT_WIRE", "MAT_METAL_PLATE", "MAT_SCRAP", "MAT_WOOD_LOG",
    "FOD_GENERIC", "ATT_8X", "ATT_16X", "EQP_HATCHET", "EQP_PICKAXE",
}
PREFIX = r"(?:MAT|CMP|CON|REF|FOD|MED|TOL|WPN|EQP|ARM|AMO|ATT|COS|RIG|PACK|RAW|KIT)"
GUNS = ("SMG", "CARBINE", "SNIPER", "SHOTGUN", "DMR", "PISTOL")
CARRY_KG = 38.0      # UQRInventoryComponent::BaseCarryWeightKg
LONGEST_HELD = 5     # cells; the longest rifle

fails = []


def check(ok, text):
    if not ok:
        fails.append(text)


def read(path):
    with io.open(path, encoding="utf-8-sig", errors="ignore") as f:
        return f.read()


def table(name):
    with io.open(os.path.join(DATA, name), encoding="utf-8-sig", newline="") as f:
        return list(csv.DictReader(f))


def number(row, key):
    text = row[key].strip()
    return float(text) if text else None


rows = table("DT_ItemStats.csv")
stats = {r["ItemId"]: r for r in rows}
check(len(stats) == len(rows), "an id has two rows")

# The columns the C++ asks for by name all exist.
catalog = read(os.path.join(SOURCE, "QRItems", "Private", "QRItemCatalog.cpp"))
block = catalog[catalog.index("StatColumns[StatCount] ="):]
wanted = re.findall(r'TEXT\("(\w+)"\)', block[:block.index("};")])
check(len(wanted) == 19, "StatColumns has %d names, expected 19" % len(wanted))
for col in wanted + ["ItemId", "Container", "Wear", "RepairWith"]:
    check(col in rows[0], "column %s is missing" % col)

# Every item the game knows has a row.
known = {r[next(iter(r))].strip() for r in table("DT_Items_Master.csv")}
used = set(known)
for r in table("DT_Recipes.csv"):
    used |= set(re.findall(r"\b%s_[A-Z0-9_]+\b" % PREFIX, " ".join(v or "" for v in r.values())))
used = {i for i in used if not i.startswith("RC_")}
for path in glob.glob(os.path.join(SOURCE, "**", "*.cpp"), recursive=True):
    used |= set(re.findall(r'TEXT\("(%s_[A-Z0-9_]*[A-Z0-9])"\)' % PREFIX, read(path)))
for item in sorted(used - NOT_ITEMS - set(stats)):
    # A prefix in code ("MAT_GLASSBARK") is only part of an id.
    if not any(s.startswith(item) for s in stats):
        check(False, "%s has no row" % item)

worn = {}
for item, r in stats.items():
    kg, litres, stack = number(r, "MassKg"), number(r, "VolumeL"), number(r, "Stack")
    w, h = number(r, "GridW"), number(r, "GridH")
    check(kg and kg > 0, "%s weighs nothing" % item)
    check(litres and litres > 0, "%s has no volume" % item)
    check(stack and stack >= 1 and stack == int(stack), "%s has a bad stack" % item)
    check(w and h and 1 <= w <= LONGEST_HELD and 1 <= h <= LONGEST_HELD, "%s has a bad footprint" % item)
    if item.startswith(("WPN_", "ARM_", "RIG_", "PACK_", "EQP_", "TOL_")):
        check(stack == 1, "%s is gear but stacks" % item)

    wear = number(r, "Durability")
    if wear is not None:
        check(wear > 0 and stack == 1, "%s wears out but stacks, or has no wear to lose" % item)
    if r["RepairWith"]:
        check(wear is not None, "%s can be mended but never wears" % item)
        check(r["RepairWith"] in stats and r["RepairWith"] != item, "%s is mended with %s" % (item, r["RepairWith"]))
        check((number(r, "RepairCount") or 0) >= 1, "%s: repair count" % item)
        check(1 <= (number(r, "RepairPct") or 0) <= 100, "%s: repair percent" % item)
        check(not any(g in item for g in GUNS), "%s is a gun: the cleaning kit mends it" % item)

    if r["Container"]:
        check(r["Container"] in ("ChestRig", "Backpack"), "%s: container %s" % (item, r["Container"]))
        check(number(r, "ContW") * number(r, "ContH") > w * h, "%s holds less than it takes up" % item)
        check(number(r, "ContKg") is not None and number(r, "ContL") is not None, "%s: no carry bonus" % item)
    if r["Wear"]:
        check(r["Wear"] in ("Helm", "Chest", "Legs"), "%s: worn on %s" % (item, r["Wear"]))
        check(0 <= number(r, "Protect") <= 0.5, "%s: protection" % item)
        worn.setdefault(r["Wear"], []).append(number(r, "Protect"))

    if number(r, "CalRaw") is not None:
        triple = (number(r, "CalRaw"), number(r, "CalCook"), number(r, "WaterML"))
        check(None not in triple, "%s: half a food row" % item)
        check(triple != (120, 220, 30), "%s has the values that mean 'no data'" % item)
        check(0 <= number(r, "RawRisk") <= 1 and number(r, "SpoilHours") > 0, "%s: risk or rot" % item)
        check(triple[1] >= triple[0] or "GRAIN_SACK" in item or "AROMA" in item or triple[0] < 60,
              "%s loses food value when cooked" % item)

check(sum(max(v) for v in worn.values()) <= 0.85, "the best full set stops too much")

# The first morning: four pocket cells and two hands, before any pack.
for item in ("MAT_BRANCH", "MAT_STONE_CHUNK", "MAT_FIBER_BUNDLE", "MAT_SPARKSTONE_SHARD", "MAT_BINDING_ROPE",
             "TOL_STONE_FLAKE", "EQP_CANTEEN", "MED_BANDAGE", "MED_SPLINT", "FOD_LANTERN_BERRY_RIPE"):
    check(stats[item]["GridW"] == stats[item]["GridH"] == "1", "%s needs more than one pocket cell" % item)
sling = stats["PACK_FIBER_SLING"]
for item in ("WPN_STONE_AXE", "TOL_STONE_PICK", "MAT_GLASSBARK_LOG"):
    check(max(int(stats[item]["GridW"]), int(stats[item]["GridH"])) <= int(sling["ContW"]), "%s does not fit the sling" % item)
check(float(stats["MAT_GLASSBARK_LOG"]["MassKg"]) * 3 < CARRY_KG, "three logs are more than a person carries")

# The sentence on the card: every item has one, short, without developers' words.
texts = {r["ItemId"]: r["Text"] for r in csv.DictReader(open(os.path.join(DATA, "DT_ItemText.csv"), encoding="utf-8-sig", newline=""))}
for item in stats:
    text = texts.get(item, "")
    check(8 <= len(text) <= 230, "%s: no text for its card, or one that is too long" % item)
    check(not re.search(r"\u2014|auto-seeded|[A-Z]{3,}_[A-Z]|\btier\b|x\d", text), "%s: a note for developers on the card: %s" % (item, text))
for item in texts:
    check(item in stats, "%s has a text but no numbers" % item)

if fails:
    print("%d problem(s):" % len(fails))
    for f in fails:
        print("  " + f)
    sys.exit(1)
print("item stats: %d rows, all %d items the game names are covered" % (len(stats), len(used - NOT_ITEMS)))
