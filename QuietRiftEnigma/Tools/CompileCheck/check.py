#!/usr/bin/env python3
"""Type-check the game's C++ without Unreal.

    python3 Tools/CompileCheck/check.py                 every module
    python3 Tools/CompileCheck/check.py --module QRItems
    python3 Tools/CompileCheck/check.py --files QRCharacter.cpp QRHUD.cpp
    python3 Tools/CompileCheck/check.py --unity         also one file per module (name clashes)
    python3 Tools/CompileCheck/check.py --link          also undefined functions and missing exports
    python3 Tools/CompileCheck/check.py --config shipping

uht.py checks the reflection macros and writes the generated headers, then
clang compiles every source against the hand-written stubs in stubs/. The
stubs only declare what this project uses. An error about an engine name that
does not exist may mean the stub is missing it: check the real API, then add
it. Never loosen a stub just to make code pass. See README.md.
"""
import argparse
import concurrent.futures as cf
import hashlib
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
import threading
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import uht  # noqa: E402

CLANG = os.environ.get("QR_CLANG", "clang++")

DEFINES = {
    "editor": dict(UE_BUILD_DEVELOPMENT=1, UE_BUILD_SHIPPING=0, UE_BUILD_TEST=0, UE_BUILD_DEBUG=0, WITH_EDITOR=1,
                   WITH_EDITORONLY_DATA=1, WITH_DEV_AUTOMATION_TESTS=1, WITH_AUTOMATION_TESTS=1, ENABLE_DRAW_DEBUG=1, DO_CHECK=1,
                   UE_GAME=0, UE_EDITOR=1),
    "shipping": dict(UE_BUILD_DEVELOPMENT=0, UE_BUILD_SHIPPING=1, UE_BUILD_TEST=0, UE_BUILD_DEBUG=0, WITH_EDITOR=0,
                     WITH_EDITORONLY_DATA=0, WITH_DEV_AUTOMATION_TESTS=0, WITH_AUTOMATION_TESTS=0, ENABLE_DRAW_DEBUG=0, DO_CHECK=0,
                     UE_GAME=1, UE_EDITOR=0),
}
COMMON = dict(PLATFORM_WINDOWS=1, UE_SERVER=0, WITH_SERVER_CODE=1, ENGINE_MAJOR_VERSION=5, ENGINE_MINOR_VERSION=7)

# What MSVC rejects under this project's settings, in clang's names.
WARNINGS = ["-Wno-everything",
            "-Wshadow", "-Wshadow-field-in-constructor", "-Wshadow-uncaptured-local",   # C4456 C4457 C4458 C4459
            "-Wundef",                                                                  # C4668
            "-Wreturn-type",                         # C4716
            "-Wdelete-incomplete", "-Wformat",
            "-Woverloaded-virtual",                  # C4263 C4264
            "-Wdeprecated-declarations"]             # C4996
ERRORS = ["-Werror=shadow", "-Werror=shadow-field-in-constructor", "-Werror=shadow-uncaptured-local", "-Werror=undef",
          "-Werror=return-type", "-Werror=delete-incomplete"]
# Not build errors, but worth reading.
LINT = ["-Wuninitialized", "-Wsometimes-uninitialized", "-Wconditional-uninitialized", "-Wself-assign",
        "-Wtautological-compare", "-Wtautological-constant-compare", "-Wdangling", "-Wparentheses", "-Wlogical-op-parentheses",
        "-Wbool-conversion", "-Wint-in-bool-context", "-Wunused-value", "-Wunused-comparison", "-Wunused-variable",
        "-Wunused-but-set-variable", "-Wunused-lambda-capture", "-Wunused-private-field", "-Wunused-function", "-Wswitch",
        "-Wfor-loop-analysis", "-Wloop-analysis", "-Wreorder-ctor", "-Winfinite-recursion", "-Wempty-body", "-Wmisleading-indentation",
        "-Wsign-compare", "-Wimplicit-int-float-conversion", "-Wunreachable-code", "-Wsuggest-override",
        "-Winconsistent-missing-override"]
IGNORE = re.compile(r"because its type does not have linkage")


