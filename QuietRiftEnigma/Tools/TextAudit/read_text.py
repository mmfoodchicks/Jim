#!/usr/bin/env python3
"""Every line a player can read, in one list, with the counts that section 9 of
Docs/Writing/No_AI_Tells_Directive.md asks for.

    python3 Tools/TextAudit/read_text.py                     counts per pattern
    python3 Tools/TextAudit/read_text.py --file QRPaperRules  the lines of matching files
    python3 Tools/TextAudit/read_text.py --find "not just"    lines with a pattern (regular expression)
    python3 Tools/TextAudit/read_text.py --names              default names still in use
    python3 Tools/TextAudit/read_text.py --by-file            how much text each file holds
    python3 Tools/TextAudit/read_text.py --root DIR           the same for another copy of the project
    python3 Tools/TextAudit/read_text.py --against DIR        old line, new line, for every line that differs from
                                                              the copy in DIR (Markdown; brand new lines at the end)

It reads string literals in C++ (joined over line breaks) and the text columns
of the data tables. Logs, asset paths, editor-only words, comments and the
tables that only hold design notes are left out. A literal nobody can see in the game may still slip in; the list is there
to be read by a person.
"""
import argparse
import csv
import difflib
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parents[2]
SKIP_FILES = re.compile(r"(CheatManager|CompileCheck|Intermediate|QRBootLog|QRGameplayTags|"
                        r"DT_Items_Master|DT_Armory|DT_EcologyID|DT_POIArche|DT_ReferenceComp|DT_Research\.csv)")
LINE_OUT = re.compile(r"\b(UE_LOG|UE_LOGFMT|check|checkf|ensure|ensureMsgf|UPROPERTY|UFUNCTION|UCLASS|USTRUCT|UENUM|UMETA|UPARAM|"
                      r"static_assert|LoadObject|SCENE_QUERY_STAT|DEFINE_LOG|TAutoConsoleVariable|FAutoConsoleCommand|LogWarn|Path\s*=)")
LITERAL = re.compile(r'(?:TEXT\()?"((?:[^"\\]|\\.)*)"\)?')
# What the directive tells us to count, and more of its section 2 and 3.
PATTERNS = [
    ("the way", r"\bthe way\b"), ("as if", r"\bas if\b"), ("like a", r"\blike an?\b"), ("wasn't", r"\bwasn'?t\b|\bwas not\b"),
    ("not just", r"\bnot (just|only|merely)\b"), ("didn't answer", r"\b(didn'?t|did not|doesn'?t|does not) answer"),
    ("said nothing", r"\b(said|says) nothing\b|\bnobody (said|says)\b"), ("silence", r"\bsilen(ce|t)\b"),
    ("without looking", r"\bwithout looking\b"), ("both hands", r"\bboth hands\b"), ("breath", r"\bbreath\b"), ("jaw", r"\bjaws?\b"),
    ("something", r"\bsomething\b"), ("just", r"\bjust\b"), ("quiet", r"\bquiet(ly)?\b"), ("said it", r"\b(said|says) it\b"),
    ("somehow", r"\bsomehow\b"), ("only", r"\bonly\b"), ("small", r"\bsmall\b"), ("soft", r"\bsoft(ly)?\b"),
    ("em dash", "\u2014|\\\\u2014| -- "), ("semicolon", r";(?!\s*$)"),
    ("not X. It is Y", r"\b(is|are|was|were)(n'?t| not) [^.;:!?]{2,60}[.;,:] (it|they|that|this|he|she|but) ?(is|are|was|were|'s|'re)?\b"),
    ("X, not Y", r", not (a |an |the )?\w+"),
    ("three in a row", r"\b\w+, \w+(,)? and \w+\b"),
    ("nobody / no one", r"\b(nobody|no one)\b"), ("still", r"\bstill\b"), ("first time", r"\bfirst time\b"),
    ("any more", r"\bany ?more\b"), ("inflated", r"\b(crucial|pivotal|robust|seamless|realm|tapestry|testament|unlock|elevate|leverage|harness the)\b"),
]
DEFAULT_NAMES = ("Elara Elena Elias Mara Mira Lyra Aria Luna Nova Kira Kael Kai Sage Aris Amara Lena Maya Clara Eleanor Evelyn "
                 "Marcus Voss Vance Vex Thorne Blackwood Calder Chen Vasquez Okafor Petrova").split()


def visible(text):
    """A person could read this: a few words, or one with a capital and a full stop."""
    if re.search(r"^/(Game|Engine|Script)|\\\\|\.uasset|^[A-Z0-9_]+$|^\w+::|^\[QR", text):
        return False
    plain = re.sub(r"%[-+0-9.*]*\w|\{\d+\}|\\n", " ", text)
    return len(re.findall(r"[A-Za-z][a-z']+", plain)) >= 2 or bool(re.match(r'^[A-Z][a-z]+[.!?]$', plain))


