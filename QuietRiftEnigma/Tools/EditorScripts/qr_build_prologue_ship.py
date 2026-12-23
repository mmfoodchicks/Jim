"""
qr_build_prologue_ship.py -- build /Game/Maps/L_Prologue_Ship, the three
unrolled ribs of Ring B the prologue is played in (PROLOGUE_DESIGN.md 3).

The structure (floors, walls, ceilings, station hardware) is made of the
engine cube, so it has sound collision and the map plays with no Fab pack
and no prologue art. Fab pieces and the Content/Meshes/Prologue art are
laid over it as dressing, each measured before it is placed, and each
left out with a log line when it is missing. Gameplay actors
(AQRPrologueNPC, AQRAssessmentStation, AQRIssueLocker, AQRCryoPodActor,
AQRSpaceBackdrop, AQRPrologueCinematic) are spawned when their C++ class
exists; until then a tagged stand-in keeps its place and the director's
own fall-backs carry the prologue.

Axes: +X spinward, +Y forward (every Long Window is on a +Y wall), +Z to
the hub. LAYOUT below is in metres; the builder multiplies by 100.

Run from the UE Python console (safe to re-run; it removes everything
tagged PRO_Built first):
  exec(open(r'D:\\QuietRiftEnigma\\Jim\\QuietRiftEnigma\\Tools\\EditorScripts\\qr_build_prologue_ship.py').read())
  run()

Offline (no editor): check the layout against the design and the tables.
  python3 Tools/EditorScripts/qr_build_prologue_ship.py --check
"""

import csv
import io
import math
import os
import sys

try:
    import unreal
except ImportError:
    unreal = None

SHIP_MAP = "/Game/Maps/L_Prologue_Ship"
SHIP_GAME_MODE = "/Script/QuietRiftEnigma.QRPrologueGameMode"
SHIP_SCRIPT = "/Script/QuietRiftEnigma."
BUILT = "PRO_Built"

WALL = 0.2          # wall and slab thickness
CEIL = 3.2          # ordinary deck height
WELL_CEIL = 7.0
DOOR_H = 2.3

# name: (x0, y0, x1, y1, ceiling)
ROOMS = {
    "MainStreet": (0, 0, 84, 3, CEIL),
    "Galley":     (0, 3, 13, 15, CEIL),
    "Commons":    (13, 3, 21, 15, CEIL),
    "Lounge":     (21, 3, 28, 15, CEIL),
    "BayC":       (28, 3, 44, 15, CEIL),
    "Whitebox":   (44, 3, 56, 15, CEIL),
    "Well":       (56, 3, 84, 19, WELL_CEIL),
}
# Doors off Main Street, in the Y = 3 wall: room -> (x0, x1)
DOORS = {"Galley": (5, 7), "Commons": (16, 18), "Lounge": (23.5, 25.5), "BayC": (35, 37),
         "Whitebox": (49, 51), "Well": (59, 61)}
# Long Windows in the Y = 15 wall: room -> (x0, x1, sill, head)
WINDOWS = {"Galley": (3.5, 9.5, 0.6, 3.0), "Lounge": (21.5, 27.5, 0.6, 3.0), "BayC": (28.5, 43.5, 0.6, 3.0)}
VESTIBULES = [(26, 30), (54, 58)]
CUPOLA = (24.5, 9.0, 1.5)      # centre x, y and half-size of the floor window
GAP = (79.0, 8.6, 84.0, 10.4, 1.2)   # S03 foam pit: x0, y0, x1, y1, depth
GANTRY = (62.0, 7.0, 74.0, 9.0, 3.5)  # x0, y0, x1, y1, deck height
STAIR = {"x0": 62.0, "x1": 64.0, "y_top": 9.0, "y_bottom": 12.5, "steps": 14}

PLAYER_START = (50.0, 8.0, 0.0, 90.0)   # the Whitebox chair, facing forward

# Passenger posts: id -> (x, y, z, yaw)
POSTS = {
    "CRW_UMEH":      (50.0, 10.0, 0.0, -90.0),
    "CRW_MATOS":       (70.0, 8.0, 3.5, -90.0),
    "CRW_DOCHERTY":      (52.5, 0.6, 0.0, 90.0),
    "CRW_BHAT":       (24.5, 13.8, 0.0, -90.0),
    "CRW_FORSGREN":   (1.5, 13.5, 0.0, -45.0),
    "CRW_HAUSER":      (6.5, 9.5, 0.0, -90.0),
    "CA_CLAES":      (82.5, 1.5, 0.0, 180.0),
    "CA_SAYEGH":       (27.0, 5.0, 0.0, 135.0),
    "COL_ABREU_TOMAS": (17.0, 9.0, 0.0, -90.0),
    "COL_ABREU_LINA":  (14.5, 13.5, 0.0, -45.0),
    "COL_ONODERA":        (77.5, 15.0, 0.0, 180.0),
}
POST_ROOM = {"CRW_UMEH": "Whitebox", "CRW_MATOS": "Well", "CRW_DOCHERTY": "MainStreet", "CRW_BHAT": "Lounge",
             "CRW_FORSGREN": "Galley", "CRW_HAUSER": "Galley", "CA_CLAES": "MainStreet", "CA_SAYEGH": "Lounge",
             "COL_ABREU_TOMAS": "Commons", "COL_ABREU_LINA": "Commons", "COL_ONODERA": "Well"}

# Cradles: back row 601-612 at Y 8 on a 0.6 m riser, counted along +X; front
# row 613-624 at Y 12, counted back again, so 612 stands right behind 613 and
# 614, and whoever lies in 614 and faces the +Y Long Window has 613 on the left.
# The way round both rows is at their +X end. 613 stands out of line and turned
# towards 614: the two can see each other's faces.
CRADLE_X0, CRADLE_PITCH = 28.85, 1.15
CRADLE_HALF = 0.47
CRADLE_ROWS = [(613, 12.0, 0.0, -1), (601, 8.0, 0.6, 1)]
CRADLE_LINA = (613, 41.7, 12.8, 0.0, 110.0)     # number, x, y, z, yaw
PLAYER_CRADLE = 614
RISER_END = 42.1


def cradles():
    """(number, x, y, z, yaw) of all 24."""
    out = []
    for first, y, z, way in CRADLE_ROWS:
        for index in range(12):
            place = index if way > 0 else 11 - index
            if first + index == CRADLE_LINA[0]:
                out.append(CRADLE_LINA)
            else:
                out.append((first + index, CRADLE_X0 + place * CRADLE_PITCH, y, z, 90.0))
    return out