# ── Stubs ────────────────────────────────────────────────────────────────

def give_bodies(text):
    """Template members get a trapping body: clang refuses to use an
    undefined template with a lambda or local struct, and the link pass
    needs something to emit. Line numbers do not change."""
    out, i, n = [], 0, len(text)
    stack = ["ns"]
    start = 0          # index in `out` where the current declaration begins
    decl = []

    def flush():
        decl.clear()

    while i < n:
        c = text[i]
        if c == "#" and "".join(decl).strip() == "":
            j = i
            while j < n:
                e = text.find("\n", j)
                e = n if e < 0 else e
                if text[e - 1] != "\\":
                    break
                j = e + 1
            out.append(text[i:e])
            i = e
            continue
        if text.startswith("//", i):
            e = text.find("\n", i)
            e = n if e < 0 else e
            out.append(text[i:e])
            i = e
            continue
        if text.startswith("/*", i):
            e = text.find("*/", i)
            e = n if e < 0 else e + 2
            out.append(text[i:e])
            i = e
            continue
        if c in "\"'":
            j = i + 1
            while j < n and text[j] != c:
                j += 2 if text[j] == "\\" else 1
            out.append(text[i:j + 1])
            decl.append(text[i:j + 1])
            i = j + 1
            continue
        if c == "(":
            depth, j = 0, i
            while j < n:
                if text[j] in "\"'":
                    q = text[j]
                    j += 1
                    while text[j] != q:
                        j += 2 if text[j] == "\\" else 1
                depth += (text[j] == "(") - (text[j] == ")")
                j += 1
                if depth == 0:
                    break
            out.append(text[i:j])
            decl.append(text[i:j])
            i = j
            continue
        if c == "{":
            d = "".join(decl)
            plain = re.sub(r"\([^()]*(\([^()]*(\([^()]*\)[^()]*)*\)[^()]*)*\)", "()", d)
            bare = plain
            for _ in range(4):
                bare = re.sub(r"<[^<>]*>", "", bare)
            if re.match(r"\s*(inline\s+)?namespace\b", d) or re.match(r'\s*extern\s*""?\s*C?"?\s*$', d) or d.strip().startswith('extern "C"'):
                kind = "ns"
            elif re.search(r"\b(class|struct|union)\b", bare) and "(" not in re.sub(r"\b(alignas|UE_\w+)\s*\(\)", "", bare):
                templ = d.strip().startswith("template") and not re.match(r"\s*template\s*<\s*>", d)
                kind = "tclass" if templ or stack[-1] == "tclass" else "class"
            else:
                depth, j = 0, i
                while j < n:
                    if text[j] in "\"'" and text[j - 1:j] not in tuple("0123456789"):
                        q = text[j]
                        j += 1
                        while j < n and text[j] != q:
                            j += 2 if text[j] == "\\" else 1
                    depth += (text[j] == "{") - (text[j] == "}")
                    j += 1
                    if depth == 0:
                        break
                out.append(text[i:j])
                i = j
                if "(" in plain and "=" not in re.sub(r"operator\s*[=!<>+\-*/%&|^]*=", "", re.sub(r"<[^;]*?>", "", plain)):
                    flush()
                else:
                    decl.append("{}")
                continue
            stack.append(kind)
            out.append(c)
            i += 1
            flush()
            continue
        if c == "}":
            if len(stack) > 1:
                stack.pop()
            out.append(c)
            i += 1
            flush()
            continue
        if c == ";":
            d = "".join(decl)
            s = d.strip()
            body = False
            if "(" in s and (stack[-1] == "tclass" or s.startswith("template")) and not re.match(r"template\s*<\s*>", s):
                core = re.sub(r"^(template\s*<.*?>\s*(?=[\w:~]))", "", s)
                head = s[:s.rfind("(")]
                if not re.search(r"=\s*(0|default|delete)\s*$", s) and not re.match(r"(typedef|using|friend|static_assert|extern|class|struct|enum)\b", core) \
                        and not re.match(r"\w+\s*\([^)]*\)\s*->", core) and not re.search(r"\(\s*\*|\(\s*\w+::\*", s) and "UPROPERTY" not in s and re.search(r"[\w>\]~=+\-*/!<>&|^%,)(\]]\s*$", head):
                    body = True
            out.append("{ __builtin_trap(); }" if body else ";")
            i += 1
            flush()
            continue
        if c == ":" and "".join(decl).strip() in ("public", "protected", "private"):
            out.append(c)
            i += 1
            flush()
            continue
        out.append(c)
        decl.append(c)
        i += 1
    return "".join(out)