def cpp(path):
    out, pending, start, last_end = [], "", 0, -9
    in_block = False
    for number, raw in enumerate(path.read_text(encoding="utf-8", errors="replace").splitlines(), 1):
        line = raw
        if in_block:
            if "*/" not in line:
                continue
            line = line.split("*/", 1)[1]
            in_block = False
        stripped = line.strip()
        if stripped.startswith(("//", "*", "#")):
            continue
        if "/*" in stripped and "*/" not in stripped:
            in_block = True
            line = line.split("/*", 1)[0]
        if LINE_OUT.search(line):
            continue
        # Drop a comment that follows the code, not a // inside a literal.
        code = re.sub(r'//(?=(?:[^"\\]|\\.|"(?:[^"\\]|\\.)*")*$)[^"]*$', "", line)
        loc = re.search(r'(NSLOCTEXT|LOCTEXT)\(', code)
        parts = LITERAL.findall(code)
        if loc:   # keys are not text
            code2 = re.sub(r'NSLOCTEXT\(\s*"[^"]*"\s*,\s*"[^"]*"\s*,', "(", code)
            code2 = re.sub(r'LOCTEXT\(\s*"[^"]*"\s*,', "(", code2)
            parts = LITERAL.findall(code2)
        for i, part in enumerate(parts):
            joined = i == 0 and stripped.startswith(("\"", "TEXT(\"")) and number == last_end + 1 and pending
            if joined:
                pending += part
            else:
                if pending and visible(pending):
                    out.append((start, pending))
                pending, start = part, number
            last_end = number
    if pending and visible(pending):
        out.append((start, pending))
    return out


def table(path):
    out = []
    with path.open(encoding="utf-8-sig", errors="replace", newline="") as f:
        for number, row in enumerate(csv.reader(f), 1):
            if number == 1:
                head = row
                continue
            for name, cell in zip(head, row):
                if re.search(r"(name|text|desc|notes|line|title|body|label|hint|prompt|summary)", name, re.I) and visible(cell):
                    out.append((number, cell))
    return out


def everything(only="", root=ROOT):
    files = sorted((root / "Source").rglob("*.h")) + sorted((root / "Source").rglob("*.cpp"))
    files += sorted((root / "Content/QuietRift/Data").rglob("*.csv"))
    for path in files:
        if SKIP_FILES.search(str(path)) or (only and not re.search(only, path.name)):
            continue
        for number, text in (table(path) if path.suffix == ".csv" else cpp(path)):
            yield path.relative_to(root), number, text


def against(old_root, root, only):
    """Every line that is not what it was, old beside new, by file."""
    def by_file(where):
        files = {}
        for path, _, text in everything(only, where):
            files.setdefault(path.name, []).append(text)
        return files
    def cell(text):
        return re.sub(r"\s+", " ", text.replace("\\n", " ").replace('\\"', '"')).replace("|", "/").strip()
    before, after = by_file(old_root), by_file(root)
    # A file that got a new name with its texts in it is still the same file.
    for gone in [n for n in before if n not in after]:
        best = max((n for n in after if n not in before),
                   key=lambda n: difflib.SequenceMatcher(None, before[gone], after[n]).ratio(), default=None)
        if best and difflib.SequenceMatcher(None, gone, best).ratio() > 0.6:
            before[best] = before.pop(gone)
    changed, fresh = [], []
    for name in sorted(after):
        old, new = before.get(name, []), after[name]
        if not old:
            fresh.append((name, len(new)))
            continue
        rows = []
        for what, a1, a2, b1, b2 in difflib.SequenceMatcher(None, old, new, autojunk=False).get_opcodes():
            if what == "equal":
                continue
            left, right = old[a1:a2], new[b1:b2]
            while left or right:
                if left and right:
                    # Lines were put in between: each old one goes with the new one most like it.
                    score = [difflib.SequenceMatcher(None, left[0], r).ratio() for r in right]
                    at = 0 if len(left) == len(right) else max(range(len(right)), key=score.__getitem__)
                    rows.append((left.pop(0), right.pop(at)))
                elif left:
                    rows.append((left.pop(0), "(gone)"))
                else:
                    rows.append(("(new)", right.pop(0)))
        if rows:
            changed.append((name, rows))
    print(f"{sum(len(r) for _, r in changed)} lines differ in {len(changed)} files.\n")
    for name, rows in changed:
        print(f"## {name}\n\n| Before | Now |\n|---|---|")
        for a, b in rows:
            print(f"| {cell(a)} | {cell(b)} |")
        print()
    if fresh:
        print("## Files that are new\n")
        for name, count in fresh:
            print(f"- {name}: {count} lines")


def main():
    ask = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ask.add_argument("--file", default="")
    ask.add_argument("--find", default="")
    ask.add_argument("--names", action="store_true")
    ask.add_argument("--by-file", action="store_true")
    ask.add_argument("--no-tables", action="store_true")
    ask.add_argument("--root", type=pathlib.Path, default=ROOT)
    ask.add_argument("--against", type=pathlib.Path)
    got = ask.parse_args()
    if got.against:
        against(got.against.resolve(), got.root.resolve(), got.file)
        return
    lines = [(p, n, t) for p, n, t in everything(got.file, got.root.resolve()) if not (got.no_tables and p.suffix == ".csv")]
    if got.find or got.names:
        what = re.compile(got.find or r"\b(" + "|".join(DEFAULT_NAMES) + r")\b", 0 if got.names else re.I)
        lines = [x for x in lines if what.search(x[2])]
    if got.find or got.names or (got.file and not got.by_file):
        for path, number, text in lines:
            print(f"{path.name}:{number}: {text}")
        print(f"-- {len(lines)} line(s)", file=sys.stderr)
        return
    if got.by_file:
        words = {}
        for path, _, text in lines:
            have = words.setdefault(path.name, [0, 0])
            have[0] += 1
            have[1] += len(text.split())
        for name, (count, total) in sorted(words.items(), key=lambda x: -x[1][1]):
            print(f"{total:6d} words {count:5d} lines  {name}")
        return
    print(f"{len(lines)} lines, {sum(len(t.split()) for _, _, t in lines)} words")
    for name, pattern in PATTERNS:
        hits = sum(len(re.findall(pattern, t, re.I)) for _, _, t in lines)
        print(f"{hits:6d}  {name}")


if __name__ == "__main__":
    main()
