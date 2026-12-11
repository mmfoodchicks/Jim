"""
qr_fetch_ground_scans.py -- download the scanned ground texture sets the
biome ground families use (qr_flora_catalog.GROUND_FAMILIES) into the
repo's scan library, ready for the UE ground material.

Plain Python 3 (no bpy, no unreal). Every layer of every ground family
("soil", "soil_b", "slope") names a Poly Haven texture scan
("pht:<id>"). Each scan is fetched ONCE (several families share a rock
set) and written in the same layout and naming as the existing
ambientCG families of the scan library:

    QuietRiftEnigma/Content/QuietRift/ScanTextures/<Folder>/T_<Folder>_<Map>.jpg
        <Folder> = the Poly Haven id in CamelCase (rock_ground_02 -> RockGround02)
        <Map>    = Color | NormalGL | Roughness | AmbientOcclusion | Displacement

Poly Haven map -> library map:
    Diffuse      -> Color             (sRGB, bytes kept as downloaded)
    nor_gl       -> NormalGL          (OpenGL convention, bytes kept;
                                       qr_import_scan_textures flips green in UE)
    Rough        -> Roughness         (greyscale, 8-bit L, 1024 px)
    AO           -> AmbientOcclusion  (greyscale, 8-bit L, 1024 px)
    Displacement -> Displacement      (greyscale, 8-bit L, 1024 px)
Colour and normal keep the full download resolution (2k: the visible
grain the player walks on). The greyscale maps only drive roughness, AO
and the blend / cavity masks of the ground material, so they are stored
at 1024 px to keep the repo light (--grey-px to change).
When a set has no separate Rough / AO map, they are split out of its ARM
map (R = AO, G = roughness). Maps that exist nowhere are skipped.

It also writes ScanTextures/QR_GroundScanStats.json: the mean linear
luminance and mean sRGB colour of every Color map, and the percentiles
of its Displacement (full and macro scale) and AO maps (plain and
high-passed: the cracks). The UE ground material uses it to
re-dye a scan to its canon colour while keeping the scan's own
light/dark grain, and to centre its blend masks on each scan's real
height distribution (qr_ground_materials.py).

Downloads (Poly Haven API JSON + JPGs) land in a dedicated cache,
QuietRiftEnigma/Saved/QRArtCache/ground_scans/<id>/<res>/ (gitignored),
via curl, the same way qr_pbr_pipeline does. Nothing downloaded is ever
executed. Run it isolated (it parses downloaded files):

    python3 -I qr_fetch_ground_scans.py              # every family, 2k
    python3 -I qr_fetch_ground_scans.py GroundBasalt # one family
    python3 -I qr_fetch_ground_scans.py --res 1k     # smaller set
    python3 -I qr_fetch_ground_scans.py --force      # rewrite from the cache

Idempotent: a scan whose five library JPGs already exist is skipped
(stats are still refreshed). Needs Pillow + numpy for the greyscale
conversion and the stats; without them the greyscale maps are copied
as downloaded and the stats file is not written.

All sources are CC0 (credited in ART_CREDITS.md, "Nature pass").
"""

import json
import os
import shutil
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
PROJECT = os.path.normpath(os.path.join(HERE, "..", ".."))
SCAN_ROOT = os.path.join(PROJECT, "Content", "QuietRift", "ScanTextures")
CACHE = os.path.join(PROJECT, "Saved", "QRArtCache", "ground_scans")
STATS = os.path.join(SCAN_ROOT, "QR_GroundScanStats.json")

sys.path.insert(0, HERE)
import qr_flora_catalog as FC  # noqa: E402  (pure data, no engine imports)

try:
    import numpy as np
    from PIL import Image
    HAVE_PIL = True
except Exception:          # pragma: no cover - degraded mode
    HAVE_PIL = False

LAYER_KEYS = ("soil", "soil_b", "slope")

# Poly Haven files-API key -> (library map name, greyscale?)
PH_MAPS = (
    ("Diffuse", "Color", False),
    ("nor_gl", "NormalGL", False),
    ("Rough", "Roughness", True),
    ("AO", "AmbientOcclusion", True),
    ("Displacement", "Displacement", True),
)
LIB_MAPS = [m for _k, m, _g in PH_MAPS]
GREY_PX = 1024      # greyscale maps are stored at most this size


def folder_for(src):
    """'pht:rock_ground_02' -> 'RockGround02' (library folder / asset stem)."""
    pid = src.split(":", 1)[1]
    return "".join(p[:1].upper() + p[1:] for p in pid.split("_") if p)