def prepare_stubs(src, dst):
    """Copy stubs/ with bodies added. Only rewrites what changed."""
    want = set()
    for d, _, files in os.walk(src):
        for f in files:
            if not f.endswith((".h", ".inl")):
                continue
            path = os.path.join(d, f)
            rel = os.path.relpath(path, src)
            want.add(rel)
            to = os.path.join(dst, rel)
            stamp = max(os.path.getmtime(path), os.path.getmtime(__file__))
            if os.path.exists(to) and os.path.getmtime(to) >= stamp:
                continue
            os.makedirs(os.path.dirname(to), exist_ok=True)
            with open(path, encoding="utf-8") as fh:
                text = give_bodies(fh.read())
            with open(to, "w", encoding="utf-8") as fh:
                fh.write(text)
    for d, _, files in os.walk(dst):
        for f in files:
            p = os.path.join(d, f)
            if os.path.relpath(p, dst) not in want:
                os.remove(p)
    return sorted(os.path.join(dst, m) for m in os.listdir(dst) if os.path.isdir(os.path.join(dst, m)))


# ── Modules ──────────────────────────────────────────────────────────────

class Module:
    def __init__(self, name, directory):
        self.name, self.dir = name, directory
        with open(os.path.join(directory, name + ".Build.cs"), encoding="utf-8") as f:
            text = uht.strip_comments(f.read())
        self.public, self.private = [], []
        for kind, out in (("Public", self.public), ("Private", self.private)):
            for m in re.finditer(kind + r"DependencyModuleNames\s*\.\s*(?:AddRange\s*\(\s*new[^{]*\{([^}]*)\}|Add\s*\(([^)]*)\))", text):
                out += re.findall(r'"([^"]+)"', m.group(1) or m.group(2) or "")
        self.sources = sorted(os.path.join(d, f) for d, _, fs in os.walk(directory) for f in fs if f.endswith(".cpp"))

    def include_dirs(self, own):
        """UBT adds the module root, its Public tree and (for itself) Private."""
        out = []
        pub, priv = os.path.join(self.dir, "Public"), os.path.join(self.dir, "Private")
        if os.path.isdir(pub):
            out.append(pub)
        else:
            out.append(self.dir)
        if own:
            out += [self.dir] + ([priv] if os.path.isdir(priv) else [])
        return out


# Module types UnrealBuildTool leaves out of a game build.
EDITOR_ONLY = {"Editor", "EditorNoCommandlet", "EditorAndProgram", "UncookedOnly", "DeveloperTool", "Developer"}


def module_types(root):
    """name -> Type, as the .uproject and the project's .uplugin files list them."""
    lists = [os.path.join(root, f) for f in os.listdir(root) if f.endswith(".uproject")]
    for d, _, fs in os.walk(os.path.join(root, "Plugins")):
        lists += [os.path.join(d, f) for f in fs if f.endswith(".uplugin")]
    out = {}
    for path in lists:
        with open(path, encoding="utf-8-sig") as f:
            out.update({m["Name"]: m.get("Type", "Runtime") for m in json.load(f).get("Modules", [])})
    return out


def closure(mod, modules):
    """Project modules visible to mod: its own lists plus their public ones."""
    seen, todo = [], list(mod.public) + list(mod.private)
    while todo:
        n = todo.pop(0)
        if n in modules and n not in seen and n != mod.name:
            seen.append(n)
            todo += modules[n].public
    return seen