# Assessment stations. Boxes are (x0, y0, x1, y1) on the floor unless a z
# range follows. zone = where the station is live; start / finish / fail /
# cover as PROLOGUE_DESIGN.md 5.3 uses them.
STATIONS = {
    "S01": {"zone": (58, 3.2, 62, 7), "at": (60, 5, 0)},
    "S02": {"zone": (61.5, 4, 82.5, 6.5), "start": (62, 4, 62.4, 6.5), "finish": (82, 4, 82.4, 6.5), "at": (62, 5.25, 0)},
    "S03": {"zone": (79, 6.8, 84, 12.2), "start": (79, 6.8, 84, 8.6), "finish": (79, 10.4, 84, 12.2),
            "fail": (79, 8.6, 84, 10.4, -1.2, -0.3), "at": (81.5, 7.7, 0)},
    "S04": {"zone": (78, 10.6, 84, 15), "start": (78, 10.6, 84, 12.5), "finish": (78, 13, 84, 15), "at": (81, 11.5, 0)},
    "S05": {"zone": (69, 14, 78, 16), "start": (76, 14, 77.5, 16), "finish": (69, 14, 70, 16), "at": (77, 15, 0)},
    "S06": {"zone": (64, 13, 69, 17), "cover": (66.7, 14.2, 68.0, 15.95), "at": (67.5, 14.5, 0)},
    "S07": {"zone": (60, 16.5, 63, 19), "at": (61.5, 18.4, 0)},
    "S08": {"zone": (60, 16.5, 66, 19), "at": (62.5, 17.3, 0)},
    "S09": {"zone": (63, 16.5, 66, 19), "at": (64.5, 18.4, 0)},
    "S10": {"zone": (56.5, 15.5, 59.5, 19), "at": (58, 18, 0)},
    "S11": {"zone": (59.8, 13.5, 62.5, 16.3), "at": (61, 15, 0)},
    "S12": {"zone": (66, 7, 74, 9, 3.5, 6.0), "at": (70, 8, 3.5)},
    "S13": {"zone": (66, 7, 74, 9, 3.5, 6.0), "at": (71, 8, 3.5)},
    "S14": {"zone": (66, 7, 74, 9, 3.5, 6.0), "at": (69, 8, 3.5)},
}
S01_LAMPS = [(58.3, 5.0, 2.2), (60.0, 5.0, 6.6), (61.7, 5.0, 2.2)]          # west, ceiling, east
S06_WALL = (66.5, 13.0, 16.0)                                               # x, y0, y1
# One above the other on a board past the open end of the wall (its Y 16 end). A lean
# moves the eye 22 cm and no more, so they hang just out of sight from the yellow floor.
S06_PLACARDS = [("7", 64.3, 16.5, 2.1), ("2", 64.3, 16.5, 1.55), ("9", 64.3, 16.5, 1.0)]     # digit, x, y, height
S06_BOARD = (64.15, 16.2, 64.25, 16.8, 0.6, 2.5)                             # x0, y0, x1, y1, z0, z1
LEAN_M = 0.22                                                               # UQRFPViewComponent::MaxLeanOffsetY
S10_LANE = (56.5, 8.0, 59.5, 19.0)
S10_TARGETS = [(58.0, 14.0), (58.0, 11.0), (58.0, 8.0)]                     # 5, 8 and 11 m from the line at Y 19
S10_BACKSTOP_Y = 7.5
S11_PAD = (61.0, 15.0, 1.3)
S04_WALL = (78.0, 12.5, 84.0, 13.0, 1.1)
S05_DUCT = (70.0, 14.0, 76.0, 16.0, 1.2)
# Lockers: (x, y, yaw of the front, prompt, grant spec, station whose exit strips the items)
LOCKERS = [
    ("PRO_Locker_S07", 61.5, 18.45, -90, "Sign for your kit", "FOD_FIELD_RATION:1:slot2;EQP_CANTEEN:1:slot3:ml250", ""),
    ("PRO_Rack_S10", 58.0, 18.8, -90, "Draw a pistol", "WPN_SERVICE_PISTOL:1:slot4:rounds4;AMO_PISTOL:12", "S10"),
    ("PRO_AxeBox_S11", 60.1, 15.0, 0, "Take the crash axe", "EQP_HATCHET_T1:1:slot5", "S11"),
]

MESH = {
    "floor":   "/Game/ModularSciFiStation/Environment/Floor/SM_floor_400x400_01",
    "table":   "/Game/DeepWaterStation/Meshes/SM_LabTable01",
    "chair":   "/Game/DeepWaterStation/Meshes/SM_ChairA04",
    "lounger": "/Game/DeepWaterStation/Meshes/SM_DecompChairA01",
    "bed":     "/Game/DeepWaterStation/Meshes/SM_BedBase01",
    "terminal": "/Game/DeepWaterStation/Meshes/SM_Terminal01",
    "screens": "/Game/DeepWaterStation/Meshes/SM_ScreensA01",
    "device":  "/Game/DeepWaterStation/Meshes/SM_Device01",
    "rack":    "/Game/IndustryPropsPack6/Meshes/SM_Rack01",
    "speaker": "/Game/ModularSciFiStation/Environment/Props/WallAttachments/SM_speaker_01",
    "panel":   "/Game/ModularSciFiStation/Environment/Props/WallAttachments/SM_control_panel_01",
    "ladder":  "/Game/ModularSciFiStation/Environment/Ladders/SM_ladder_200_01",
    "cradle":  "/Game/Meshes/Prologue/SM_PRO_Cradle",
    "lid":     "/Game/Meshes/Prologue/SM_PRO_CradleLid",
}
# name -> (r, g, b, roughness, metallic, emissive strength, glass)
PAINT = {
    "Deck":     (0.10, 0.11, 0.12, 0.8, 0.3, 0, False),
    "Hull":     (0.42, 0.45, 0.47, 0.6, 0.2, 0, False),
    "White":    (0.80, 0.82, 0.82, 0.5, 0.0, 0, False),
    "Teal":     (0.05, 0.35, 0.36, 0.6, 0.0, 0, False),
    "Yellow":   (0.85, 0.62, 0.05, 0.6, 0.0, 0, False),
    "Red":      (0.60, 0.05, 0.04, 0.6, 0.0, 0, False),
    "Foam":     (0.15, 0.25, 0.55, 0.9, 0.0, 0, False),
    "Charcoal": (0.05, 0.05, 0.06, 0.7, 0.2, 0, False),
    "Lamp":     (0.90, 0.10, 0.05, 0.4, 0.0, 6, False),
    "Glass":    (0.55, 0.75, 0.85, 0.05, 0.0, 0, True),
}


# ─── Offline check ────────────────────────────────────────────────────

def _inside(room, x, y, margin=0.0):
    x0, y0, x1, y1, _ = ROOMS[room]
    return x0 + margin <= x <= x1 - margin and y0 + margin <= y <= y1 - margin


