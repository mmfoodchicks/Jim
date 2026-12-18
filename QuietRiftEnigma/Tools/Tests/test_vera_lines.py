"""VERA's authored line table (QRVeraLines.cpp) against the Design Bible.

    python3 -I test_vera_lines.py

Every event has a line in all ten tones, keys are unique, the completed-study
lines match the preview table in Docs/UI/ATLAS/ATLAS_VERA.md word for word,
urgent lines lead with the fact, and no line names a subject or story thread.
"""
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, "..", "..", ".."))
LINES = os.path.join(ROOT, "QuietRiftEnigma", "Source", "QuietRiftEnigma", "Private", "QRVeraLines.cpp")
BIBLE = os.path.join(ROOT, "Docs", "UI", "ATLAS", "ATLAS_VERA.md")

TONES = ["Professional", "Endearing", "Sassy", "Sarcastic", "Motherly",
         "Flirtatious", "Military", "Enthusiastic", "Unhinged", "Minimalist"]
EVENTS = ["StudyComplete", "HealthCritical", "JournalOpen"]
FORBIDDEN = re.compile(r"clan|remnant|vanguard|concordat|crash|ship|jupiter|\d", re.I)

failures = 0


def check(ok, what):
    global failures
    print(("  ok   " if ok else "  FAIL ") + what)
    if not ok:
        failures += 1


source = open(LINES, encoding="utf-8").read()
entries = re.findall(r'NSLOCTEXT\("QRVera",\s*"([^"]+)",\s*"((?:[^"\\]|\\.)*)"\)', source)
keys = [k for k, _ in entries]
text = dict(entries)
check(len(keys) == len(set(keys)), f"{len(keys)} localization keys, all unique")

for event in EVENTS:
    missing = [t for t in TONES if f"{event}.{t}" not in text]
    check(not missing, f"{event}: all ten tones" + (f" (missing {missing})" if missing else ""))
check(all(f"Tone.{t}" in text for t in TONES), "tone labels for the picker")

bible = open(BIBLE, encoding="utf-8").read()
rows = dict(re.findall(r"^\|\s*(\w+)\s*\|[^|]*\|\s*([^|]+?)\s*\|\s*$", bible, re.M))
mismatch = [t for t in TONES if rows.get(t) != text.get(f"StudyComplete.{t}")]
check(not mismatch, "study lines match the Bible preview table" + (f" (differs: {mismatch})" if mismatch else ""))

check(all(text[f"HealthCritical.{t}"].lower().startswith("health critical") for t in TONES),
      "every urgent line leads with 'Health critical'")
spoken = {k: v for k, v in text.items() if not k.startswith(("Tone.", "Frequency."))}
leaks = [k for k, v in spoken.items() if FORBIDDEN.search(v)]
check(not leaks, "no story names or invented numbers" + (f" ({leaks})" if leaks else ""))
long_lines = [k for k, v in spoken.items() if len(v) > 80]
check(not long_lines, "every line fits one subtitle row (80 chars)" + (f" ({long_lines})" if long_lines else ""))
check(text["StudyComplete.Minimalist"] == "Logged." and len(text["HealthCritical.Minimalist"]) <= 20,
      "Minimalist stays minimal")

print("\nall passed" if not failures else f"\n{failures} FAILED")
sys.exit(1 if failures else 0)