def flags_for(mod, modules, a, stub_dirs):
    f = [CLANG, "-std=c++20", "-fms-extensions", "-fshort-wchar", "-fvisibility=hidden", "-fno-exceptions", "-ferror-limit=0",
         "-fno-caret-diagnostics", "-fdiagnostics-absolute-paths", "-fno-color-diagnostics", "-ftemplate-backtrace-limit=4"]
    f += WARNINGS + (LINT if a.lint else []) + ERRORS
    for k, v in {**COMMON, **DEFINES[a.config]}.items():
        f.append(f"-D{k}={v}")
    f.append(f'-DUE_MODULE_NAME="{mod.name}"')
    for n in modules:
        api = "__attribute__((visibility(\"default\")))" if n == mod.name else ""
        f.append(f"-D{n.upper()}_API={api}")
    for d in mod.include_dirs(True):
        f.append("-I" + d)
    f.append("-I" + os.path.join(a.out, "gen", mod.name))
    for n in closure(mod, modules):
        for d in modules[n].include_dirs(False):
            f.append("-I" + d)
        f.append("-I" + os.path.join(a.out, "gen", n))
    for d in stub_dirs:
        f += ["-isystem", d]
    f += ["-include", "EngineSharedPCH.h"]
    return f


DIAG = re.compile(r"^(?P<path>/[^:]+):(?P<line>\d+):(?P<col>\d+): (?P<kind>fatal error|error|warning|note): (?P<msg>.*)$")


# Each source is also parsed with these: uht.py then repeats every inherited data
# member in the class, so -Wshadow sees locals that hide one.
SHADOW_PASS = ["-DQR_SHADOW_PASS", "-fno-access-control"]


def init_capture(path, line, col):
    """[X = MoveTemp(X)]: MSVC accepts a capture named like the local it takes over."""
    with open(path, encoding="utf-8", errors="replace") as f:
        lines = f.read().split("\n")
    before = "\n".join(lines[max(0, line - 6):line - 1] + [lines[line - 1][:col - 1]])
    return before.rfind("[") > before.rfind("]") and re.match(r"\w+\s*=(?!=)", lines[line - 1][col - 1:]) is not None


class Cache:
    """Remembers sources that came out clean. The key is the command and the
    source; the proof is the content of every file clang read last time, so an
    edit to any header it includes checks it again. Paths are stored relative
    to the project and work folders: a frozen copy of the tree shares it."""

    def __init__(self, directory, roots):
        self.dir, self.roots = directory, roots
        self.hashes, self.lock, self.hits = {}, threading.Lock(), 0
        os.makedirs(directory, exist_ok=True)

    def short(self, text):
        for mark, path in self.roots:
            text = text.replace(path, mark)
        return text

    def full(self, text):
        for mark, path in self.roots:
            text = text.replace(mark, path)
        return text

    def digest(self, path):
        got = self.hashes.get(path)
        if got is None:
            try:
                with open(path, "rb") as f:
                    got = hashlib.sha1(f.read()).hexdigest()
            except OSError:
                got = "gone"
            self.hashes[path] = got
        return got

    def entry(self, cmd, src):
        return os.path.join(self.dir, hashlib.sha1(self.short("\0".join(cmd + [src])).encode()).hexdigest())

    def proof(self, paths):
        return hashlib.sha1("\n".join(f"{p} {self.digest(self.full(p))}" for p in paths).encode()).hexdigest()

    def clean(self, cmd, src):
        try:
            with open(self.entry(cmd, src), encoding="utf-8") as f:
                proof, *paths = f.read().split("\n")
        except OSError:
            return False
        ok = proof == self.proof(paths)
        with self.lock:
            self.hits += ok
        return ok

    def store(self, cmd, src, deps, started):
        """deps: what clang wrote with -MD. Not kept if a file changed since the check began."""
        paths = [w.replace("\\ ", " ") for w in re.findall(r"(?:\\ |\S)+", deps.split(":", 1)[1].replace("\\\n", " "))]
        if any(os.path.getmtime(w) >= started for w in paths if os.path.exists(w)):
            return
        rel = sorted({self.short(os.path.normpath(w)) for w in paths})
        to = self.entry(cmd, src)
        with open(f"{to}.{os.getpid()}.{threading.get_ident()}", "w", encoding="utf-8") as f:
            f.write("\n".join([self.proof(rel)] + rel))
        os.replace(f.name, to)