def check_layout():
    problems = []
    here = os.path.dirname(os.path.abspath(__file__))
    data = os.path.normpath(os.path.join(here, "..", "..", "Content", "QuietRift", "Data", "Prologue"))

    def rows(name):
        with io.open(os.path.join(data, name), "r", encoding="utf-8", newline="") as handle:
            return list(csv.DictReader(handle))

    # Rooms tile the deck with no overlap, as PROLOGUE_DESIGN.md 3.2 lists them.
    design = {"MainStreet": (0, 0, 84, 3), "Galley": (0, 3, 13, 15), "Commons": (13, 3, 21, 15), "Lounge": (21, 3, 28, 15),
              "BayC": (28, 3, 44, 15), "Whitebox": (44, 3, 56, 15), "Well": (56, 3, 84, 19)}
    for name, bounds in design.items():
        if ROOMS[name][:4] != bounds:
            problems.append("room %s is %s, design says %s" % (name, ROOMS[name][:4], bounds))
    if ROOMS["Well"][4] != 7.0:
        problems.append("the Well must be 7 m high")
    for room, (x0, x1) in DOORS.items():
        rx0, _, rx1, _, _ = ROOMS[room]
        if not (rx0 + WALL < x0 < x1 < rx1 - WALL) or x1 - x0 < 1.6:
            problems.append("door to %s (%s-%s) is not inside its wall or is under 1.6 m" % (room, x0, x1))
        for vx0, vx1 in VESTIBULES:
            if x0 < vx1 and x1 > vx0:
                problems.append("door to %s opens into a pressure vestibule" % room)
    for room, (x0, x1, sill, head) in WINDOWS.items():
        rx0, _, rx1, _, ceiling = ROOMS[room]
        if not (rx0 < x0 < x1 < rx1 and 0 < sill < head < ceiling):
            problems.append("window in %s does not fit its wall" % room)
    if abs((WINDOWS["Lounge"][1] - WINDOWS["Lounge"][0]) - 6.0) > 1e-6 or abs((WINDOWS["Lounge"][3] - WINDOWS["Lounge"][2]) - 2.4) > 1e-6:
        problems.append("the lounge Long Window must be 6 x 2.4 m")
    if CUPOLA != (24.5, 9.0, 1.5) or not _inside("Lounge", CUPOLA[0], CUPOLA[1], CUPOLA[2]):
        problems.append("the floor cupola must be 3 m across at X 24.5, Y 9, inside the lounge")

    # Cradles.
    seen = {}
    for number, x, y, z, _ in cradles():
        seen[number] = (x, y, z)
        if not _inside("BayC", x, y, 0.5):
            problems.append("cradle %d is outside Cryo Bay C" % number)
    if sorted(seen) != list(range(601, 625)):
        problems.append("cradles must be 601-624")
    if seen.get(614, (0, 0, 0))[1] != 12.0 or seen[601][2] != 0.6 or not seen[613][0] > seen[614][0] > seen[615][0]:
        problems.append("614 must be in the front row with 613 on its left (+X) and 615 on its right, the back row on a 0.6 m riser")
    if abs(seen[612][0] - seen[614][0]) > 1.5 or seen[612][1] >= seen[614][1]:
        problems.append("612 must be right behind 614")
    window = WINDOWS["BayC"]
    if not window[0] + 2.0 < seen[614][0] < window[1] - 2.0:
        problems.append("cradle 614 does not face the Long Window")
    wall = ROOMS["BayC"][2] - WALL / 2
    way_round = wall - max(max(x for x, _, _ in seen.values()) + CRADLE_HALF, RISER_END)
    if way_round < 1.2:
        problems.append("only %.2f m to walk round the end of the cradle rows" % way_round)
    # Lina in the glass: on the left, near enough to turn to, her cradle clear of the player's.
    away = math.degrees(math.atan2(seen[613][0] - seen[614][0], seen[613][1] - seen[614][1]))
    if not 45.0 <= away <= 72.0:
        problems.append("Lina lies %.0f degrees to the left of the player: out of a strapped head's reach" % away)

    # S06: from the yellow floor, leaning past the open end of the wall, every number can be read.
    wall_x, _, wall_end = S06_WALL
    cover = STATIONS["S06"]["cover"]
    corner = wall_x - WALL / 2
    for digit, px, py, _ in S06_PLACARDS:
        spots = 0
        for step in range(12):
            x = max(cover[0], wall_x + WALL / 2 + 0.35) + step * 0.05
            y = cover[3] - 0.1
            away = math.hypot(px - x, py - y)
            eye = (x + LEAN_M * (y - py) / away, y + LEAN_M * (x - px) / away)
            at_corner = eye[1] + (py - eye[1]) * (eye[0] - corner) / (eye[0] - px)
            spots += at_corner > wall_end + 0.02
        if spots < 6:
            problems.append("S06: the %s can hardly be read from the yellow floor (%d of 12 spots)" % (digit, spots))

    # Passengers.
    passengers = rows("DT_ProloguePassengers.csv")
    ids = [row["---"] for row in passengers]
    if sorted(ids) != sorted(POSTS):
        problems.append("posts and DT_ProloguePassengers disagree: %s" % sorted(set(ids) ^ set(POSTS)))
    for pid, (x, y, z, _) in POSTS.items():
        if not _inside(POST_ROOM[pid], x, y, 0.3):
            problems.append("%s stands outside %s" % (pid, POST_ROOM[pid]))
    for row in passengers:
        if row["CradleId"] and int(row["CradleId"]) not in seen:
            problems.append("%s sleeps in cradle %s, which does not exist" % (row["---"], row["CradleId"]))
    if POSTS["CRW_MATOS"][2] != GANTRY[4] or not (GANTRY[0] <= POSTS["CRW_MATOS"][0] <= GANTRY[2] and GANTRY[1] <= POSTS["CRW_MATOS"][1] <= GANTRY[3]):
        problems.append("Matos must stand on the gantry")
    if not _inside("Whitebox", PLAYER_START[0], PLAYER_START[1], 0.5):
        problems.append("the player must wake in Whitebox")

    # Stations.
    stations = rows("DT_PrologueAssessment.csv")
    params = {row["---"]: row for row in stations}
    if sorted(params) != sorted(STATIONS):
        problems.append("stations and DT_PrologueAssessment disagree")
    for sid, spec in STATIONS.items():
        for key, box in spec.items():
            if key == "at":
                if not _inside("Well", box[0], box[1]):
                    problems.append("%s marker is outside the Well" % sid)
                continue
            if not (box[0] < box[2] and box[1] < box[3] and _inside("Well", box[0], box[1]) and _inside("Well", box[2], box[3])):
                problems.append("%s %s box %s is empty or outside the Well" % (sid, key, box))
    if params:
        lane = STATIONS["S02"]
        if abs((lane["finish"][0] - lane["start"][0]) - float(params["S02"]["ParamA"])) > 1e-6:
            problems.append("S02 lane is not ParamA metres long")
        if abs((GAP[3] - GAP[1]) * 100 - float(params["S03"]["ParamA"])) > 1e-6 or abs(GAP[4] * 100 - float(params["S03"]["ParamB"])) > 1e-6:
            problems.append("S03 gap does not match its params")
        if abs(S04_WALL[4] * 100 - float(params["S04"]["ParamA"])) > 1e-6:
            problems.append("S04 wall height does not match ParamA")
        if abs(S05_DUCT[4] * 100 - float(params["S05"]["ParamA"])) > 1e-6 or abs((S05_DUCT[2] - S05_DUCT[0]) - float(params["S05"]["ParamB"])) > 1e-6:
            problems.append("S05 duct does not match its params")
    if not 35 <= S04_WALL[4] * 100 <= 140:
        problems.append("S04 wall is outside the 35-140 cm vault window")
    if [round(S10_LANE[3] - y, 3) for _, y in S10_TARGETS] != [5.0, 8.0, 11.0]:
        problems.append("S10 targets must stand 5, 8 and 11 m from the firing line")
    if not S10_BACKSTOP_Y < S10_TARGETS[-1][1]:
        problems.append("the backstop must be behind the last target")
    if abs(S10_LANE[0] - S10_LANE[2]) > abs(S10_LANE[1] - S10_LANE[3]):
        problems.append("the range lane must run fore-aft (along Y)")
    rise = GANTRY[4] / STAIR["steps"]
    run = abs(STAIR["y_bottom"] - STAIR["y_top"]) / STAIR["steps"]
    if rise > 0.40 or run < 0.20:
        problems.append("stairs: %.2f m rise per step will not be walkable" % rise)
    if STAIR["y_top"] != GANTRY[3] or not (GANTRY[0] <= STAIR["x0"] < STAIR["x1"] <= GANTRY[2]):
        problems.append("the stairs do not meet the gantry")
    # Nothing built on the sprint lane or the pad.
    lane = STATIONS["S02"]["zone"]
    for label, box in (("gantry", GANTRY[:4]), ("stairs", (STAIR["x0"], STAIR["y_top"], STAIR["x1"], STAIR["y_bottom"])),
                       ("duct", S05_DUCT[:4]), ("vault wall", S04_WALL[:4]), ("pit", GAP[:4]),
                       ("range", (S10_LANE[0], S10_BACKSTOP_Y, S10_LANE[2], S10_LANE[3]))):
        if box[0] < lane[2] and box[2] > lane[0] and box[1] < lane[3] and box[3] > lane[1]:
            problems.append("the %s stands on the sprint lane" % label)
    for name, _, _, _, _, spec, strip in LOCKERS:
        for part in spec.split(";"):
            bits = part.split(":")
            if len(bits) < 2 or not bits[1].isdigit():
                problems.append("%s: bad grant %s" % (name, part))
        if strip and strip not in STATIONS:
            problems.append("%s strips on unknown station %s" % (name, strip))

    print("layout: %d rooms, %d cradles, %d posts, %d stations, %d lockers" % (
        len(ROOMS), len(seen), len(POSTS), len(STATIONS), len(LOCKERS)))
    for line in problems:
        print("  PROBLEM: " + line)
    print("prologue ship layout: OK" if not problems else "%d problem(s)" % len(problems))
    return 1 if problems else 0


