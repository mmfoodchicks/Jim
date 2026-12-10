"""
Quiet Rift: Enigma -- offline /Game/ asset path checker (audit D8-1).

Scans the editor/Blender scripts and the C++ source for /Game/... paths
and reports every one with no asset (or folder) under Content/. No
Unreal needed: run it after a Fab pack re-layout, before blaming the
editor for "missing" content.

    python QuietRiftEnigma/Tools/qr_check_asset_paths.py
    python QuietRiftEnigma/Tools/qr_check_asset_paths.py --all   # also list allowlisted hits

Matching is case-folded (UE package paths are case-insensitive; Linux
file systems are not). Known non-assets -- probe lists, output folders,
prefix strings built at runtime, comment text -- go in
qr_check_asset_paths_allow.txt next to this file: one path prefix per
line, '#' comments allowed. Exit code 1 only when a miss is not
allowlisted.
"""

import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
PROJECT = os.path.dirname(HERE)
CONTENT = os.path.join(PROJECT, "Content")
ALLOW_FILE = os.path.join(HERE, "qr_check_asset_paths_allow.txt")

SCAN_DIRS = [
    (os.path.join(PROJECT, "Tools"), (".py",)),
    (os.path.join(PROJECT, "Source"), (".cpp", ".h")),
]
PATH_RE = re.compile(r"/Game/[A-Za-z0-9_\-/.]+")


def _content_index():
    """Lower-cased Content-relative paths of every asset (no extension) and folder."""
    known = set()
    for root, dirs, files in os.walk(CONTENT):
        rel_root = os.path.relpath(root, CONTENT).replace(os.sep, "/")
        rel_root = "" if rel_root == "." else rel_root
        if rel_root:
            known.add(rel_root.lower())
        for f in files:
            stem, ext = os.path.splitext(f)
            if ext.lower() in (".uasset", ".umap"):
                known.add((rel_root + "/" + stem if rel_root else stem).lower())
    return known


def _normalize(raw):
    """'/Game/A/B/SM_X.SM_X' -> 'a/b/sm_x' (object suffix, _C and trailing junk dropped)."""
    p = raw.rstrip("/.")
    p = p[len("/Game/"):]
    head, _, leaf = p.rpartition("/")
    if "." in leaf:
        leaf = leaf.split(".", 1)[0]
    p = head + "/" + leaf if head else leaf
    if p.endswith("_C"):
        p = p[:-2]
    return p.lower()


def _load_allow():
    out = []
    if os.path.isfile(ALLOW_FILE):
        with open(ALLOW_FILE, encoding="utf-8") as fh:
            for line in fh:
                line = line.split("#", 1)[0].strip()
                if line:
                    out.append(line.lower())
    return out


def main(argv):
    show_all = "--all" in argv
    if not os.path.isdir(CONTENT):
        print("[path-check] no Content/ folder at {}".format(CONTENT))
        return 2
    known = _content_index()
    allow = _load_allow()

    misses, allowed = [], []
    for base, exts in SCAN_DIRS:
        for root, _, files in os.walk(base):
            for f in files:
                if not f.endswith(exts):
                    continue
                path = os.path.join(root, f)
                try:
                    text = open(path, encoding="utf-8-sig", errors="replace").read()
                except OSError:
                    continue
                for n, line in enumerate(text.splitlines(), 1):
                    for m in PATH_RE.finditer(line):
                        raw = m.group(0)
                        norm = _normalize(raw)
                        if not norm or norm in known:
                            continue
                        rel = os.path.relpath(path, PROJECT).replace(os.sep, "/")
                        hit = (rel, n, raw)
                        game = "/game/" + norm
                        if any(game.startswith(a) for a in allow):
                            allowed.append(hit)
                        else:
                            misses.append(hit)

    for rel, n, raw in misses:
        print("MISSING  {}:{}  {}".format(rel, n, raw))
    if show_all:
        for rel, n, raw in allowed:
            print("allowed  {}:{}  {}".format(rel, n, raw))
    print("[path-check] {} missing, {} allowlisted".format(len(misses), len(allowed)))
    return 1 if misses else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