CACHE = None


def compile_one(job):
    label, cmd, src = job
    syntax = CACHE is not None and "-fsyntax-only" in cmd
    if syntax and CACHE.clean(cmd, src):
        return label, [], 0
    extra, dep, started = [], None, time.time()
    if syntax:
        dep = f"{CACHE.entry(cmd, src)}.{os.getpid()}.d"
        extra = ["-MD", "-MF", dep]
    p = subprocess.run(cmd + extra + [src], capture_output=True, text=True)
    out = read_diagnostics(p, cmd, src)
    if dep and os.path.exists(dep):
        if p.returncode == 0 and not out:
            with open(dep, encoding="utf-8") as f:
                CACHE.store(cmd, src, f.read(), started)
        os.remove(dep)
    return label, out, p.returncode


def read_diagnostics(p, cmd, src):
    out, cur = [], None
    for ln in (p.stdout + p.stderr).splitlines():
        m = DIAG.match(ln)
        if not m:
            if cur is None and re.search(r"\b(error|crash|Stack dump|PLEASE submit)\b", ln):
                out.append(dict(path=src, line=0, kind="error", msg=ln, notes=[]))
            continue
        d = m.groupdict()
        if d["kind"] == "note":
            if cur is not None:
                cur["notes"].append((d["path"], int(d["line"]), d["msg"]))
            continue
        cur = dict(path=d["path"], line=int(d["line"]), kind="error" if "error" in d["kind"] else "warning", msg=d["msg"], notes=[])
        if IGNORE.search(d["msg"]) or "-Wshadow-uncaptured-local" in d["msg"] and init_capture(d["path"], int(d["line"]), int(d["col"])):
            cur["kind"] = "ignored"
        out.append(cur)
    if SHADOW_PASS[0] in cmd:
        out = [d for d in out if "-Wshadow" in d["msg"]]
    return [d for d in out if d["kind"] != "ignored"]


# ── Extra checks clang cannot do ─────────────────────────────────────────

def engine_module_of(stub_root):
    owner = {}
    for m in os.listdir(stub_root):
        top = os.path.join(stub_root, m)
        if os.path.isdir(top):
            for d, _, fs in os.walk(top):
                for f in fs:
                    owner.setdefault(os.path.relpath(os.path.join(d, f), top).replace(os.sep, "/"), m)
    return owner


# Headers a module may use without listing the module itself: Engine's public
# dependencies whose symbols this project only uses inline.
FREE = {"Core", "CoreUObject", "Engine"}


def crowded_statics(raw):
    """Lines where an exported class declares two static members in one
    statement: MSVC rejects the second (C2487), clang does not."""
    for m in re.finditer(r"\b(?:class|struct)\s+[A-Z0-9]+_API\s+(\w+)[^;{]*\{", raw):
        depth, i = 1, m.end()
        while depth and i < len(raw):
            depth += (raw[i] == "{") - (raw[i] == "}")
            i += 1
        body = raw[m.end():i]
        for s in re.finditer(r"^[ \t]*(?:inline[ \t]+)?static\b[^;(){}]*(?:\{[^;{}]*\}[^;(){}]*)*;", body, re.M):
            flat, inside = "", 0
            for c in s.group():
                inside += (c in "<[{") - (c in ">]}")
                flat += c if not inside else ""
            if "," in flat:
                yield raw.count("\n", 0, m.end() + s.start()) + 1, m.group(1)