def family_sources(families=None):
    """{src: [(family, layer), ...]} for the requested ground families."""
    out = {}
    for fam, spec in sorted(FC.GROUND_FAMILIES.items()):
        if families and fam not in families:
            continue
        for key in LAYER_KEYS:
            layer = spec.get(key)
            if not layer:
                continue
            src = layer["src"]
            if not src.startswith("pht:"):
                print("[ground] {} {}: {} is not a Poly Haven texture -- skipped"
                      .format(fam, key, src))
                continue
            out.setdefault(src, []).append((fam, key))
    return out


def _curl(url, dest=None):
    cmd = ["curl", "-sfL", "--retry", "3", "--connect-timeout", "30", url]
    if dest:
        os.makedirs(os.path.dirname(dest), exist_ok=True)
        cmd += ["-o", dest + ".part"]
    r = subprocess.run(cmd, capture_output=True)
    if r.returncode != 0:
        raise RuntimeError("download failed ({}): {}".format(r.returncode, url))
    if dest:
        os.replace(dest + ".part", dest)
    return r.stdout


def _fetch_set(pid, res):
    """Download the jpg maps of one Poly Haven texture set into the
    cache; returns {ph_key: path}."""
    d = os.path.join(CACHE, pid, res)
    os.makedirs(d, exist_ok=True)
    api = os.path.join(d, "files.json")
    if not os.path.exists(api):
        _curl("https://api.polyhaven.com/files/{}".format(pid), api)
    files = json.load(open(api, encoding="utf-8"))
    got = {}
    for key in [k for k, _m, _g in PH_MAPS] + ["arm"]:
        entry = files.get(key, {}).get(res, {}).get("jpg")
        if not entry or "url" not in entry:
            continue
        url = entry["url"]
        if not url.startswith("https://dl.polyhaven.org/"):
            print("[ground]   {} {}: unexpected host, skipped ({})".format(pid, key, url))
            continue
        p = os.path.join(d, "{}_{}.jpg".format(pid, key))
        if not os.path.exists(p):
            _curl(url, p)
            time.sleep(0.5)        # polite
        got[key] = p
    return got


def _write_grey(src_path, dst_path, channel=None, max_px=None):
    """Store a greyscale map as an 8-bit L JPG of at most max_px
    (channel: pick one band of an RGB map, e.g. ARM). Falls back to a
    byte copy without PIL."""
    if not HAVE_PIL:
        if channel is not None:
            return False
        shutil.copyfile(src_path, dst_path)
        return True
    im = Image.open(src_path)
    if channel is not None:
        im = im.convert("RGB").getchannel(channel)
    elif im.mode != "L":
        im = im.convert("L")
    max_px = max_px or GREY_PX
    if max(im.size) > max_px:
        im.thumbnail((max_px, max_px), Image.LANCZOS)
    im.save(dst_path, "JPEG", quality=95, optimize=True)
    return True


def install_set(src, res="2k", force=False):
    """Fetch one scan and write its library JPGs. Returns the folder."""
    pid = src.split(":", 1)[1]
    folder = folder_for(src)
    out_dir = os.path.join(SCAN_ROOT, folder)
    targets = {m: os.path.join(out_dir, "T_{}_{}.jpg".format(folder, m)) for m in LIB_MAPS}
    if not force and all(os.path.exists(p) for p in targets.values()):
        print("[ground] {:<28s} up to date ({})".format(folder, pid))
        return folder
    got = _fetch_set(pid, res)
    os.makedirs(out_dir, exist_ok=True)
    wrote = []
    for key, lib, grey in PH_MAPS:
        dst = targets[lib]
        if key in got:
            if grey:
                _write_grey(got[key], dst)
            else:
                shutil.copyfile(got[key], dst)
            wrote.append(lib)
        elif key in ("Rough", "AO") and "arm" in got:
            if _write_grey(got["arm"], dst, channel="G" if key == "Rough" else "R"):
                wrote.append(lib + "(arm)")
    missing = [m for m in LIB_MAPS if not os.path.exists(targets[m])]
    print("[ground] {:<28s} {} <- {} {}".format(
        folder, ",".join(wrote) or "-", pid,
        "(missing: {})".format(",".join(missing)) if missing else ""))
    return folder


QUANTILES = (2, 5, 10, 15, 20, 25, 30, 35, 40, 45, 50, 55, 60, 65, 70, 75, 80,
             85, 90, 92, 94, 95, 96, 98)