# ─── Editor side ──────────────────────────────────────────────────────

_paint = {}
_missing = set()
_count = {"actors": 0}


def _try(fn, what):
    try:
        return fn()
    except Exception as error:
        print("[ship]   {} failed: {}".format(what, error))
        return None


def _tag(actor, tags, folder):
    names = [unreal.Name(BUILT)] + [unreal.Name(t) for t in tags]
    _try(lambda: actor.set_editor_property("tags", names), "tags")
    _try(lambda: actor.set_folder_path("Prologue/" + folder), "folder")
    _count["actors"] += 1


def _cls(name):
    """A game-module class, or None until that track's C++ is built."""
    cls = _try(lambda: unreal.load_object(None, SHIP_SCRIPT + name), "load " + name)
    if cls is None and name not in _missing:
        _missing.add(name)
        print("[ship] class {} is not built yet: a stand-in keeps its place".format(name))
    return cls


def _asset(path):
    if not unreal.EditorAssetLibrary.does_asset_exist(path):
        if path not in _missing:
            _missing.add(path)
            print("[ship] {} is missing: left out".format(path))
        return None
    return unreal.load_asset(path)


def _material(name):
    """A tinted instance of the project's master material; None (engine
    default grey) when the masters have not been built."""
    if name in _paint:
        return _paint[name]
    r, g, b, rough, metal, glow, glass = PAINT[name]
    folder = "/Game/QuietRift/Materials/Prologue"
    path = "{}/MI_PRO_{}".format(folder, name)
    mic = unreal.load_asset(path) if unreal.EditorAssetLibrary.does_asset_exist(path) else None
    if mic is None:
        master = "/Game/QuietRift/Materials/Masters/" + ("M_QR_Master_Translucent" if glass else "M_QR_Master")
        parent = unreal.load_asset(master) if unreal.EditorAssetLibrary.does_asset_exist(master) else None
        if parent is None:
            if master not in _missing:
                _missing.add(master)
                print("[ship] {} not found (run qr_build_qr_materials.run()): greybox stays grey".format(master))
            _paint[name] = None
            return None
        mel = unreal.MaterialEditingLibrary
        mic = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
            "MI_PRO_" + name, folder, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
        if mic is not None:
            mic.set_editor_property("parent", parent)
            mel.set_material_instance_vector_parameter_value(mic, "BaseColor", unreal.LinearColor(r, g, b, 1.0))
            mel.set_material_instance_scalar_parameter_value(mic, "Roughness", rough)
            mel.set_material_instance_scalar_parameter_value(mic, "Metallic", metal)
            if glow:
                mel.set_material_instance_vector_parameter_value(mic, "EmissiveColor", unreal.LinearColor(r, g, b, 1.0))
                mel.set_material_instance_scalar_parameter_value(mic, "EmissiveStrength", glow)
            if glass:
                mel.set_material_instance_scalar_parameter_value(mic, "Opacity", 0.18)
            unreal.EditorAssetLibrary.save_loaded_asset(mic)
    _paint[name] = mic
    return mic


def _box(x0, y0, z0, x1, y1, z1, paint="Hull", tags=(), folder="Structure", collide=True, shape="Cube"):
    """An engine shape filling the given box (metres)."""
    mesh = unreal.load_asset("/Engine/BasicShapes/{0}.{0}".format(shape))
    actor = unreal.EditorLevelLibrary.spawn_actor_from_class(
        unreal.StaticMeshActor,
        unreal.Vector((x0 + x1) * 50.0, (y0 + y1) * 50.0, (z0 + z1) * 50.0), unreal.Rotator(0, 0, 0))
    if actor is None:
        return None
    component = actor.static_mesh_component
    component.set_static_mesh(mesh)
    actor.set_actor_scale3d(unreal.Vector(abs(x1 - x0), abs(y1 - y0), abs(z1 - z0)))
    material = _material(paint)
    if material is not None:
        component.set_material(0, material)
    if not collide:
        _try(lambda: component.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION), "collision off")
    _tag(actor, tags, folder)
    return actor


def _prop(key, x, y, z=0.0, yaw=0.0, tags=(), folder="Dressing", pitch=0.0, scale=1.0):
    """A dressing mesh standing on (x, y, z): placed by its measured bounds,
    whatever its pivot. Returns None when the pack is not installed."""
    mesh = _asset(MESH[key] if key in MESH else key)
    if mesh is None:
        return None
    bounds = mesh.get_bounds()
    origin, extent = bounds.origin, bounds.box_extent
    actor = unreal.EditorLevelLibrary.spawn_actor_from_class(
        unreal.StaticMeshActor, unreal.Vector(0, 0, 0), unreal.Rotator(roll=0.0, pitch=pitch, yaw=yaw))
    if actor is None:
        return None
    actor.static_mesh_component.set_static_mesh(mesh)
    actor.set_actor_scale3d(unreal.Vector(scale, scale, scale))
    # Rotate the pivot-to-centre offset with the actor, then drop the base on z.
    offset = actor.get_actor_rotation().rotate_vector(unreal.Vector(origin.x * scale, origin.y * scale, 0.0))
    actor.set_actor_location(
        unreal.Vector(x * 100.0 - offset.x, y * 100.0 - offset.y, z * 100.0 - (origin.z - extent.z) * scale), False, False)
    _tag(actor, tags, folder)
    return actor