def lints(root, checker, files, modules, owner):
    errors = []
    types = checker.by_name
    for m in modules.values():
        have = set(m.public) | set(m.private) | FREE
        paths = [p for p in m.sources] + [p for d in [m.dir] for p in uht.headers_of(d)]
        for path in paths:
            with open(path, encoding="utf-8", errors="replace") as f:
                raw = uht.strip_comments(f.read())
            for i, ln in enumerate(raw.split("\n"), 1):
                inc = re.match(r'\s*#\s*include\s+"([^"]+)"', ln)
                if inc:
                    mod = owner.get(inc.group(1))
                    if mod and mod not in have:
                        errors.append((path, i, f'includes "{inc.group(1)}" from module {mod}, which {m.name}.Build.cs does not list (unresolved externals)'))
                for dyn in re.finditer(r"\b(?:Add|AddUnique|Remove|Bind)Dynamic\s*\(\s*[^,]+,\s*&\s*(\w+)::(\w+)\s*\)", ln):
                    cls, fn = dyn.groups()
                    ty = types.get(cls)
                    if ty is None or cls not in checker.project:
                        continue
                    chain = [ty] + checker.supers(ty)
                    if not any(fn == f.name for t in chain for f in t.funcs):
                        errors.append((path, i, f"{cls}::{fn} is bound to a dynamic delegate but is not a UFUNCTION (fails at run time)"))
                if re.search(r"\bstring_view\s+\w+\s*[({=]\s*(?:TCHAR_TO_|UTF8_TO_|ANSI_TO_)", ln) or \
                        re.search(r"\bconst\s+(?:char|ANSICHAR|UTF8CHAR|TCHAR|WIDECHAR)\s*\*\s*\w+\s*[({=]\s*(?:TCHAR_TO_|UTF8_TO_|ANSI_TO_)", ln):
                    errors.append((path, i, "keeps a pointer into a text conversion that is freed at the end of this line (use it in the same statement)"))
            for i, cls in crowded_statics(raw):
                errors.append((path, i, f"{cls} is exported: give each static member its own statement (C2487)"))
            # Replication.
            for body in re.finditer(r"(\w+)::GetLifetimeReplicatedProps\s*\(", raw):
                cls = body.group(1)
                ty = checker.project.get(cls)
                if not ty:
                    continue
                k = raw.find("{", body.end())
                depth, j = 0, k
                while j < len(raw):
                    depth += (raw[j] == "{") - (raw[j] == "}")
                    j += 1
                    if depth == 0:
                        break
                text = raw[k:j]
                line = raw.count("\n", 0, body.start()) + 1
                listed = set(re.findall(r"DOREPLIFETIME\w*\s*\(\s*\w+\s*,\s*(\w+)", text))
                for p in ty.props:
                    if ("Replicated" in p.specs or "ReplicatedUsing" in p.specs) and p.name not in listed:
                        errors.append((path, line, f"{cls}::{p.name} is Replicated but missing from GetLifetimeReplicatedProps"))
                if "Super::GetLifetimeReplicatedProps" not in text:
                    errors.append((path, line, f"{cls}::GetLifetimeReplicatedProps does not call Super"))
    defined = set()
    for m in modules.values():
        for path in m.sources:
            with open(path, encoding="utf-8", errors="replace") as f:
                defined |= set(re.findall(r"(\w+)::GetLifetimeReplicatedProps\s*\(", f.read()))
    for _, src, tys in files:
        for t in tys:
            if t.kind == "class" and any("Replicated" in p.specs or "ReplicatedUsing" in p.specs for p in t.props) and t.name not in defined:
                errors.append((src.path, t.line, f"{t.name} has Replicated properties but no GetLifetimeReplicatedProps"))
    return errors


def demangle(names):
    if not names:
        return {}
    p = subprocess.run(["c++filt"], input="\n".join(names), capture_output=True, text=True)
    return dict(zip(names, p.stdout.split("\n")))


# Not exported functions of these, but code the real headers carry along.
INLINE_IN_ENGINE = {"FCollisionShape", "FRenderCommandFence"}


def engine_homes(stubs):
    """Type or namespace -> the engine modules whose headers have one of that name."""
    homes = {}
    for m in sorted(os.listdir(stubs)):
        for path in uht.headers_of(os.path.join(stubs, m)):
            with open(path, encoding="utf-8", errors="replace") as f:
                for t in re.finditer(r"\b(?:class|struct|namespace)\s+(?:[A-Z0-9_]+_API\s+)?(\w+)(?:\s+final)?\s*(?::[^:;{][^;{]*)?\{", f.read()):
                    homes.setdefault(t.group(1), set()).add(m)
    return homes