def _grey_quantiles(path, px=256):
    """{"<p>": value 0..1} percentiles of a greyscale map, box-reduced to
    px first (px=64 ~ the 1024 px map's mip 4, which is what the ground
    material's macro masks sample). The material centres its masks on
    these, so every scan blends by area the same way."""
    if not (HAVE_PIL and os.path.exists(path)):
        return None
    im = Image.open(path).convert("L")
    im = im.resize((px, px), Image.BOX)
    a = np.asarray(im, dtype=np.float64) / 255.0
    return {str(q): round(float(np.percentile(a, q)), 4) for q in QUANTILES}


def _highpass_quantiles(path, px=256, blur_px=8):
    """Percentiles of (blurred - original) for a greyscale map: how much
    darker a pixel is than its neighbourhood. blur_px=8 of 256 matches
    mip 5 of the 1024 px map, the blur the ground material samples, so
    these pick the real cracks out of an AO map instead of its broad
    dark patches."""
    if not (HAVE_PIL and os.path.exists(path)):
        return None
    im = Image.open(path).convert("L").resize((px, px), Image.BOX)
    blur = im.resize((blur_px, blur_px), Image.BOX).resize((px, px), Image.BILINEAR)
    a = np.asarray(im, dtype=np.float64) / 255.0
    b = np.asarray(blur, dtype=np.float64) / 255.0
    return {str(q): round(float(np.percentile(b - a, q)), 4) for q in QUANTILES}


def color_stats(folder):
    """Mean linear luminance + mean sRGB colour of a Color map, plus the
    percentiles of its Displacement and AO maps."""
    p = os.path.join(SCAN_ROOT, folder, "T_{}_Color.jpg".format(folder))
    if not (HAVE_PIL and os.path.exists(p)):
        return None
    im = Image.open(p).convert("RGB")
    im.thumbnail((256, 256))
    a = np.asarray(im, dtype=np.float64) / 255.0
    lin = np.where(a <= 0.04045, a / 12.92, ((a + 0.055) / 1.055) ** 2.4)
    lum = lin @ np.array([0.2126, 0.7152, 0.0722])
    out = {"mean_lum_linear": round(float(lum.mean()), 5),
           "mean_srgb": [round(float(x), 4) for x in a.reshape(-1, 3).mean(axis=0)]}
    for key, lib, px in (("disp_q", "Displacement", 256),
                         ("disp_mq", "Displacement", 64),
                         ("ao_q", "AmbientOcclusion", 256)):
        q = _grey_quantiles(os.path.join(SCAN_ROOT, folder,
                                         "T_{}_{}.jpg".format(folder, lib)), px)
        if q:
            out[key] = q
    hp = _highpass_quantiles(os.path.join(SCAN_ROOT, folder,
                                          "T_{}_AmbientOcclusion.jpg".format(folder)))
    if hp:
        out["ao_hp_q"] = hp
    return out


def run(families=None, res="2k", force=False):
    srcs = family_sources(families)
    print("[ground] {} scan set(s) for {} family(ies) at {}".format(
        len(srcs), len(families) if families else len(FC.GROUND_FAMILIES), res))
    failed = []
    for src in sorted(srcs):
        try:
            install_set(src, res=res, force=force)
        except Exception as e:      # keep going; report at the end
            failed.append(src)
            print("[ground] {} FAILED: {}".format(src, e))
    # Stats for every library folder a family uses (all families, so a
    # partial run never drops entries).
    stats = {}
    if os.path.exists(STATS):
        try:
            stats = json.load(open(STATS, encoding="utf-8"))
        except ValueError:
            stats = {}
    for src in sorted(family_sources(None)):
        folder = folder_for(src)
        st = color_stats(folder)
        if st:
            st["source"] = src
            stats[folder] = st
    if HAVE_PIL and stats:
        with open(STATS, "w", encoding="utf-8") as f:
            json.dump(stats, f, indent=1, sort_keys=True)
            f.write("\n")
        print("[ground] stats -> {}".format(STATS))
    if failed:
        print("[ground] FAILED: {}".format(", ".join(failed)))
    return not failed


if __name__ == "__main__":
    args = sys.argv[1:]
    res = "2k"
    if "--res" in args:
        i = args.index("--res")
        res = args[i + 1]
        del args[i:i + 2]
    if "--grey-px" in args:
        i = args.index("--grey-px")
        GREY_PX = int(args[i + 1])
        del args[i:i + 2]
    force = "--force" in args
    args = [a for a in args if a != "--force"]
    bad = [a for a in args if a not in FC.GROUND_FAMILIES]
    if bad:
        sys.exit("unknown ground family: {} (have: {})".format(
            ", ".join(bad), ", ".join(sorted(FC.GROUND_FAMILIES))))
    sys.exit(0 if run(args or None, res=res, force=force) else 1)
