"""Checks the prologue data tables against the row structs, each other and
PROLOGUE_DESIGN.md. Plain Python, no Unreal.

Run from QuietRiftEnigma:  python3 Tools/Tests/test_prologue_data.py
"""
import csv
import os
import re
import sys

ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))
DATA = os.path.join(ROOT, "Content", "QuietRift", "Data", "Prologue")
TYPES = os.path.join(ROOT, "Source", "QuietRiftEnigma", "Public", "Prologue", "QRPrologueTypes.h")
CHARACTER = os.path.join(ROOT, "Source", "QuietRiftEnigma", "Public", "QRCharacter.h")
DESIGN = os.path.join(ROOT, "..", "PROLOGUE_DESIGN.md")

COLUMNS = {
    "DT_PrologueCues": "---,Bus,Speaker,Subtitle,Sound,SoundB,FallbackSeconds,VolumeDb,bLoop,bDuckOthers,bAttachToSource",
    "DT_PrologueBeats": "---,Sequence,Time,Action,Target,A,B,C,Param",
    "DT_PrologueAssessment": "---,Order,DisplayName,Check,ParamA,ParamB,ParamC,IntroCue,IntroCue2,PassCue,FailCue,HintCue,Prompt,HintAfterSeconds,SkipAfterSeconds,bStrictOrder",
    "DT_ProloguePassengers": "---,DisplayName,Role,SpawnTag,Mesh,Tint,Scale,StartNodeId,RepeatNodeId,PostNodeId,AutoTalkOnState,bHideOnPost,CradleId",
    "DT_PrologueShots": "---,StartTime,EndTime,Mode,KeyTrack,FocalLengthMM,Aperture,bExteriorOptional,Stage,Note",
    "DT_PrologueCameraKeys": "---,Track,Time,Location,Rotation,FOV,Interp",
    "DT_PrologueDebris": "---,Group,SpawnTime,Kind,Mesh,SkelMesh,Pose,Location,Rotation,Velocity,AngularVelocityDeg,Scale,Count,Spread,LifeSeconds,bGraphic,Stage",
    "DT_PrologueDialogue_Authoring": "NodeId,Line,Speaker,Text,NextNodeId",
}

# (sequence, cue) -> the second the design puts it at (§6 and §7).
DESIGN_TIMES = {
    ("Pod", "OKA_POD_01"): 0.5, ("Pod", "OKA_POD_02"): 1.5, ("Pod", "OKA_POD_03"): 3.0,
    ("Pod", "ORA_POD_01"): 6.0, ("Pod", "ORA_POD_02"): 8.0, ("Pod", "ORA_POD_03"): 10.5,
    ("Pod", "ORA_DESPIN_01"): 14.0, ("Pod", "ORA_DESPIN_02"): 17.5, ("Pod", "ORA_ALM_01"): 33.0,
    ("Pod", "SFX_GeneralAlarm"): 33.0, ("Pod", "ORA_ALM_02"): 35.0, ("Pod", "ORA_ALM_03"): 38.0,
    ("Pod", "OKA_POD_04"): 42.0, ("Pod", "REY_POD_01"): 46.0, ("Pod", "ORA_ALM_04"): 50.0,
    ("Pod", "PLY_NO_01"): 54.0, ("Pod", "PLY_NO_02"): 55.6, ("Pod", "SFX_SubThump"): 56.2,
    ("Fall", "ORA_FALL_02"): 6.5, ("Fall", "ORA_FALL_03"): 19.0, ("Fall", "ORA_FALL_04"): 21.5,
    ("Fall", "ORA_FALL_05"): 26.0, ("Fall", "ORA_FALL_06"): 28.0, ("Fall", "ORA_FALL_07"): 32.5,
    ("Fall", "POD_01"): 44.5, ("Fall", "POD_02"): 47.0, ("Fall", "POD_03"): 51.0, ("Fall", "POD_04"): 65.0,
    ("Fall", "POD_05"): 73.0, ("Fall", "POD_06"): 82.5, ("Fall", "POD_07"): 85.5, ("Fall", "POD_08"): 87.5,
    ("Fall", "WAKE_TINNITUS"): 97.5,
}
SEQUENCE_END = {"Pod": 60.0, "Fall": 99.0}
VOICE_BUSES = ("VO", "PA", "Intercom", "PlayerVO")
STATION_ORDER = ["Baseline", "SprintTime", "JumpGap", "Vault", "CrouchDuct", "LeanRead", "LockerIssue",
                 "OpenInventory", "EatDrink", "FiringLane", "StrikePad", "OpenCodex", "OpenPause", "SignOff"]
