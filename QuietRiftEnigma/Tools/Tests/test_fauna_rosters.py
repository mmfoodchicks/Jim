#!/usr/bin/env python3
"""python3 Tools/Tests/test_fauna_rosters.py   (needs g++)

Which animal lives where: reads the tables in qr_seed_fauna_rules.py and runs
them through the streamer's own dice (Public/Wildlife/QRFaunaCells.h). Checks
the bible biomes of the twelve animals added on 2026-12-22, that the older
animals did not get rarer for them, and that a player never meets more than
the live animal cap allows.
"""

import os
import re
import subprocess
import sys
import tempfile
import types

HERE = os.path.dirname(os.path.abspath(__file__))
PROJECT = os.path.normpath(os.path.join(HERE, "..", ".."))
GAME = os.path.join(PROJECT, "Source", "QuietRiftEnigma")
SCRIPT = os.path.join(PROJECT, "Tools", "EditorScripts", "qr_seed_fauna_rules.py")

# Bestiary BiomeTags that exist in worldgen, bible group size (None: the
# bible gives none) and B_depth lower bound.
BIBLE = {
    "PebbleSkitter":        (["BasaltShelf", "HighRims"], (6, 18), 0.00),
    "GleamLarver":          (["WetBasins", "MeltlineEdges"], None, 0.10),
    "BasinTreader":         (["ColdBasins", "WindPlains"], (2, 6), 0.20),
    "MilkbladderHerdling":  (["MeltlineEdges", "WindPlains"], (4, 10), 0.05),
    "BoneLantern":          (["BasaltShelf", "WindPlains", "MeltlineEdges", "CraterFloors", "WetBasins", "ShallowFens",
                              "ThermalCracks", "GlassDunes", "MossFields", "MagneticRidges", "HighRims", "ColdBasins",
                              "CanyonWebs", "RidgeShadows"], None, 0.00),
    "LatchfinMite":         (["WetBasins"], None, 0.00),
    "Crackrunner":          (["ThermalCracks", "BasaltShelf"], None, 0.10),
    "TetherbackPackgrazer": (["BasaltShelf", "CraterFloors"], None, 0.20),
    "NeedleMaw":            (["MossFields", "ColdBasins"], None, 0.05),
    "DriftStalker":         (["WindPlains", "GlassDunes"], None, 0.25),
    # The bible counts jaws, 10 to 40; one actor is a chain of sixteen and
    # three of them already kill, so its groups are ours.
    "GlassjawCluster":      (["ThermalCracks"], None, 0.20),
    "SiltHounds":           (["WetBasins", "ShallowFens"], (3, 7), 0.15),
}

# Weight totals before the twelve came: (species, weight, average group).
BEFORE = {
    "BasaltShelf":    [("ShardbackGrazer", 4.0, 3.5), ("RidgebackGrazer", 3.0, 3.0), ("AshbackBoar", 2.0, 2.0), ("FogleechSwarm", 1.0, 1.0)],
    "WindPlains":     [("RidgebackGrazer", 5.0, 5.5), ("GlasshornRunner", 4.0, 4.0), ("ShardbackGrazer", 2.0, 2.0)],
    "MeltlineEdges":  [("AshbackBoar", 3.0, 2.0), ("ShardbackGrazer", 2.0, 1.5), ("FogleechSwarm", 2.0, 1.0), ("HookjawStalker", 0.8, 1.0)],
    "CraterFloors":   [("AshbackBoar", 3.0, 2.0), ("SiltStrider", 2.0, 1.5)],
    "WetBasins":      [("ShellmawAmbusher", 2.5, 1.5), ("AshbackBoar", 2.0, 1.5), ("NestweaverDrifter", 1.5, 1.0)],
    "ThermalCracks":  [("HookjawStalker", 2.0, 1.0), ("RidgeCourser", 2.5, 1.5), ("ThornhideDray", 1.5, 1.0)],
    "RidgeShadows":   [("IronstagStalker", 2.0, 1.0), ("PillarbackHauler", 1.5, 1.0), ("RidgeCourser", 2.5, 1.5)],
    "MagneticRidges": [("VaultbackDray", 2.0, 1.0), ("PillarbackHauler", 2.0, 1.0), ("RidgeCourser", 1.5, 1.5)],
    "HighRims":       [("IronstagStalker", 2.5, 1.5), ("ThornhideDray", 2.0, 1.0), ("VaneRippers", 1.5, 1.5)],
}

failed = []


def check(ok, text):
    if not ok:
        failed.append(text)
        print("FAIL  " + text)
    return ok


def read(*parts):
    with open(os.path.join(*parts), encoding="utf-8") as f:
        return f.read()


def tables():
    sys.modules.setdefault("unreal", types.ModuleType("unreal"))
    ns = {"__name__": "qr_seed_fauna_rules"}
    exec(compile(read(SCRIPT), SCRIPT, "exec"), ns)
    return ns