def _marker(tag, x, y, z=0.0, yaw=0.0, folder="Markers", extra=()):
    actor = unreal.EditorLevelLibrary.spawn_actor_from_class(
        unreal.TargetPoint, unreal.Vector(x * 100.0, y * 100.0, z * 100.0), unreal.Rotator(roll=0.0, pitch=0.0, yaw=yaw))
    if actor is not None:
        _tag(actor, (tag,) + tuple(extra), folder)
        _try(lambda: actor.set_actor_label(tag), "label")
    return actor


def _text(copy, x, y, z, yaw, size=26.0, colour=(0.75, 0.9, 1.0), tags=(), folder="Signs"):
    actor = unreal.EditorLevelLibrary.spawn_actor_from_class(
        unreal.TextRenderActor, unreal.Vector(x * 100.0, y * 100.0, z * 100.0), unreal.Rotator(roll=0.0, pitch=0.0, yaw=yaw))
    if actor is None:
        return None
    render = actor.text_render
    _try(lambda: render.set_text(copy), "text")
    _try(lambda: render.set_world_size(size), "text size")
    _try(lambda: render.set_text_render_color(unreal.Color(int(colour[2] * 255), int(colour[1] * 255), int(colour[0] * 255), 255)), "text colour")
    _try(lambda: render.set_horizontal_alignment(unreal.HorizTextAligment.EHTA_CENTER), "text align")
    _tag(actor, tags, folder)
    return actor


def _light(x, y, z, tag, colour, intensity, radius=900.0, visible=True):
    actor = unreal.EditorLevelLibrary.spawn_actor_from_class(
        unreal.PointLight, unreal.Vector(x * 100.0, y * 100.0, z * 100.0), unreal.Rotator(0, 0, 0))
    if actor is None:
        return None
    for component in actor.get_components_by_class(unreal.PointLightComponent):
        component.set_mobility(unreal.ComponentMobility.MOVABLE)
        _try(lambda: component.set_intensity_units(unreal.LightUnits.CANDELAS), "light units")
        component.set_intensity(intensity)
        component.set_light_color(unreal.LinearColor(colour[0], colour[1], colour[2], 1.0))
        component.set_attenuation_radius(radius)
        _try(lambda: component.set_editor_property("cast_shadows", tag == "PRO_Light_Normal"), "shadows")
        component.set_visibility(visible)
    _tag(actor, (tag,), "Lights")
    return actor


def _spawn_class(name, x, y, z=0.0, yaw=0.0, tags=(), folder="Gameplay", props=None):
    cls = _cls(name)
    if cls is None:
        return None
    actor = unreal.EditorLevelLibrary.spawn_actor_from_class(
        cls, unreal.Vector(x * 100.0, y * 100.0, z * 100.0), unreal.Rotator(roll=0.0, pitch=0.0, yaw=yaw))
    if actor is None:
        return None
    for key, value in (props or {}).items():
        _try(lambda k=key, v=value: actor.set_editor_property(k, v), "{}.{}".format(name, key))
    _tag(actor, tags, folder)
    return actor


def _wall_x(y, x0, x1, top, gaps=(), paint="Hull", z0=0.0):
    """A wall along X at the given Y, with openings: (x0, x1, sill, head)."""
    cursor = x0
    for gx0, gx1, sill, head in sorted(gaps):
        if gx0 > cursor:
            _box(cursor, y - WALL / 2, z0, gx0, y + WALL / 2, top, paint)
        if sill > z0:
            _box(gx0, y - WALL / 2, z0, gx1, y + WALL / 2, sill, paint)
        if head < top:
            _box(gx0, y - WALL / 2, head, gx1, y + WALL / 2, top, paint)
        cursor = gx1
    if cursor < x1:
        _box(cursor, y - WALL / 2, z0, x1, y + WALL / 2, top, paint)


def _wall_y(x, y0, y1, top, paint="Hull", z0=0.0):
    _box(x - WALL / 2, y0, z0, x + WALL / 2, y1, top, paint)