def link_check(objects, project_types, modules, homes):
    """Undefined project symbols, symbols used across modules without an API
    macro, and engine functions from a module that Build.cs does not list."""
    defined, hidden, undefined = {}, {}, {}
    for module, src, obj in objects:
        if not os.path.exists(obj):
            continue
        p = subprocess.run(["readelf", "-sW", obj], capture_output=True, text=True)
        for ln in p.stdout.splitlines():
            c = ln.split()
            if len(c) < 8 or not c[0].endswith(":") or c[4] not in ("GLOBAL", "WEAK"):
                continue
            name, vis, ndx, bind = c[7], c[5], c[6], c[4]
            if ndx == "UND":
                undefined.setdefault(name, set()).add((module, src))
            else:
                defined.setdefault(name, set()).add(module)
                if vis != "DEFAULT":
                    hidden.setdefault(name, set()).add(module)
                if bind == "GLOBAL":
                    pass
    names = [n for n in undefined]
    pretty = demangle(names)
    out = []
    for n in names:
        text = pretty.get(n, n)
        for module, src in sorted(undefined[n]):
            if module in defined.get(n, ()):
                continue
            home = defined.get(n)
            if home:
                if all(h in hidden.get(n, ()) for h in home):
                    out.append((src, 0, f"unresolved external: {text} is defined in {', '.join(sorted(home))} but not exported (add {sorted(home)[0].upper()}_API)"))
                continue
            owner = re.match(r"(?:vtable for |typeinfo for |[\w:<>*& ]*?\b)?([A-Za-z_]\w*)(?:::|$|\()", text)
            scope = re.findall(r"\b([A-Za-z_]\w*)::", text.split("(")[0])
            engine = homes.get(scope[0]) if scope and scope[0] not in project_types and scope[0] not in INLINE_IN_ENGINE else None
            if engine and not engine & (set(modules[module].public) | set(modules[module].private) | FREE):
                out.append((src, 0, f"unresolved external: {text} is in the engine module {' or '.join(sorted(engine))}, which {module}.Build.cs does not list (LNK2019)"))
            if any(s in project_types for s in scope) or (text.startswith("vtable for ") and text[11:] in project_types):
                out.append((src, 0, f"unresolved external: {text} is declared but never defined"))
    return sorted(set(out))


# ── Main ─────────────────────────────────────────────────────────────────