def number(text, name):
    m = re.search(r"\b" + name + r"\s*=\s*([\d.]+)f?\s*;", text)
    if not check(m is not None, "cannot find {} in the streamer".format(name)):
        return 0.0
    return float(m.group(1))


def main():
    ns = tables()
    rosters, density, wildlife = ns["ROSTERS"], ns["DENSITY"], ns["WILDLIFE"]
    header = read(GAME, "Public", "QRFaunaStreamer.h")
    per_km2, cap = number(header, "FaunaPerKm2"), int(number(header, "MaxLive"))
    appear, leave = number(header, "AppearRangeM"), number(header, "LeaveRangeM")
    group_max = int(re.search(r"ClampMax = \"(\d+)\"\)\)\s*int32 MaxGroupSize", read(GAME, "Public", "QRFaunaSpawnRule.h")).group(1))

    # ── The tables themselves ──
    for key, path in wildlife.items():
        check(path == "/Script/QuietRiftEnigma.QRWildlife_" + key, "class path of " + key)
        check(os.path.isfile(os.path.join(GAME, "Public", "Wildlife", "QRWildlife_{}.h".format(key))), "no class header for " + key)
    pools = read(GAME, "Private", "QRWorldGenSubsystem.cpp")
    pools = pools[pools.index("::PopulateDefaultBandPools()\n{"):]
    worldgen = set(re.findall(r'TEXT\("(\w+)"\)', pools[:pools.index("\n}")]))
    check(len(worldgen) == 14, "worldgen has {} biomes, this test knows 14".format(len(worldgen)))
    for biome in sorted(worldgen):
        check(biome in rosters, "worldgen biome {} has no roster of its own".format(biome))
    check(set(density) <= set(rosters), "DENSITY names a biome without a roster")

    for biome, roster in rosters.items():
        keys = [e[0] for e in roster]
        check(len(keys) == len(set(keys)), "{} lists a species twice".format(biome))
        for key, weight, low, high, hunter, *depth in roster:
            where = "{} in {}".format(key, biome)
            check(key in wildlife, where + " has no class")
            check(weight > 0 and 1 <= low <= high <= group_max, where + ": bad weight or group")
            if key not in BIBLE:
                continue
            _biomes, group, rim = BIBLE[key]
            check((depth[0] if depth else 0.0) == rim, where + ": depth is not the bible's")
            role = re.search(r"BehaviorRole\s*=\s*EQRWildlifeBehaviorRole::(\w+)",
                             read(GAME, "Private", "Wildlife", "QRWildlife_{}.cpp".format(key))).group(1)
            check(hunter == (role == "Predator"), where + ": predator flag does not match the class")
            if group:
                check(low == group[0] and high <= group[1], where + ": group is not the bible's")
    for key, (biomes, _group, _rim) in BIBLE.items():
        for biome in biomes:
            check(any(e[0] == key for e in rosters[biome]), "{} is missing in its bible biome {}".format(key, biome))

    # ── Through the real dice ──
    # One line per biome: its density, then its entries.
    feed = []
    for biome in sorted(worldgen):
        roster = rosters[biome]
        feed.append("{} {} {}".format(biome, density.get(biome, 1.0), len(roster)))
        feed += ["{} {} {} {} {}".format(e[0], e[1], e[2], e[3], int(e[4])) for e in roster]
    with tempfile.TemporaryDirectory(prefix="qr_fauna_") as tmp:
        cpp, exe = os.path.join(tmp, "roll.cpp"), os.path.join(tmp, "roll")
        with open(cpp, "w", encoding="utf-8") as f:
            f.write(HARNESS)
        subprocess.run(["g++", "-std=c++20", "-O2", "-Wall", "-Wextra", "-Werror",
                        "-I", os.path.join(GAME, "Public", "Wildlife"), cpp, "-o", exe], check=True)
        out = subprocess.run([exe, str(per_km2), str(appear), str(leave)], input="\n".join(feed) + "\n",
                             capture_output=True, text=True, check=True).stdout

    heads, groups, crowd = {}, {}, {}
    for line in out.splitlines():
        kind, biome, *rest = line.split()
        if kind == "S":
            heads[biome, rest[0]] = (float(rest[1]), float(rest[2]))
            groups[biome, rest[0]] = (float(rest[3]), float(rest[4]))
        else:
            crowd[biome] = [float(x) for x in rest]   # mean near, mean kept, worst near, worst kept

    cell = 0.384 * 0.384
    for biome, old in BEFORE.items():
        total = sum(w for _k, w, _g in old)
        hunters = {e[0]: e[4] for e in rosters[biome]}
        for key, weight, size in old:
            chance = min(per_km2 * cell / 3 / size * (0.2 if hunters[key] else 1.0), 0.95)
            was = 3 * weight / total * chance * size / cell
            check(heads[biome, key][0] > was * 0.93,
                  "{} got rarer in {}: {:.2f} heads per km2, was {:.2f}".format(key, biome, heads[biome, key][0], was))

    print("groups per km2, day / night (at a depth where the animal lives)")
    for key, (biomes, _group, _rim) in BIBLE.items():
        seen = []
        for biome in sorted(worldgen):
            if (biome, key) in groups:
                day, night = groups[biome, key]
                seen.append("{} {:.2f}/{:.2f}".format(biome, day, night))
                if biome in biomes:
                    check(0.12 <= day <= 2.0, "{} in {}: {:.2f} groups per km2 by day".format(key, biome, day))
        print("  {:<21}{}".format(key, ", ".join(seen)))

    print("live animals round one player at night: mean set up / mean kept, worst of 4000 spots (cap {})".format(cap))
    for biome in sorted(worldgen):
        near, kept, worst_near, worst_kept = crowd[biome]
        print("  {:<15}{:5.1f} {:5.1f}   {:3.0f} {:3.0f}".format(biome, near, kept, worst_near, worst_kept))
        check(kept < cap * 0.5, "{}: {:.0f} animals round one player leave no room under the cap of {}".format(biome, kept, cap))
        check(worst_near <= cap, "{}: the fullest spot wants {:.0f} animals, the cap is {}".format(biome, worst_near, cap))
    streamer = read(GAME, "Private", "QRFaunaStreamer.cpp")
    check("LiveAnimals + Queue.Num() + Alive > MaxLive" in streamer, "the streamer no longer checks the cap before it sets up a herd")

    if failed:
        print("{} problem(s)".format(len(failed)))
        return 1
    print("fauna rosters passed")
    return 0