STRICT = [True] * 6 + [False] * 7 + [True]

errors = []
notes = []


def fail(message):
    errors.append(message)


def load(name):
    path = os.path.join(DATA, name + ".csv")
    with open(path, newline="", encoding="utf-8") as handle:
        rows = list(csv.reader(handle))
    head = rows[0]
    if ",".join(head) != COLUMNS[name]:
        fail("%s: header is %s" % (name, ",".join(head)))
    out = []
    for number, row in enumerate(rows[1:], 2):
        if len(row) != len(head):
            fail("%s line %d: %d cells, header has %d" % (name, number, len(row), len(head)))
            continue
        out.append(dict(zip(head, row)))
    return out


def enums():
    text = open(TYPES, encoding="utf-8").read()
    found = {}
    for name, body in re.findall(r"enum class (\w+)\s*:\s*uint8\s*\{([^}]*)\}", text):
        found[name] = [part.strip() for part in body.split(",") if part.strip()]
    return found


def unique(name, rows, key="---"):
    seen = set()
    for row in rows:
        if not re.fullmatch(r"[A-Za-z0-9_]+", row[key]):
            fail("%s: bad row name %r" % (name, row[key]))
        if row[key] in seen:
            fail("%s: duplicate row %s" % (name, row[key]))
        seen.add(row[key])
    return seen


def cue_seconds(row):
    fallback = float(row["FallbackSeconds"])
    return fallback if fallback > 0 else 0.9 + 0.06 * len(row["Subtitle"])


def asset_on_disk(path):
    """/Game/Pack/X.X -> Content/Pack/X.uasset exists."""
    package = path.split(".")[0]
    if not package.startswith("/Game/"):
        return package.startswith("/Engine/")
    return os.path.isfile(os.path.join(ROOT, "Content", package[len("/Game/"):] + ".uasset"))


def vector(text):
    return [float(v) for v in re.findall(r"=(-?[0-9.]+)", text)]