def _build_structure():
    # Decks. The lounge floor leaves the cupola open; the Well floor leaves the foam pit.
    for name in ("MainStreet", "Galley", "Commons", "BayC", "Whitebox"):
        x0, y0, x1, y1, _ = ROOMS[name]
        _box(x0, y0, -WALL, x1, y1, 0, "Deck")
    cx, cy, half = CUPOLA
    lx0, ly0, lx1, ly1, _ = ROOMS["Lounge"]
    _box(lx0, ly0, -WALL, lx1, cy - half, 0, "Deck")
    _box(lx0, cy + half, -WALL, lx1, ly1, 0, "Deck")
    _box(lx0, cy - half, -WALL, cx - half, cy + half, 0, "Deck")
    _box(cx + half, cy - half, -WALL, lx1, cy + half, 0, "Deck")
    _box(cx - half, cy - half, -0.08, cx + half, cy + half, 0, "Glass", ("PRO_Cupola",))
    for dx, dy in ((-1, 0), (1, 0), (0, -1), (0, 1)):   # a kerb to step over, not a railing to trap on
        _box(cx + dx * half - (0.05 if dx else half), cy + dy * half - (0.05 if dy else half), 0,
             cx + dx * half + (0.05 if dx else half), cy + dy * half + (0.05 if dy else half), 0.12, "Yellow")
    wx0, wy0, wx1, wy1, _ = ROOMS["Well"]
    gx0, gy0, gx1, gy1, depth = GAP
    slab = depth + WALL
    _box(wx0, wy0, -slab, gx0, wy1, 0, "Deck")
    _box(gx0, wy0, -slab, gx1, gy0, 0, "Deck")
    _box(gx0, gy1, -slab, gx1, wy1, 0, "Deck")
    _box(gx0, gy0, -slab, gx1, gy1, -depth, "Foam")
    for step in range(3):   # the way out of the pit, at its east end
        _box(gx1 - 0.5 * (3 - step), gy0, -depth, gx1 - 0.5 * (2 - step), gy1, -depth + 0.4 * (step + 1), "Foam")
    _prop("ladder", gx1 - 0.15, (gy0 + gy1) / 2, -depth, 90)

    # Ceilings.
    _box(0, 0, CEIL, 56, 15, CEIL + WALL, "Hull")
    _box(56, 0, CEIL, 84, 3, CEIL + WALL, "Hull")
    _box(56, 3, WELL_CEIL, 84, 19, WELL_CEIL + WALL, "Hull")
    _box(56 - WALL, 3, CEIL, 56, 15, WELL_CEIL, "Hull")      # the step up between Whitebox and the Well
    _wall_x(3, 56, 84, WELL_CEIL, (), "Hull", CEIL + WALL)    # the Well's wall above Main Street's ceiling

    # Outer hull.
    _wall_y(0, 0, 15, CEIL)
    _wall_y(84, 0, 19, WELL_CEIL)
    _wall_x(0, 0, 84, CEIL)
    _wall_x(15, 0, 56, CEIL, [WINDOWS[r] for r in WINDOWS])
    _wall_y(56, 15, 19, WELL_CEIL)
    _wall_x(19, 56, 84, WELL_CEIL)
    for room, (x0, x1, sill, head) in WINDOWS.items():
        _box(x0, 15 - 0.03, sill, x1, 15 + 0.03, head, "Glass",
             ("PRO_Window_" + room,), "Windows")
        _marker("PRO_WindowAnchor_" + room, (x0 + x1) / 2, 15.6, (sill + head) / 2, 90)

    # Main Street's forward wall, with a door to each room; and the room dividers.
    _wall_x(3, 0, 84, CEIL, [(x0, x1, 0, DOOR_H) for x0, x1 in DOORS.values()])
    for x in (13, 21, 28, 44):
        _wall_y(x, 3, 15, CEIL)
    _wall_y(56, 3, 15, WELL_CEIL)

    # Pressure vestibules: two offset baffles each, so no sightline runs
    # longer than one rib. (The design jogs the corridor instead; this
    # keeps the room coordinates of 3.2 exact.)
    for vx0, vx1 in VESTIBULES:
        _box(vx0 + 0.6, 0, 0, vx0 + 0.8, 1.7, CEIL, "Red")
        _box(vx1 - 0.8, 1.3, 0, vx1 - 0.6, 3, CEIL, "Red")
        _box(vx0, 0, 0, vx1, 3, 0.01, "Red", (), "Structure", False)
        _prop("speaker", (vx0 + vx1) / 2, 0.15, 2.6, 90)
        _text("MISSION DAY 2,637 · 17:58", (vx0 + vx1) / 2, 0.14, 2.2, 90, 22.0, tags=("PRO_Clock",))
    _text("MISSION DAY 2,637 · 17:58", 70, 3.14, 5.6, 90, 60.0, tags=("PRO_Clock",))

    # Sealed ends.
    _text("LIFT LOCKED — DESPIN PREP", 0.14, 1.5, 2.0, 0, 20.0, (1.0, 0.7, 0.2))
    _text("RIB B2", 0.14, 1.5, 2.5, 0, 30.0)
    _text("COLONIAL AUTHORITY — RESTRICTED", 83.86, 1.5, 2.0, 180, 20.0, (1.0, 0.3, 0.2))
    _box(83.7, 0.6, 0, 83.9, 2.4, 2.4, "Charcoal")
    for label, room in (("GALLEY THREE", "Galley"), ("COMMONS", "Commons"), ("OBSERVATION", "Lounge"),
                        ("CRYO BAY C", "BayC"), ("WHITEBOX", "Whitebox"), ("THE WELL · RIB B5", "Well")):
        x0, x1 = DOORS[room]
        _text(label, (x0 + x1) / 2, 2.86, 2.6, -90, 20.0)


def _build_lights():
    white, night, red, amber = (1.0, 0.96, 0.9), (0.35, 0.5, 1.0), (1.0, 0.08, 0.05), (1.0, 0.6, 0.15)
    for name, (x0, y0, x1, y1, ceiling) in ROOMS.items():
        nx = max(1, int(round((x1 - x0) / 7.0)))
        ny = max(1, int(round((y1 - y0) / 7.0)))
        for ix in range(nx):
            for iy in range(ny):
                x = x0 + (ix + 0.5) * (x1 - x0) / nx
                y = y0 + (iy + 0.5) * (y1 - y0) / ny
                _light(x, y, ceiling - 0.4, "PRO_Light_Normal", white, 900.0 if name == "Well" else 420.0,
                       1600.0 if name == "Well" else 900.0)
                # Start hidden; UQRPrologueSubsystem::SetShipLights turns them on by tag.
                _light(x, y, ceiling - 0.5, "PRO_Light_Alarm", red, 500.0, 1100.0, False)
                _light(x, y, 0.35, "PRO_Light_Emergency", amber, 60.0, 500.0, False)
    bx0, by0, bx1, by1, _ = ROOMS["BayC"]
    for ix in range(4):
        _light(bx0 + (ix + 0.5) * (bx1 - bx0) / 4, 10.0, CEIL - 0.5, "PRO_Light_Night", night, 60.0, 800.0, False)


def _build_rooms():
    # Galley Three: Hauser's counter, long tables, Forsgren's corner.
    _box(4.5, 8.2, 0, 9.5, 8.9, 1.05, "Hull", (), "Dressing")
    _prop("screens", 7, 14.7, 1.4, -90)
    for x in (3.0, 7.0, 11.0):
        _prop("table", x, 5.5, 0, 0)
        _prop("chair", x, 4.6, 0, 0)
    _prop("table", 1.8, 12.8, 0, 90)
    _prop("chair", 1.5, 13.9, 0, 180)
    _prop("rack", 12.2, 12.5, 0, -90)
    # Commons.
    for x, y, yaw in ((15, 6, 0), (18.5, 6, 0), (15, 11.5, 180), (18.5, 11.5, 180)):
        _prop("lounger", x, y, 0, yaw)
    _box(16.4, 8.4, 0, 17.6, 9.2, 0.4, "Teal", (), "Dressing")
    # Observation Lounge: seats facing the Long Window, Sayegh's chair and cup.
    for x in (22.5, 26.5):
        _prop("lounger", x, 12.5, 0, 90)
    _prop("chair", 27.2, 4.4, 0, 135, ("PRO_SayeghChair",))
    _prop("device", 27.3, 5.4, 0.0, 0, ("PRO_SayeghCup",), scale=0.5)
    # Whitebox: the chair the player wakes in, three beds, Umeh's terminal.
    _box(44.2, 3.2, 0, 55.8, 14.8, 0.012, "White", (), "Dressing", False)
    _prop("lounger", PLAYER_START[0], PLAYER_START[1] - 0.7, 0, 90, ("PRO_WakeChair",))
    for x in (45.5, 47.5, 54.5):
        _prop("bed", x, 13.5, 0, 0)
    _prop("terminal", 53.5, 4.2, 0, 180)
    _prop("screens", 50, 14.7, 1.5, -90)
    _text("+", 44.14, 9, 2.2, 0, 80.0, (1.0, 0.15, 0.1))
    # Cryo Bay C: the riser and 24 cradles.
    _box(28.2, 6.6, 0, RISER_END, 9.6, 0.6, "Deck")
    _box(28.2, 9.6, 0, RISER_END, 9.95, 0.3, "Deck")     # a step up to the back row
    pod_class = _cls("QRCryoPodActor")
    for number, x, y, z, yaw in cradles():
        tags = ("PRO_Cradle_%d" % number,)
        mine = number == PLAYER_CRADLE
        actor = None
        if pod_class is not None:
            actor = _spawn_class("QRCryoPodActor", x, y, z, yaw, tags, "Cradles",
                                 {"cradle_id": unreal.Name(str(number)), "is_player_cradle": mine})
        if actor is not None:
            continue                                # it wears its own number
        actor = _prop("cradle", x, y, z, yaw, tags, "Cradles")
        if actor is None:
            actor = _prop("bed", x, y, z, yaw, tags, "Cradles", pitch=0.0)
        if actor is None:
            actor = _box(x - 0.45, y - 1.0, z, x + 0.45, y + 1.0, z + 0.7, "Teal" if mine else "Hull", tags, "Cradles")
        _text(str(number), x, y - 1.25, z + 1.1, -90, 16.0, (1.0, 0.75, 0.3) if mine else (0.75, 0.9, 1.0))