HARNESS = r'''
#include "QRFaunaCells.h"
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <string>
#include <vector>
using namespace QRFaunaCells;
int main(int, char** Arg)
{
	const double PerKm2 = std::atof(Arg[1]), Appear = std::atof(Arg[2]), Leave = std::atof(Arg[3]);
	const double Side = 384.0, Km2 = Side * Side * 1.0e-6;   // three worldgen cells of 128 m
	std::string Biome; double Dense; int N;
	while (std::cin >> Biome >> Dense >> N)
	{
		std::vector<std::string> Name(N); std::vector<FEntry> E(N);
		for (int I = 0; I < N; ++I)
		{
			int Hunter;
			std::cin >> Name[I] >> E[I].Weight >> E[I].MinGroup >> E[I].MaxGroup >> Hunter;
			E[I].bPredator = Hunter != 0;
		}
		const double PerSlot = PerKm2 * Km2 * Dense / Slots;
		// Averages over a whole country of this one biome.
		const int Span = 260;
		std::vector<double> Heads(2 * N), Groups(2 * N);
		std::vector<int> Held(Span * Span);
		for (int X = 0; X < Span; ++X) for (int Y = 0; Y < Span; ++Y) for (int S = 0; S < Slots; ++S) for (int Night = 0; Night < 2; ++Night)
		{
			const FGroup G = Roll(20571222, X, Y, S, E.data(), N, PerSlot, 0.25, Night != 0);
			if (G.Entry < 0) continue;
			Heads[Night * N + G.Entry] += G.Size;
			Groups[Night * N + G.Entry] += 1.0;
			if (Night) Held[X * Span + Y] += G.Size;
		}
		const double Area = Span * Span * Km2;
		for (int I = 0; I < N; ++I)
			std::cout << "S " << Biome << ' ' << Name[I] << ' ' << Heads[I] / Area << ' ' << Heads[N + I] / Area
				<< ' ' << Groups[I] / Area << ' ' << Groups[N + I] / Area << '\n';
		// What one player standing somewhere has around: territories whose
		// middle is in range, and all that may still be kept from before.
		double Near = 0, Kept = 0; int WorstNear = 0, WorstKept = 0; const int Spots = 4000;
		for (int P = 0; P < Spots; ++P)
		{
			const double PX = (8 + Unit(Key(7, P, 0, 0, 1)) * (Span - 16)) * Side, PY = (8 + Unit(Key(7, P, 0, 0, 2)) * (Span - 16)) * Side;
			int A = 0, B = 0;
			for (int X = int(PX / Side) - 4; X <= int(PX / Side) + 4; ++X) for (int Y = int(PY / Side) - 4; Y <= int(PY / Side) + 4; ++Y)
			{
				const double D = std::hypot((X + 0.5) * Side - PX, (Y + 0.5) * Side - PY);
				if (D <= Appear) A += Held[X * Span + Y];
				if (D <= Leave) B += Held[X * Span + Y];
			}
			Near += A; Kept += B;
			if (A > WorstNear) WorstNear = A;
			if (B > WorstKept) WorstKept = B;
		}
		std::cout << "C " << Biome << ' ' << Near / Spots << ' ' << Kept / Spots << ' ' << WorstNear << ' ' << WorstKept << '\n';
	}
	return 0;
}
'''

if __name__ == "__main__":
    sys.exit(main())