def main():
    E = enums()
    cues = load("DT_PrologueCues")
    beats = load("DT_PrologueBeats")
    stations = load("DT_PrologueAssessment")
    passengers = load("DT_ProloguePassengers")
    shots = load("DT_PrologueShots")
    keys = load("DT_PrologueCameraKeys")
    debris = load("DT_PrologueDebris")
    dialogue = load("DT_PrologueDialogue_Authoring")

    # ── Cues ──
    cue_ids = unique("cues", cues)
    cue_by_id = {row["---"]: row for row in cues}
    passenger_ids = unique("passengers", passengers)
    for row in cues:
        rid = row["---"]
        if row["Bus"] not in E["EQRCueBus"]:
            fail("cue %s: bus %s" % (rid, row["Bus"]))
        if row["Speaker"] not in passenger_ids | {"ORA", "POD", "PLAYER", "None"}:
            fail("cue %s: speaker %s" % (rid, row["Speaker"]))
        if '"' in row["Subtitle"]:
            fail("cue %s: double quote in the line" % rid)
        if row["Speaker"] == "None" and row["Subtitle"] and not re.fullmatch(r"\[[^\]]+\]", row["Subtitle"]):
            fail("cue %s: a line with no speaker must be a [caption]" % rid)
        for column in ("bLoop", "bDuckOthers", "bAttachToSource"):
            if row[column] not in ("True", "False"):
                fail("cue %s: %s = %s" % (rid, column, row[column]))
        for column in ("Sound", "SoundB"):
            sound = row[column]
            if not sound:
                continue
            package, _, leaf = sound.partition(".")
            if package.rsplit("/", 1)[-1] != leaf:
                fail("cue %s: %s is not Package.Asset" % (rid, column))
            if sound.startswith("/Game/QuietRift/Audio/Prologue/"):
                folder = package.split("/")[5]
                wanted = {"VO": "VO_", "SFX": "SFX_", "Amb": "AMB_", "Music": "MUS_"}.get(folder)
                if wanted is None or not leaf.startswith(wanted):
                    fail("cue %s: %s breaks the folder / name rule" % (rid, sound))
            elif not asset_on_disk(sound):
                fail("cue %s: %s is not in the repo" % (rid, sound))
        if row["Bus"] in VOICE_BUSES and row["Speaker"] != "PLAYER" and row["Sound"] and not row["Sound"].endswith("VO_%s.VO_%s" % (rid, rid)):
            fail("cue %s: voice asset must be VO_%s" % (rid, rid))
        if row["bLoop"] == "True" and float(row["FallbackSeconds"]) <= 0:
            fail("cue %s: a loop needs FallbackSeconds" % rid)
        if not row["Subtitle"] and not row["Sound"]:
            fail("cue %s: neither text nor sound" % rid)

    # Every cue the design names must exist.
    design = open(DESIGN, encoding="utf-8").read()
    for name in sorted(set(re.findall(r"`((?:REY|ORA|OKA|POD|PLY)_[A-Z0-9_]+)`", design))):
        if name.endswith("_") or name in cue_ids or re.search(r"_(L[0-9]+|End)$", name):
            continue
        if any(node["NodeId"] == name for node in dialogue):
            continue
        fail("design names cue %s, the table has no such row" % name)

    # ── Beats ──
    unique("beats", beats)
    used_cues = set()
    groups_spawned = set()
    last = {}
    voice_busy = {}
    for row in beats:
        rid, seq, act, param = row["---"], row["Sequence"], row["Action"], row["Param"]
        t = float(row["Time"])
        if seq not in ("Pod", "Fall"):
            fail("beat %s: sequence %s" % (rid, seq))
            continue
        if act not in E["EQRBeatAction"]:
            fail("beat %s: action %s" % (rid, act))
        if t < last.get(seq, 0.0):
            fail("beat %s: out of time order" % rid)
        last[seq] = t
        if t < 0 or t > SEQUENCE_END[seq]:
            fail("beat %s: time %.1f outside 0..%.0f" % (rid, t, SEQUENCE_END[seq]))
        if act == "PlayCue":
            if param not in cue_ids:
                fail("beat %s: unknown cue %s" % (rid, param))
                continue
            used_cues.add(param)
            cue = cue_by_id[param]
            wanted = DESIGN_TIMES.get((seq, param))
            if wanted is not None and abs(wanted - t) > 1e-6:
                fail("beat %s: %s at %.1f, design says %.1f" % (rid, param, t, wanted))
            if cue["Bus"] in VOICE_BUSES and cue["bLoop"] == "False":
                slot = (seq, cue["Bus"])
                if t < voice_busy.get(slot, (0.0, ""))[0] - 1e-6:
                    fail("beat %s: %s starts at %.1f while %s is still speaking on %s (until %.1f)"
                         % (rid, param, t, voice_busy[slot][1], cue["Bus"], voice_busy[slot][0]))
                voice_busy[slot] = (t + cue_seconds(cue), param)
        elif act == "StopBus":
            if param.startswith("Cue:"):
                if param[4:] not in cue_ids:
                    fail("beat %s: stops unknown cue %s" % (rid, param))
            elif param not in E["EQRCueBus"]:
                fail("beat %s: stops unknown bus %s" % (rid, param))
        elif act == "LowPass" and param not in E["EQRCueBus"]:
            fail("beat %s: low-pass on unknown bus %s" % (rid, param))
        elif act == "SetLights" and param not in E["EQRShipLightState"]:
            fail("beat %s: lights %s" % (rid, param))
        elif act == "WindowState" and param not in ("Intact", "Cracked", "Gone"):
            fail("beat %s: window state %s" % (rid, param))
        elif act == "SpawnDebris":
            groups_spawned.add(param)
        elif act == "Stage" and param not in ("Space", "NightSide", "Descent", "Black"):
            fail("beat %s: stage %s" % (rid, param))
    for (seq, cue), wanted in DESIGN_TIMES.items():
        if not any(b["Sequence"] == seq and b["Action"] == "PlayCue" and b["Param"] == cue for b in beats):
            fail("%s sequence never plays %s (design: %.1f s)" % (seq, cue, wanted))
    marks = {b["---"]: (b["Sequence"], float(b["Time"])) for b in beats if b["Action"] == "Mark"}
    for mark, want in (("POD_Impact", ("Pod", 56.2)), ("POD_End", ("Pod", 60.0)),
                       ("FALL_Bridge", ("Fall", 92.0)), ("FALL_End", ("Fall", 99.0))):
        if marks.get(mark) != want:
            fail("mark %s should be %s at %.1f" % (mark, want[0], want[1]))
    brace = [float(b["Time"]) for b in beats if b["Param"] == "ORA_ALM_04"]
    alarm = [float(b["Time"]) for b in beats if b["Action"] == "SetLights" and b["Param"] == "Alarm"]
    if not alarm or alarm[0] != 33.0 or not brace:
        fail("the lights must go red at 33.0")
    # Nothing may sound in the 1.5 s of silence after the cut to black.
    for b in beats:
        if b["Sequence"] == "Fall" and b["Action"] == "PlayCue" and 92.0 <= float(b["Time"]) < 93.5:
            fail("beat %s breaks the silence after the cut (92.0-93.5)" % b["---"])

    # ── Assessment ──
    unique("stations", stations)
    if [s["---"] for s in stations] != ["S%02d" % n for n in range(1, 15)]:
        fail("stations must be S01..S14 in order")
    if [s["Check"] for s in stations] != STATION_ORDER:
        fail("station checks are not one each, in the design's order")
    actions = set(re.findall(r"UInputAction>\s+(\w+)Action;", open(CHARACTER, encoding="utf-8").read()))
    for index, row in enumerate(stations):
        rid = row["---"]
        if int(row["Order"]) != index + 1:
            fail("station %s: Order %s" % (rid, row["Order"]))
        if (row["bStrictOrder"] == "True") != STRICT[index]:
            fail("station %s: bStrictOrder %s" % (rid, row["bStrictOrder"]))
        for column in ("IntroCue", "IntroCue2", "PassCue", "FailCue", "HintCue"):
            if row[column]:
                used_cues.add(row[column])
                if row[column] not in cue_ids:
                    fail("station %s: %s = %s is not a cue" % (rid, column, row[column]))
        if not row["PassCue"]:
            fail("station %s: no PassCue" % rid)
        tokens = re.findall(r"\{key:([^}]*)\}", row["Prompt"])
        if not tokens:
            fail("station %s: the prompt names no key" % rid)
        for token in tokens:
            if token not in actions and not re.fullmatch(r"Hotbar[1-9]", token):
                fail("station %s: {key:%s} is not an input action on the character" % (rid, token))
        if not 0 < float(row["HintAfterSeconds"]) < float(row["SkipAfterSeconds"]):
            fail("station %s: hint must come before the skip offer" % rid)
    params = {s["---"]: (float(s["ParamA"]), float(s["ParamB"])) for s in stations}
    for rid, want in (("S01", (6, 0.4)), ("S02", (20, 4.5)), ("S03", (180, 120)), ("S04", (110, 0)),
                      ("S05", (120, 6)), ("S06", (0.5, 0)), ("S10", (5, 8)), ("S11", (3, 0))):
        if params.get(rid) != want:
            fail("station %s: params %s, design says %s" % (rid, params.get(rid), want))

    # ── Dialogue ──
    nodes = {}
    for row in dialogue:
        nodes.setdefault(row["NodeId"], []).append(row)
        if '"' in row["Text"]:
            fail("dialogue %s: double quote in the line" % row["NodeId"])
        if len(row["Text"]) > 190:
            fail("dialogue %s line %s: %d characters will not fit two subtitle rows" % (row["NodeId"], row["Line"], len(row["Text"])))
    for node, lines in nodes.items():
        if [int(l["Line"]) for l in lines] != list(range(1, len(lines) + 1)):
            fail("dialogue %s: lines are not 1..n in order" % node)
        if len({l["NextNodeId"] for l in lines}) != 1:
            fail("dialogue %s: lines disagree on NextNodeId" % node)
        follow = lines[0]["NextNodeId"]
        if follow and follow not in nodes:
            fail("dialogue %s: next node %s does not exist" % (node, follow))
        seen, walk = {node}, follow
        while walk:
            if walk in seen:
                fail("dialogue %s: the chain loops at %s" % (node, walk))
                break
            seen.add(walk)
            walk = nodes[walk][0]["NextNodeId"] if walk in nodes else ""
    for name in sorted(set(re.findall(r"`([A-Z]{3}_(?:MB_)?(?:0[0-9]|REPEAT|POST|TALK))`", design))):
        if name not in nodes and name not in cue_ids:
            fail("design names dialogue node %s, the table has none" % name)

    # ── Passengers ──
    for row in passengers:
        rid = row["---"]
        if row["SpawnTag"] != "PRO_NPC_" + rid:
            fail("passenger %s: SpawnTag %s" % (rid, row["SpawnTag"]))
        for column in ("StartNodeId", "RepeatNodeId", "PostNodeId"):
            if row[column] != "None" and row[column] not in nodes:
                fail("passenger %s: %s = %s is not a dialogue node" % (rid, column, row[column]))
        if row["AutoTalkOnState"] not in E["EQRPrologueState"]:
            fail("passenger %s: AutoTalkOnState %s" % (rid, row["AutoTalkOnState"]))
        if not asset_on_disk(row["Mesh"]):
            fail("passenger %s: mesh %s is not in the repo" % (rid, row["Mesh"]))
        if len(vector(row["Tint"])) != 4:
            fail("passenger %s: Tint %s" % (rid, row["Tint"]))
    if len(passengers) != 11:
        fail("expected 11 passengers, found %d" % len(passengers))
    cradles = [p["CradleId"] for p in passengers if p["CradleId"]]
    if len(cradles) != len(set(cradles)) or "614" in cradles:
        fail("cradle ids must be unique and 614 is the player's")
    referenced = {p[c] for p in passengers for c in ("StartNodeId", "RepeatNodeId", "PostNodeId")}
    reachable = set()
    for start in referenced | {"OKA_MB_03"}:
        while start in nodes and start not in reachable:
            reachable.add(start)
            start = nodes[start][0]["NextNodeId"]
    for node in nodes:
        if node not in reachable:
            fail("dialogue %s is never reached" % node)

    # ── Shots and camera keys ──
    unique("shots", shots)
    unique("keys", keys)
    clock = 0.0
    tracks = {}
    for row in keys:
        if row["Interp"] not in E["EQRCineInterp"]:
            fail("key %s: interp %s" % (row["---"], row["Interp"]))
        if len(vector(row["Location"])) != 3 or len(vector(row["Rotation"])) != 3:
            fail("key %s: bad vector" % row["---"])
        tracks.setdefault(row["Track"], []).append(float(row["Time"]))
    for row in shots:
        rid = row["---"]
        start, end = float(row["StartTime"]), float(row["EndTime"])
        if abs(start - clock) > 1e-6 or end <= start:
            fail("shot %s: %.1f-%.1f leaves a gap or overlap" % (rid, start, end))
        clock = end
        if row["Mode"] not in E["EQRCineCameraMode"]:
            fail("shot %s: mode %s" % (rid, row["Mode"]))
        if row["Stage"] not in ("Space", "Descent", "Black"):
            fail("shot %s: stage %s" % (rid, row["Stage"]))
        if (row["Mode"] == "Exterior") != (row["bExteriorOptional"] == "True"):
            fail("shot %s: every exterior shot needs the POV fallback flag" % rid)
        if row["Mode"] == "Black":
            continue
        times = tracks.get(row["KeyTrack"])
        if not times:
            fail("shot %s: key track %s has no keys" % (rid, row["KeyTrack"]))
        elif times != sorted(times) or times[0] > start + 1e-6 or times[-1] < end - 1e-6:
            fail("shot %s: keys on %s do not cover %.1f-%.1f in order" % (rid, row["KeyTrack"], start, end))
    if abs(clock - 99.0) > 1e-6 or [s["---"] for s in shots] != ["F%02d" % n for n in range(1, 13)]:
        fail("shots must be F01..F12 covering 0-99 s")

    # ── Debris ──
    unique("debris", debris)
    tally = {}
    for row in debris:
        rid = row["---"]
        if row["Kind"] not in E["EQRDebrisKind"]:
            fail("debris %s: kind %s" % (rid, row["Kind"]))
        if row["Group"] not in groups_spawned:
            fail("debris %s: no SpawnDebris beat for group %s" % (rid, row["Group"]))
        for column in ("Location", "Rotation", "Velocity", "AngularVelocityDeg"):
            if len(vector(row[column])) != 3:
                fail("debris %s: %s" % (rid, column))
        count = int(row["Count"])
        tally[(row["Group"], row["Kind"])] = tally.get((row["Group"], row["Kind"]), 0) + count
        if row["Kind"] == "Body":
            x, y, z = vector(row["Location"])
            if row["bGraphic"] != "True":
                fail("debris %s: a body must be bGraphic" % rid)
            if (x * x + y * y + z * z) ** 0.5 < 4000:
                fail("debris %s: a body closer than 40 m" % rid)
            for column in ("SkelMesh", "Pose"):
                if not asset_on_disk(row[column]):
                    fail("debris %s: %s is not in the repo" % (rid, row[column]))
        elif row["bGraphic"] == "True":
            fail("debris %s: only bodies are graphic" % rid)
        mesh = row["Mesh"]
        if mesh and not mesh.startswith(("/Game/Meshes/Prologue/SM_PRO_", "/Engine/BasicShapes/")):
            fail("debris %s: mesh %s is neither prologue art nor an engine shape" % (rid, mesh))
    for group in groups_spawned:
        if not any(row["Group"] == group for row in debris):
            fail("SpawnDebris group %s has no rows" % group)
    for key, want in ((("F02_Field", "HullPanel"), 14), (("F02_Field", "Truss"), 3), (("F02_Field", "Cradle"), 6),
                      (("F02_Field", "CargoLander"), 1), (("F02_Field", "Tote"), 1), (("F02_Field", "Cluster"), 40),
                      (("F02_Field", "Body"), 5), (("F04_Pods", "Pod"), 49), (("F01_Forward", "ShipHalf"), 1)):
        if tally.get(key) != want:
            fail("debris budget %s/%s: %s, design says %d" % (key[0], key[1], tally.get(key), want))

    spare = sorted(cue_ids - used_cues)
    notes.append("%d cues, %d beats, %d stations, %d passengers, %d dialogue nodes (%d lines), %d shots, %d keys, %d debris rows"
                 % (len(cues), len(beats), len(stations), len(passengers), len(nodes), len(dialogue), len(shots), len(keys), len(debris)))
    notes.append("%d cues are played from code, not from a table: %s" % (len(spare), " ".join(spare)))

    for note in notes:
        print(note)
    if errors:
        print("\n%d problem(s):" % len(errors))
        for message in errors:
            print("  " + message)
        return 1
    print("prologue data: OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