def _build_well():
    # S01 pad and lamps.
    z = STATIONS["S01"]["zone"]
    _box(z[0], 3.2, 0, z[2], z[3], 0.015, "Yellow", (), "Stations", False)
    for index, (x, y, h) in enumerate(S01_LAMPS, 1):
        _box(x - 0.15, y - 0.15, h - 0.15, x + 0.15, y + 0.15, h + 0.15, "Lamp", ("PRO_S01_Lamp_%d" % index,), "Stations", False, "Sphere")
    # S02 lane lines.
    lane = STATIONS["S02"]
    for key in ("start", "finish"):
        b = lane[key]
        _box(b[0], b[1], 0, b[0] + 0.12, b[3], 0.015, "White", (), "Stations", False)
    # S04 vault wall, with a rail so the lane reads as a lane.
    x0, y0, x1, y1, h = S04_WALL
    _box(x0, y0, 0, x1, y1, h, "Yellow", (), "Stations")
    _box(x0 - 0.1, GAP[1] - 1.8, 0, x0, y1 + 2.0, 1.0, "Hull", (), "Stations")
    # S05 duct: 1.2 m of clearance, entered from the east.
    x0, y0, x1, y1, h = S05_DUCT
    _box(x0, y0 - WALL, 0, x1, y0, h + WALL, "Hull", (), "Stations")
    _box(x0, y1, 0, x1, y1 + WALL, h + WALL, "Hull", (), "Stations")
    _box(x0, y0 - WALL, h, x1, y1 + WALL, h + WALL, "Hull", (), "Stations")
    # S06 corner and its three placards.
    x, y0, y1 = S06_WALL
    _box(x - WALL / 2, y0, 0, x + WALL / 2, y1, 2.6, "Hull", (), "Stations")
    cover = STATIONS["S06"]["cover"]
    _box(cover[0], cover[1], 0, cover[2], cover[3], 0.015, "Yellow", (), "Stations", False)
    b = S06_BOARD
    _box(b[0], b[1], b[4], b[2], b[3], b[5], "Charcoal", (), "Stations")
    _box(b[0], (b[1] + b[3]) / 2 - 0.04, 0, b[2], (b[1] + b[3]) / 2 + 0.04, b[4], "Hull", (), "Stations")
    for index, (digit, px, py, h) in enumerate(S06_PLACARDS, 1):
        _text(digit, px, py, h, 0, 45.0, (1.0, 0.2, 0.15), ("PRO_S06_Placard_%d" % index,), "Stations")
    # S07 locker, S09 bench.
    _prop("rack", 61.5, 18.6, 0, 180)
    _prop("panel", 62.6, 18.85, 1.2, -90)
    _prop("table", 64.5, 18.3, 0, 0)
    # S10 range: side wall, backstop, three targets.
    lx0, ly0, lx1, ly1 = S10_LANE
    _box(lx1, S10_BACKSTOP_Y - 0.4, 0, lx1 + WALL, 16.5, 2.6, "Hull", (), "Stations")
    _box(lx0, S10_BACKSTOP_Y - 0.4, 0, lx1, S10_BACKSTOP_Y, 3.0, "Charcoal", (), "Stations")
    _box(lx0, ly1 - 1.0, 0, lx1, ly1 - 0.9, 0.015, "Red", (), "Stations", False)
    target_class = _cls("QRAssessmentTarget")
    for index, (x, y) in enumerate(S10_TARGETS, 1):
        tags = ("PRO_S10_Target_%d" % index,)
        if target_class is None or _spawn_class("QRAssessmentTarget", x, y, 1.0, 90, tags, "Stations") is None:
            _box(x - 0.3, y - 0.03, 0.7, x + 0.3, y + 0.03, 1.7, "White", tags, "Stations")
    # S11 breach panel.
    px, py, pz = S11_PAD
    if _cls("QRStrikePad") is None or _spawn_class("QRStrikePad", px, py, pz, 0, ("PRO_S11_Pad",), "Stations") is None:
        _box(px - 0.5, py - 0.06, 0.6, px + 0.5, py + 0.06, 2.0, "Red", ("PRO_S11_Pad",), "Stations")
    # Gantry: deck, legs, kerb rails, steps, Matos's desk.
    gx0, gy0, gx1, gy1, deck = GANTRY
    _box(gx0, gy0, deck - 0.15, gx1, gy1, deck, "Hull", (), "Stations")
    for x in (gx0 + 0.2, (gx0 + gx1) / 2, gx1 - 0.2):
        for y in (gy0 + 0.1, gy1 - 0.1):
            _box(x - 0.1, y - 0.1, 0, x + 0.1, y + 0.1, deck - 0.15, "Hull", (), "Stations")
    _box(gx0, gy0 - 0.05, deck, gx1, gy0, deck + 1.05, "Hull", (), "Stations")
    _box(STAIR["x1"], gy1, deck, gx1, gy1 + 0.05, deck + 1.05, "Hull", (), "Stations")
    _box(gx0 - 0.05, gy0, deck, gx0, gy1, deck + 1.05, "Hull", (), "Stations")
    _box(gx1, gy0, deck, gx1 + 0.05, gy1, deck + 1.05, "Hull", (), "Stations")
    steps = STAIR["steps"]
    rise = deck / steps
    run = (STAIR["y_bottom"] - STAIR["y_top"]) / steps
    for index in range(steps):
        top = deck - index * rise
        y = STAIR["y_top"] + index * run
        _box(STAIR["x0"], y, 0, STAIR["x1"], y + run, top, "Hull", (), "Stations")
    _prop("table", 70, 7.5, deck, 0)

    # Station actors (Track B) or markers that hold their place.
    station_class = _cls("QRAssessmentStation")
    for sid, spec in STATIONS.items():
        x, y, z = spec["at"]
        actor = None
        if station_class is not None:
            actor = _spawn_class("QRAssessmentStation", x, y, z, 0, ("PRO_Station", "PRO_Station_" + sid), "Stations",
                                 {"station_id": unreal.Name(sid)})
            if actor is not None:
                for key, component_name in (("zone", "zone_box"), ("start", "start_box"), ("finish", "finish_box"),
                                            ("fail", "fail_box"), ("cover", "cover_box")):
                    if key in spec:
                        _size_box(actor, component_name, spec[key])
        if actor is None:
            _marker("PRO_StationMarker_" + sid, x, y, z)
    locker_class = _cls("QRIssueLocker")
    for name, x, y, yaw, prompt, grant, strip in LOCKERS:
        if locker_class is not None:
            _spawn_class("QRIssueLocker", x, y, 1.0, yaw, (name,), "Stations",
                         {"grant_spec": grant, "strip_station_id": unreal.Name(strip) if strip else unreal.Name("None"),
                          "prompt_text": unreal.Text(prompt)})
        else:
            _marker(name, x, y, 1.0, yaw)