def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--root", default=os.path.normpath(os.path.join(HERE, "..", "..")), help="project directory (holds Source/)")
    ap.add_argument("--stubs", default=os.path.join(HERE, "stubs"))
    ap.add_argument("--out", help="work directory (default: <root>/Intermediate/CompileCheck)")
    ap.add_argument("--module", action="append", default=[])
    ap.add_argument("--files", nargs="*", default=[], help="only these sources (names or paths)")
    ap.add_argument("--config", choices=sorted(DEFINES), default="editor")
    ap.add_argument("--unity", action="store_true")
    ap.add_argument("--only-unity", action="store_true")
    ap.add_argument("--link", action="store_true")
    ap.add_argument("--lint", action="store_true", help="also print warnings that are not build errors")
    ap.add_argument("--no-gen", action="store_true", help="skip the generated .gen.cpp files")
    ap.add_argument("--jobs", type=int, default=os.cpu_count() or 4)
    ap.add_argument("--no-cache", action="store_true", help="check every file again, even those that were clean and have not changed")
    ap.add_argument("--cache", default=os.environ.get("QR_CHECK_CACHE") or os.path.join(tempfile.gettempdir(), "qr-compile-check"),
                    help="where clean results are remembered")
    ap.add_argument("--notes", type=int, default=2, help="clang notes to print per error")
    ap.add_argument("--skip-module", action="append", default=["VisualStudioTools", "VisualStudioBlueprintDebuggerHelper"])
    a = ap.parse_args()
    a.root = os.path.abspath(a.root)
    a.out = os.path.abspath(a.out or os.path.join(a.root, "Intermediate", "CompileCheck"))
    os.makedirs(a.out, exist_ok=True)

    stub_dirs = prepare_stubs(a.stubs, os.path.join(a.out, "stubs"))
    dirs = {m: d for m, d in uht.module_dirs(a.root).items() if m not in a.skip_module}
    if a.config == "shipping":
        kinds = module_types(a.root)
        dirs = {m: d for m, d in dirs.items() if kinds.get(m) not in EDITOR_ONLY}
    modules = {m: Module(m, d) for m, d in dirs.items()}
    checker, files = uht.run(a.root, os.path.join(a.out, "gen"), a.stubs, modules=set(modules))

    global CACHE
    if not a.no_cache:
        CACHE = Cache(a.cache, [("<OUT>", a.out), ("<ROOT>", a.root)])

    seen, n_err, n_warn = set(), 0, 0

    def report(path, line, kind, msg, notes=()):
        nonlocal n_err, n_warn
        key = (path, line, msg)
        if key in seen:
            return
        seen.add(key)
        rel = os.path.relpath(path, a.root) if path.startswith(a.root) else path
        print(f"{rel}:{line}: {kind}: {msg}")
        for np, nl, nm in list(notes)[:a.notes]:
            nrel = os.path.relpath(np, a.root) if np.startswith(a.root) else np
            print(f"    {nrel}:{nl}: {nm}")
        if kind == "error":
            n_err += 1
        else:
            n_warn += 1

    for path, line, msg in checker.errors:
        report(path, line, "error", "uht: " + msg)
    for path, line, msg in lints(a.root, checker, files, modules, engine_module_of(a.stubs)):
        report(path, line, "error", msg)

    wanted = {os.path.basename(f) for f in a.files}
    jobs, objects = [], []
    obj_dir = os.path.join(a.out, "obj")
    if a.link:
        shutil.rmtree(obj_dir, ignore_errors=True)
    for name, mod in sorted(modules.items()):
        if a.module and name not in a.module:
            continue
        base = flags_for(mod, modules, a, stub_dirs)
        gen_dir = os.path.join(a.out, "gen", name)
        gen = [] if a.no_gen or not os.path.isdir(gen_dir) else sorted(os.path.join(gen_dir, f) for f in os.listdir(gen_dir) if f.endswith(".gen.cpp"))
        for src in mod.sources + gen:
            if wanted and os.path.basename(src) not in wanted:
                continue
            if a.only_unity:
                continue
            if a.link:
                obj = os.path.join(obj_dir, name, hashlib.md5(src.encode()).hexdigest()[:10] + "_" + os.path.basename(src) + ".o")
                os.makedirs(os.path.dirname(obj), exist_ok=True)
                # Warnings are the other passes' job: one promoted to an error
                # here would leave no object and a page of false "undefined"s.
                # (-Wno-error does not undo a named -Werror=...; -w does.)
                jobs.append((src, base + ["-w", "-O0", "-c", "-o", obj], src))
                objects.append((name, src, obj))
            else:
                jobs.append((src, base + ["-fsyntax-only"], src))
                if src not in gen:
                    jobs.append((src, base + ["-fsyntax-only"] + SHADOW_PASS, src))
        if (a.unity or a.only_unity) and not wanted and mod.sources:
            blob = os.path.join(a.out, "unity", f"Module.{name}.cpp")
            os.makedirs(os.path.dirname(blob), exist_ok=True)
            with open(blob, "w") as f:
                f.writelines(f'#include "{s}"\n' for s in mod.sources)
            jobs.append((f"unity {name}", base + ["-fsyntax-only"], blob))
    with cf.ThreadPoolExecutor(max_workers=a.jobs) as pool:
        for label, diags, _ in pool.map(compile_one, jobs):
            for d in diags:
                report(d["path"], d["line"], d["kind"], d["msg"], d["notes"])
    if a.link and not wanted:
        for path, line, msg in link_check(objects, set(checker.project), modules, engine_homes(a.stubs)):
            report(path, line, "error", msg)
    same = f" ({CACHE.hits} of {len(jobs)} passes unchanged since they were clean)" if CACHE and CACHE.hits else ""
    print(f"compile check ({a.config}): {len({j[0] for j in jobs})} file(s), {n_err} error(s), {n_warn} warning(s){same}")
    return 1 if n_err else 0


if __name__ == "__main__":
    sys.exit(main())