def _size_box(actor, component_name, box):
    """Place one of a station's UBoxComponents over a layout box."""
    z0, z1 = (box[4], box[5]) if len(box) > 4 else (0.0, 2.4)
    component = _try(lambda: actor.get_editor_property(component_name), component_name)
    if component is None:
        return
    centre = unreal.Vector((box[0] + box[2]) * 50.0, (box[1] + box[3]) * 50.0, (z0 + z1) * 50.0)
    extent = unreal.Vector((box[2] - box[0]) * 50.0, (box[3] - box[1]) * 50.0, (z1 - z0) * 50.0)
    _try(lambda: component.set_world_location(centre, False, False), component_name + " location")
    _try(lambda: component.set_box_extent(extent, True), component_name + " extent")


def _build_people_and_stage():
    npc_class = _cls("QRPrologueNPC")
    for pid, (x, y, z, yaw) in POSTS.items():
        _marker("PRO_Post_" + pid, x, y, z, yaw)
        if npc_class is not None:
            _spawn_class("QRPrologueNPC", x, y, z + 0.9, yaw, ("PRO_NPC_" + pid,), "People",
                         {"passenger_id": unreal.Name(pid)})
    start = unreal.EditorLevelLibrary.spawn_actor_from_class(
        unreal.PlayerStart, unreal.Vector(PLAYER_START[0] * 100.0, PLAYER_START[1] * 100.0, 100.0),
        unreal.Rotator(roll=0.0, pitch=0.0, yaw=PLAYER_START[3]))
    if start is not None:
        _tag(start, ("PRO_PlayerStart",), "Markers")
    # Where the cinematic stages its sets. Far from the ship and from each other.
    _marker("PRO_Stage_Space", 0, 5000, 0)
    _marker("PRO_Stage_Descent", 60000, 0, -20000)
    _spawn_class("QRSpaceBackdrop", 42, 9, 0, 0, ("PRO_Backdrop",))
    _spawn_class("QRPrologueCinematic", 36, 12, 0, 0, ("PRO_Cinematic",))
    volume = unreal.EditorLevelLibrary.spawn_actor_from_class(
        unreal.PostProcessVolume, unreal.Vector(0, 0, 0), unreal.Rotator(0, 0, 0))
    if volume is not None:
        volume.set_editor_property("unbound", True)
        settings = volume.settings
        settings.override_auto_exposure_method = True
        settings.auto_exposure_method = unreal.AutoExposureMethod.AEM_HISTOGRAM
        settings.override_auto_exposure_min_brightness = True
        settings.auto_exposure_min_brightness = -2.0
        settings.override_auto_exposure_max_brightness = True
        settings.auto_exposure_max_brightness = 14.0
        volume.settings = settings
        _tag(volume, ("PRO_Exposure",), "Lights")


def _dress_floors():
    """Kit floor tiles over the cube decks, by the tile's measured size.
    Look only: collision stays with the cubes underneath."""
    mesh = _asset(MESH["floor"])
    if mesh is None:
        return
    extent = mesh.get_bounds().box_extent
    size_x, size_y = extent.x * 2.0 / 100.0, extent.y * 2.0 / 100.0
    if size_x < 0.5 or size_y < 0.5:
        print("[ship] floor tile measures {:.2f} x {:.2f} m: not tiling".format(size_x, size_y))
        return
    placed = 0
    for name in ("MainStreet", "Galley", "Commons", "BayC"):
        x0, y0, x1, y1, _ = ROOMS[name]
        nx, ny = int((x1 - x0) / size_x), int((y1 - y0) / size_y)
        for ix in range(nx):
            for iy in range(ny):
                tile = _prop("floor", x0 + (ix + 0.5) * size_x, y0 + (iy + 0.5) * size_y, 0.0, 0, (), "Floor")
                if tile is not None:
                    _try(lambda t=tile: t.static_mesh_component.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION), "tile collision")
                    # The tile's top goes to deck level, not its base.
                    tile.add_actor_world_offset(unreal.Vector(0, 0, -extent.z * 2.0 + 0.5), False, False)
                    placed += 1
    print("[ship] {} floor tiles of {:.2f} x {:.2f} m".format(placed, size_x, size_y))


def _clear_built():
    removed = 0
    for actor in unreal.EditorLevelLibrary.get_all_level_actors():
        if any(str(tag) == BUILT for tag in actor.tags):
            unreal.EditorLevelLibrary.destroy_actor(actor)
            removed += 1
    return removed


def _set_game_mode():
    cls = _try(lambda: unreal.load_object(None, SHIP_GAME_MODE), "load game mode")
    if cls is None:
        print("[ship] {} is not built yet: build the C++ and run this again to set the game mode".format(SHIP_GAME_MODE))
        return
    world = unreal.EditorLevelLibrary.get_editor_world()
    settings = world.get_world_settings() if world else None
    if settings is None:
        print("[ship] no WorldSettings: game mode NOT set")
        return
    _try(lambda: settings.set_editor_property("default_game_mode", cls), "set game mode")
    if settings.get_editor_property("default_game_mode") == cls:
        print("[ship] game mode = " + SHIP_GAME_MODE)


def run(rebuild=True):
    if unreal is None:
        print("[ship] run() needs the Unreal editor; use --check outside it")
        return False
    if unreal.EditorAssetLibrary.does_asset_exist(SHIP_MAP):
        if not unreal.EditorLevelLibrary.load_level(SHIP_MAP):
            print("[ship] could not open " + SHIP_MAP)
            return False
        if not rebuild:
            print("[ship] the map exists and rebuild=False: only the game mode is refreshed")
            _set_game_mode()
            unreal.EditorLevelLibrary.save_current_level()
            return True
    elif not unreal.EditorLevelLibrary.new_level(SHIP_MAP):
        print("[ship] new_level failed for " + SHIP_MAP)
        return False
    print("[ship] removed {} actors from the last build".format(_clear_built()))
    _count["actors"] = 0
    _build_structure()
    _build_lights()
    _build_rooms()
    _build_well()
    _build_people_and_stage()
    _dress_floors()
    _set_game_mode()
    unreal.EditorLevelLibrary.save_current_level()
    print("[ship] built {} actors into {}".format(_count["actors"], SHIP_MAP))
    if _missing:
        print("[ship] {} thing(s) were missing and have stand-ins or were left out (listed above)".format(len(_missing)))
    return True


if __name__ == "__main__" and unreal is None:
    sys.exit(check_layout() if "--check" in sys.argv else (print(__doc__) or 0))
