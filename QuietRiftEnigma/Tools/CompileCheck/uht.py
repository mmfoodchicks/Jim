#!/usr/bin/env python3
"""A small stand-in for Unreal Header Tool.

Reads the project's headers, writes <Name>.generated.h and <Name>.gen.cpp
for the compile check, and reports the mistakes UHT itself rejects. It is
not UHT: it knows the subset of rules this project can trip over.

Used by check.py; run alone with
    python3 uht.py --root <QuietRiftEnigma dir> --out <dir>
"""
import argparse
import json
import os
import re
import sys

# ── Source model ─────────────────────────────────────────────────────────

TOKEN = re.compile(r"""
  (?P<ws>\s+)
 |(?P<str>(?:L|u8|u|U)?"(?:[^"\\\n]|\\.)*")
 |(?P<chr>(?:L|u8|u|U)?'(?:[^'\\\n]|\\.)*')
 |(?P<num>\.?\d(?:[eEpP][+-]|[\w.'])*)
 |(?P<id>[A-Za-z_]\w*)
 |(?P<op>::|->|\.\.\.|&&|\|\||[{}()\[\];:,<>=*&~!?.+\-/%^|#\\@$`])
""", re.X)


class Tok:
    __slots__ = ("kind", "text", "line")

    def __init__(self, kind, text, line):
        self.kind, self.text, self.line = kind, text, line

    def __repr__(self):
        return f"{self.text}@{self.line}"


def strip_comments(src):
    """Blank out comments, keep newlines and string literals."""
    out, i, n = [], 0, len(src)
    while i < n:
        c = src[i]
        two = src[i:i + 2]
        if two == "//":
            j = src.find("\n", i)
            i = n if j < 0 else j
        elif two == "/*":
            j = src.find("*/", i + 2)
            j = n if j < 0 else j + 2
            out.append("\n" * src.count("\n", i, j) or " ")
            i = j
        elif c in "\"'":
            # A digit separator (1'000) is not a character literal.
            if c == "'" and out and re.search(r"\d$", "".join(out[-1:])) and src[i + 1:i + 2].isdigit():
                out.append(c)
                i += 1
                continue
            j = i + 1
            while j < n and src[j] != c and src[j] != "\n":
                j += 2 if src[j] == "\\" else 1
            j = min(j + 1, n)
            out.append(src[i:j])
            i = j
        else:
            out.append(c)
            i += 1
    return "".join(out)


class Source:
    """Tokens of one file plus the preprocessor condition each line sits in."""

    def __init__(self, path):
        self.path = path
        with open(path, encoding="utf-8", errors="replace") as f:
            raw = f.read()
        self.raw = raw
        lines = strip_comments(raw).split("\n")
        self.cond = {}
        self.includes = []
        stack, i = [], 0
        while i < len(lines):
            s = lines[i].strip()
            if s.startswith("#"):
                j = i
                text = s
                while text.endswith("\\") and j + 1 < len(lines):
                    j += 1
                    text = text[:-1] + " " + lines[j].strip()
                m = re.match(r"#\s*(\w+)\s*(.*)", text)
                word, rest = (m.group(1), m.group(2).strip()) if m else ("", "")
                if word in ("if", "ifdef", "ifndef"):
                    stack.append(("!" if word == "ifndef" else "") + rest)
                elif word in ("else", "elif"):
                    if stack:
                        stack[-1] = "else of " + stack[-1] if word == "else" else rest
                elif word == "endif":
                    if stack:
                        stack.pop()
                elif word == "include":
                    m2 = re.match(r'["<]([^">]+)[">]', rest)
                    if m2:
                        self.includes.append((m2.group(1), i + 1))
                for k in range(i, j + 1):
                    lines[k] = ""
                i = j + 1
                continue
            self.cond[i + 1] = tuple(stack)
            i += 1
        text = "\n".join(lines)
        toks, line, pos = [], 1, 0
        while pos < len(text):
            m = TOKEN.match(text, pos)
            if not m:
                pos += 1
                continue
            if m.lastgroup != "ws":
                toks.append(Tok(m.lastgroup, m.group(), line))
            line += m.group().count("\n")
            pos = m.end()
        self.toks = toks


def match(toks, i, open_, close):
    """Index just past the bracket that closes toks[i]."""
    depth = 0
    while i < len(toks):
        t = toks[i].text
        if t == open_:
            depth += 1
        elif t == close:
            depth -= 1
            if depth == 0:
                return i + 1
        i += 1
    return i


def join(toks):
    """Readable source for a token run."""
    out = ""
    for t in toks:
        if out and (re.match(r"\w", t.text) or t.kind == "str") and re.search(r"[\w>&*]$", out):
            out += " "
        out += t.text
        if t.text == ",":
            out += " "
    return out


def split_top(toks, sep=","):
    """Split on sep outside (), [], {} and <>."""
    parts, cur, depth, angle = [], [], 0, 0
    for t in toks:
        if t.text in "([{" and t.kind == "op":
            depth += 1
        elif t.text in ")]}" and t.kind == "op":
            depth -= 1
        elif t.text == "<":
            angle += 1
        elif t.text == ">":
            angle = max(0, angle - 1)
        if t.text == sep and depth == 0 and angle == 0:
            parts.append(cur)
            cur = []
        else:
            cur.append(t)
    if cur:
        parts.append(cur)
    return parts


def parse_specs(toks):
    """UPROPERTY(A, B=C, Category="X", meta=(K="V", F)) to ({name: value}, meta)."""
    specs, meta = {}, {}
    for part in split_top(toks):
        if not part:
            continue
        key = part[0].text
        val = part[2:] if len(part) > 1 and part[1].text == "=" else []
        if key.lower() == "meta" and val:
            for m in split_top(val[1:-1]):
                if m:
                    meta[m[0].text] = join(m[2:]).strip('"') if len(m) > 1 else ""
        else:
            specs[key] = join(val).strip('"') if val else ""
    return specs, meta


class Param:
    def __init__(self, toks):
        self.out_ref = False
        while toks and toks[0].text == "UPARAM":
            toks = toks[match(toks, 1, "(", ")"):]
        depth = angle = 0
        cut = len(toks)
        for k, t in enumerate(toks):
            if t.text in "([{" and t.kind == "op":
                depth += 1
            elif t.text in ")]}" and t.kind == "op":
                depth -= 1
            elif t.text == "<":
                angle += 1
            elif t.text == ">":
                angle -= 1
            elif t.text == "=" and depth == 0 and angle <= 0:
                cut = k
                break
        self.default = join(toks[cut + 1:]) if cut < len(toks) else None
        decl = toks[:cut]
        self.name = ""
        # "const FFoo& Bar": the last identifier, unless it is the type itself.
        if len(decl) >= 2 and decl[-1].kind == "id" and decl[-1].text not in ("const", "int32", "float", "bool"):
            self.name = decl[-1].text
            decl = decl[:-1]
        self.type = join(decl)


class Func:
    def __init__(self, name, ret, params, line):
        self.name, self.ret, self.params, self.line = name, ret, params, line
        self.specs, self.meta = {}, {}
        self.const = self.static = self.virtual = self.override = self.inline = False
        self.access = "public"
        self.cond = ()
        self.has_macro = False

    def decl_params(self):
        return ", ".join(f"{p.type} {p.name}".strip() for p in self.params)

    def type_params(self):
        return ", ".join(p.type for p in self.params)


class Prop:
    def __init__(self, name, type_, line):
        self.name, self.type, self.line = name, type_, line
        self.specs, self.meta = {}, {}
        self.access = "public"
        self.cond = ()
        self.array = False


class Type:
    """A class, struct, enum, interface or delegate found in a header."""

    def __init__(self, kind, name, line):
        self.kind, self.name, self.line = kind, name, line
        self.reflected = False
        self.api = ""
        self.bases = []
        self.specs, self.meta = {}, {}
        self.props, self.funcs = [], []
        self.other_funcs = set()      # names of members declared without UFUNCTION
        self.fields = set()           # every data member name (stubs)
        self.body_lines = []          # GENERATED_BODY lines
        self.ctors = []               # parameter token lists
        self.underlying = ""
        self.enumerators = []
        self.source = None
        self.module = ""
        self.scope = ""               # namespace


SKIP_DECL = {"virtual", "static", "inline", "FORCEINLINE", "FORCENOINLINE", "explicit", "constexpr", "friend",
             "FORCEINLINE_DEBUGGABLE", "UE_NODISCARD", "nodiscard"}


def parse_function(toks, line):
    """toks: a declaration from its first token through ')' and any qualifiers."""
    flags = {t.text for t in toks[:6]}
    i = 0
    head = []
    angle = 0
    while i < len(toks):
        t = toks[i]
        if t.text == "<":
            angle += 1
        elif t.text == ">":
            angle -= 1
        if t.text == "(" and angle <= 0:
            if head and head[-1].text in ("UE_DEPRECATED", "UE_EXPERIMENTAL", "alignas"):
                i = match(toks, i, "(", ")")
                head = head[:-1]
                continue
            break
        head.append(t)
        i += 1
    if i >= len(toks) or not head or head[-1].kind != "id":
        return None
    end = match(toks, i, "(", ")")
    params = [Param(p) for p in split_top(toks[i + 1:end - 1])]
    params = [p for p in params if p.type and p.type != "void"]
    ret = [t for t in head[:-1] if t.text not in SKIP_DECL and not t.text.endswith("_API")]
    while ret and ret[0].text == "[":
        ret = ret[match(ret, 0, "[", "]"):]
    f = Func(head[-1].text, join(ret), params, line)
    tail = [t.text for t in toks[end:]]
    f.const = "const" in tail
    f.override = "override" in tail or "final" in tail
    f.virtual = "virtual" in flags
    f.static = "static" in flags
    f.inline = "FORCEINLINE" in flags or "inline" in flags
    return f


def parse_member_name(toks):
    """(name, type tokens, is_array) of a data member declaration without its ';'."""
    depth = angle = 0
    cut = len(toks)
    for k, t in enumerate(toks):
        if t.text == "<":
            angle += 1
        elif t.text == ">":
            angle -= 1
        elif t.text == "(" and angle <= 0:
            depth += 1
        elif t.text == ")" and angle <= 0:
            depth -= 1
        if angle <= 0 and depth == 0 and t.text in ("=", "{", "[", ":") and k > 0:
            cut = k
            break
    is_array = cut < len(toks) and toks[cut].text == "["
    decl = toks[:cut]
    if not decl or decl[-1].kind != "id":
        return None, [], False
    return decl[-1].text, decl[:-1], is_array


def parse_body(src, toks, i, end, ty, access):
    """Members of a class or struct between its braces."""
    start = i
    while i < end:
        t = toks[i]
        if t.text in ("public", "protected", "private") and i + 1 < end and toks[i + 1].text == ":":
            access = t.text
            i += 2
            continue
        if t.text in ("GENERATED_BODY", "GENERATED_UCLASS_BODY", "GENERATED_USTRUCT_BODY"):
            ty.body_lines.append(t.line)
            if ty.kind == "class":
                access = "private"
            i = match(toks, i + 1, "(", ")")
            if i < end and toks[i].text == ";":
                i += 1
            continue
        if t.text in ("UE_STUB_CLASS", "UE_STUB_STRUCT", "UE_STUB_INTERFACE"):
            ty.body_lines.append(t.line)
            if t.text == "UE_STUB_CLASS":
                access = "public"
            i = match(toks, i + 1, "(", ")")
            if i < end and toks[i].text == ";":
                i += 1
            continue
        macro = None
        if t.text in ("UPROPERTY", "UFUNCTION") and i + 1 < end and toks[i + 1].text == "(":
            macro = t.text
            line = t.line
            close = match(toks, i + 1, "(", ")")
            specs, meta = parse_specs(toks[i + 2:close - 1])
            i = close
            while i < end and toks[i].text == ";":
                i += 1
            t = toks[i] if i < end else t
        if t.text in ("class", "struct", "union", "enum") and macro is None:
            # Nested type or forward declaration.
            j = i
            while j < end and toks[j].text not in ("{", ";", "("):
                j += 1
            if j < end and toks[j].text == "{":
                j = match(toks, j, "{", "}")
                k = j
                while k < end and toks[k].text != ";":
                    if toks[k].kind == "id":
                        ty.fields.add(toks[k].text)
                    k += 1
                i = k + 1
                continue
            if j < end and toks[j].text == ";" and j - i <= 4 and not any(x.text in ("*", "&", "=") for x in toks[i:j]):
                i = j + 1
                continue
        if t.text in ("typedef", "using", "friend", "template", "static_assert"):
            if t.text == "template" and i + 1 < end and toks[i + 1].text == "<":
                depth = 0
                j = i + 1
                while j < end:
                    if toks[j].text == "<":
                        depth += 1
                    elif toks[j].text == ">":
                        depth -= 1
                        if depth == 0:
                            break
                    j += 1
                i = j + 1
                t = toks[i] if i < end else t
            else:
                while i < end and toks[i].text != ";":
                    i = match(toks, i, "{", "}") if toks[i].text == "{" else i + 1
                i += 1
                continue
        # One declaration: up to ';' or a function body.
        j, paren, seen_paren = i, 0, False
        body = None
        while j < end:
            x = toks[j].text
            if x == "(":
                j = match(toks, j, "(", ")")
                seen_paren = True
                continue
            if x == "{":
                close = match(toks, j, "{", "}")
                after = toks[close].text if close < end else ""
                prev = toks[j - 1].text
                if seen_paren and after not in (";", ",") and prev != "=" and "=" not in [z.text for z in toks[i:j]]:
                    body = (j, close)
                    break
                if seen_paren and prev in (")", "const", "override", "final", "noexcept") and "=" not in [z.text for z in toks[i:j]]:
                    body = (j, close)
                    break
                j = close
                continue
            if x == ";":
                break
            j += 1
        decl = toks[i:j]
        nxt = body[1] if body else j + 1
        if body and nxt < end and toks[nxt].text == ";":
            nxt += 1
        if not decl:
            i = nxt
            continue
        dline = decl[0].line
        is_func = False
        for k, x in enumerate(decl):
            if x.text == "(":
                is_func = k > 0 and decl[k - 1].kind == "id" and "=" not in [z.text for z in decl[:k]]
                break
            if x.text in ("=", "{", "["):
                break
        if macro == "UFUNCTION":
            f = parse_function(decl, line)
            if f:
                f.specs, f.meta, f.access, f.cond, f.has_macro = specs, meta, access, src.cond.get(line, ()), True
                f.inline = f.inline or body is not None
                ty.funcs.append(f)
        elif macro == "UPROPERTY":
            name, type_toks, arr = parse_member_name(decl)
            if name:
                p = Prop(name, join([x for x in type_toks if x.text not in ("mutable",)]), line)
                p.specs, p.meta, p.access, p.cond, p.array = specs, meta, access, src.cond.get(line, ()), arr
                ty.props.append(p)
                ty.fields.add(name)
        elif is_func:
            f = parse_function(decl, dline)
            if f:
                if f.name == ty.name and not f.ret and "~" not in [z.text for z in decl]:
                    ty.ctors.append(f)
                else:
                    f.access = access
                    ty.other_funcs.add(f.name)
        else:
            name, type_toks, _ = parse_member_name(decl)
            if name and type_toks:
                ty.fields.add(name)
        i = max(nxt, i + 1)


DELEGATE = re.compile(r"DECLARE_(DYNAMIC_)?(MULTICAST_)?(TS_MULTICAST_)?(DELEGATE|EVENT)")


def parse_file(path, module=""):
    src = Source(path)
    toks = src.toks
    types, i, n = [], 0, len(toks)
    ns_ends = []
    pending = None
    while i < n:
        while ns_ends and i >= ns_ends[-1][0]:
            ns_ends.pop()
        t = toks[i]
        if t.text in ("UCLASS", "USTRUCT", "UENUM", "UINTERFACE", "UDELEGATE") and i + 1 < n and toks[i + 1].text == "(":
            close = match(toks, i + 1, "(", ")")
            specs, meta = parse_specs(toks[i + 2:close - 1])
            pending = (t.text, specs, meta, t.line)
            i = close
            continue
        if t.kind == "id" and DELEGATE.match(t.text) and i + 1 < n and toks[i + 1].text == "(":
            close = match(toks, i + 1, "(", ")")
            args = split_top(toks[i + 2:close - 1])
            m = DELEGATE.match(t.text)
            at = 1 if "RetVal" in t.text or "_EVENT" in t.text else 0
            if len(args) > at and args[at]:
                d = Type("delegate", args[at][-1].text, t.line)
                d.reflected = bool(m.group(1))
                d.specs = {"multicast": "" if m.group(2) else None, "macro": t.text}
                d.source, d.module = src, module
                if d.reflected:
                    rest = args[at + 1:]
                    d.enumerators = [(join(rest[k]), join(rest[k + 1])) for k in range(0, len(rest) - 1, 2)]
                types.append(d)
            i = close
            pending = None
            continue
        if t.text == "namespace":
            j = i + 1
            name = []
            while j < n and toks[j].text not in ("{", ";", "="):
                name.append(toks[j].text)
                j += 1
            if j < n and toks[j].text == "{":
                ns_ends.append((match(toks, j, "{", "}") - 1, "".join(name)))
                i = j + 1
                continue
            while j < n and toks[j].text != ";":
                j += 1
            i = j + 1
            continue
        if t.text == "enum":
            j = i + 1
            scoped = j < n and toks[j].text in ("class", "struct")
            if scoped:
                j += 1
            while j < n and toks[j].text.endswith("_API"):
                j += 1
            name = toks[j].text if j < n and toks[j].kind == "id" else ""
            k = j
            while k < n and toks[k].text not in ("{", ";"):
                k += 1
            e = Type("enum", name, t.line)
            e.source, e.module = src, module
            e.specs["scoped"] = "" if scoped else None
            under = [x.text for x in toks[j + 1:k]]
            if ":" in under:
                e.underlying = " ".join(under[under.index(":") + 1:])
            if k < n and toks[k].text == "{":
                close = match(toks, k, "{", "}")
                for part in split_top(toks[k + 1:close - 1]):
                    if part and part[0].kind == "id":
                        e.enumerators.append(part[0].text)
                if pending and pending[0] == "UENUM":
                    e.reflected = True
                    e.meta = pending[2]
                    e.specs.update(pending[1])
                if name:
                    types.append(e)
                pending = None
                i = close
                continue
            i = k + 1
            continue
        if t.text in ("class", "struct"):
            j = i + 1
            api = ""
            while j < n and (toks[j].text.endswith("_API") or toks[j].text in ("alignas", "UE_DEPRECATED", "[")):
                if toks[j].text.endswith("_API"):
                    api = toks[j].text
                    j += 1
                elif toks[j].text == "[":
                    j = match(toks, j, "[", "]")
                else:
                    j = match(toks, j + 1, "(", ")")
            name = toks[j].text if j < n and toks[j].kind == "id" else ""
            k = j
            angle = 0
            while k < n and not (toks[k].text in ("{", ";", "(") and angle <= 0):
                if toks[k].text == "<":
                    angle += 1
                elif toks[k].text == ">":
                    angle -= 1
                k += 1
            if k < n and toks[k].text == "{":
                close = match(toks, k, "{", "}")
                ty = Type(t.text, name, t.line)
                ty.api, ty.source, ty.module = api, src, module
                ty.scope = "::".join(x[1] for x in ns_ends)
                head = toks[j + 1:k]
                if any(x.text == ":" for x in head):
                    at = [x.text for x in head].index(":")
                    for part in split_top(head[at + 1:]):
                        part = [x for x in part if x.text not in ("public", "protected", "private", "virtual")]
                        if part:
                            ty.bases.append(join(part))
                if pending and pending[0] in ("UCLASS", "USTRUCT", "UINTERFACE"):
                    ty.reflected = True
                    ty.specs, ty.meta = pending[1], pending[2]
                    if pending[0] == "UINTERFACE":
                        ty.kind = "uinterface"
                    ty.line = pending[3]
                parse_body(src, toks, k + 1, close - 1, ty, "public" if t.text == "struct" else "private")
                if not ty.reflected and ty.body_lines:
                    ty.kind = "iinterface" if name.startswith("I") else ty.kind
                    ty.reflected = True
                if name:
                    types.append(ty)
                pending = None
                i = close
                continue
            if k < n and toks[k].text == ";":
                i = k + 1
                continue
            i = k
            continue
        if t.text == "{":
            i = match(toks, i, "{", "}")
            continue
        i += 1
    return src, types


# ── Rules ────────────────────────────────────────────────────────────────

CLASS_SPECS = {"Blueprintable", "NotBlueprintable", "BlueprintType", "NotBlueprintType", "Abstract", "NotAbstract", "Config", "config",
               "DefaultConfig", "defaultconfig", "ClassGroup", "Transient", "NonTransient", "NotPlaceable", "Placeable", "MinimalAPI",
               "Within", "EditInlineNew", "NotEditInlineNew", "HideCategories", "hidecategories", "ShowCategories", "showcategories",
               "HideDropdown", "Const", "CustomConstructor", "Deprecated", "DefaultToInstanced", "HideFunctions", "ShowFunctions",
               "AutoExpandCategories", "AutoCollapseCategories", "CollapseCategories", "DontCollapseCategories", "ConversionRoot",
               "DependsOn", "GlobalUserConfig", "ProjectUserConfig", "PerObjectConfig", "ComponentWrapperClass", "SparseClassDataTypes",
               "Experimental", "EarlyAccessPreview", "Intrinsic", "Optional", "AdvancedClassDisplay", "noexport"}
PROP_SPECS = {"EditAnywhere", "EditDefaultsOnly", "EditInstanceOnly", "VisibleAnywhere", "VisibleDefaultsOnly", "VisibleInstanceOnly",
              "BlueprintReadOnly", "BlueprintReadWrite", "BlueprintAssignable", "BlueprintCallable", "BlueprintAuthorityOnly",
              "BlueprintGetter", "BlueprintSetter", "Category", "Config", "GlobalConfig", "Replicated", "ReplicatedUsing",
              "NotReplicated", "Transient", "DuplicateTransient", "NonPIEDuplicateTransient", "NonTransactional", "TextExportTransient",
              "Export", "NoClear", "EditFixedSize", "Instanced", "Interp", "SaveGame", "SimpleDisplay", "AdvancedDisplay",
              "AssetRegistrySearchable", "SkipSerialization", "FieldNotify", "Getter", "Setter", "Localized", "Input", "Const",
              "NonPIETransient", "Experimental", "RepRetry", "Optional", "Required"}
FUNC_SPECS = {"BlueprintCallable", "BlueprintPure", "BlueprintImplementableEvent", "BlueprintNativeEvent", "BlueprintAuthorityOnly",
              "BlueprintCosmetic", "BlueprintGetter", "BlueprintSetter", "BlueprintInternalUseOnly", "Category", "CallInEditor", "Exec",
              "Server", "Client", "NetMulticast", "Reliable", "Unreliable", "WithValidation", "SealedEvent", "ServiceRequest",
              "ServiceResponse", "CustomThunk", "FieldNotify", "Variadic", "Optional", "Experimental"}
BP_UNSUPPORTED = {"uint16", "uint32", "uint64", "int8", "int16", "long", "size_t", "SIZE_T", "unsigned", "char", "short"}
CONTAINERS = ("TArray", "TSet", "TMap")
WRAPPERS = ("TObjectPtr", "TWeakObjectPtr", "TSoftObjectPtr", "TSoftClassPtr", "TSubclassOf", "TScriptInterface", "TEnumAsByte",
            "TLazyObjectPtr", "TOptional")


def type_core(t):
    t = re.sub(r"\b(const|class|struct|enum)\b", " ", t)
    return re.sub(r"[&*\s]", "", t)


def type_args(t):
    m = re.match(r"^(\w+)<(.*)>$", type_core(t))
    if not m:
        return type_core(t), []
    depth, cur, args = 0, "", []
    for c in m.group(2):
        if c == "<":
            depth += 1
        if c == ">":
            depth -= 1
        if c == "," and depth == 0:
            args.append(cur)
            cur = ""
        else:
            cur += c
    return m.group(1), args + [cur]


class Checker:
    def __init__(self, types, stub_types):
        self.errors = []
        self.by_name = {}
        for t in stub_types:
            self.by_name.setdefault(t.name, t)
        self.project = {}
        for t in types:
            self.project[t.name] = t
            self.by_name[t.name] = t

    def err(self, ty_or_src, line, msg):
        src = ty_or_src.source if isinstance(ty_or_src, Type) else ty_or_src
        self.errors.append((src.path, line, msg))

    def supers(self, ty):
        seen, out = set(), []
        while ty and ty.bases:
            base = ty.bases[0].split("::")[-1]
            if base in seen:
                break
            seen.add(base)
            ty = self.by_name.get(base)
            if ty:
                out.append(ty)
        return out

    def check_type(self, ty, line, where, t, blueprint, replicated=False, rpc=False):
        head, args = type_args(t)
        if head in ("TMap", "TSet"):
            if replicated:
                self.err(ty, line, f"{where}: replicated {head} is not supported")
            if rpc:
                self.err(ty, line, f"{where}: {head} is not supported in an RPC")
        if head in CONTAINERS:
            for a in args:
                inner, _ = type_args(a)
                if inner in CONTAINERS:
                    self.err(ty, line, f"{where}: nested container '{t}' is not supported by UPROPERTY / UFUNCTION; wrap the inner one in a USTRUCT")
                self.check_type(ty, line, where, a, blueprint)
            return
        if head in WRAPPERS:
            for a in args:
                self.check_type(ty, line, where, a, False)
            return
        if head in ("TSharedPtr", "TSharedRef", "TWeakPtr", "TUniquePtr", "TFunction", "TOptional", "TPair", "TTuple"):
            self.err(ty, line, f"{where}: '{head}' is not a reflected type")
            return
        if blueprint and head in BP_UNSUPPORTED:
            self.err(ty, line, f"{where}: type '{head}' is not supported by Blueprint")
        name = head.split("::")[-1]
        known = self.project.get(name)
        if known and not known.reflected:
            self.err(ty, line, f"{where}: '{name}' is not reflected (missing USTRUCT / UENUM / dynamic delegate)")

    def check(self, ty):
        src = ty.source
        if not ty.reflected:
            return
        if ty.kind == "enum":
            if "BlueprintType" in ty.specs and ty.underlying not in ("uint8",):
                self.err(ty, ty.line, f"{ty.name}: a BlueprintType enum must use uint8")
            if ty.specs.get("scoped") is None and ty.name and not ty.scope:
                pass
            return
        if ty.kind == "delegate":
            for t, name in ty.enumerators:
                self.check_type(ty, ty.line, f"{ty.name} parameter {name}", t, True)
            return
        if not ty.body_lines:
            self.err(ty, ty.line, f"{ty.name}: missing GENERATED_BODY()")
        if ty.kind in ("class", "uinterface"):
            for s in ty.specs:
                if s not in CLASS_SPECS:
                    self.err(ty, ty.line, f"{ty.name}: unknown class specifier '{s}'")
        prefix = {"struct": "F", "uinterface": "U", "iinterface": "I"}.get(ty.kind)
        if prefix and not ty.name.startswith(prefix):
            self.err(ty, ty.line, f"{ty.name}: reflected {ty.kind} must start with '{prefix}'")
        if ty.kind == "class" and ty.name[0] not in "AU":
            self.err(ty, ty.line, f"{ty.name}: UCLASS must start with 'U' or 'A'")
        supers = self.supers(ty)
        inherited = {}
        for s in supers:
            for p in s.props:
                inherited.setdefault(p.name, s.name)
        own = {}
        cfg = any(k.lower() == "config" for k in ty.specs) or any(any(k.lower() == "config" for k in s.specs) for s in supers)
        for p in ty.props:
            where = f"{ty.name}::{p.name}"
            for c in p.cond:
                if not re.search(r"WITH_EDITOR(ONLY_DATA)?\b", c):
                    self.err(ty, p.line, f"{where}: UPROPERTY inside '#if {c}'")
            for s in p.specs:
                if s not in PROP_SPECS:
                    self.err(ty, p.line, f"{where}: unknown property specifier '{s}'")
            if p.name in own:
                self.err(ty, p.line, f"{where}: declared twice")
            own[p.name] = p
            if p.name in inherited:
                self.err(ty, p.line, f"{where}: already declared in {inherited[p.name]} (shadowing is not allowed)")
            edits = [s for s in p.specs if s.startswith(("Edit", "Visible")) and s != "EditFixedSize"]
            if len(edits) > 1:
                self.err(ty, p.line, f"{where}: found more than one edit/visibility specifier ({', '.join(edits)}), only one is allowed")
            bp = [s for s in ("BlueprintReadOnly", "BlueprintReadWrite") if s in p.specs]
            if len(bp) > 1:
                self.err(ty, p.line, f"{where}: both BlueprintReadOnly and BlueprintReadWrite")
            if bp and p.access == "private" and ty.kind == "class" and p.meta.get("AllowPrivateAccess", "").lower() != "true":
                self.err(ty, p.line, f"{where}: {bp[0]} should not be used on private members")
            if bp and p.array:
                self.err(ty, p.line, f"{where}: static array cannot be exposed to Blueprint")
            if "Config" in p.specs and not cfg:
                self.err(ty, p.line, f"{where}: classes with config members need to specify a config file")
            if ("BlueprintAssignable" in p.specs or "BlueprintCallable" in p.specs):
                d = self.project.get(type_core(p.type)) or self.by_name.get(type_core(p.type))
                if d and (d.kind != "delegate" or d.specs.get("multicast") is None):
                    self.err(ty, p.line, f"{where}: BlueprintAssignable needs a dynamic multicast delegate")
            rep = "Replicated" in p.specs or "ReplicatedUsing" in p.specs
            self.check_type(ty, p.line, where, p.type, bool(bp), replicated=rep)
            if "ReplicatedUsing" in p.specs:
                fn = p.specs["ReplicatedUsing"]
                have = {f.name: f for x in [ty] + supers for f in x.funcs}
                if fn not in have:
                    self.err(ty, p.line, f"{where}: replication notify function {fn} not found as a UFUNCTION")
                elif len(have[fn].params) > 2 or (have[fn].params and type_core(have[fn].params[0].type) != type_core(p.type)):
                    self.err(ty, p.line, f"{where}: {fn} has the wrong parameters for a RepNotify")
            if ty.kind == "struct" and rep:
                self.err(ty, p.line, f"{where}: struct members cannot be Replicated")
        names = {}
        parent_funcs = {}
        for s in supers:
            for f in s.funcs:
                parent_funcs.setdefault(f.name, s.name)
        for f in ty.funcs:
            where = f"{ty.name}::{f.name}"
            for c in f.cond:
                if not re.search(r"WITH_EDITOR\b", c):
                    self.err(ty, f.line, f"{where}: UFUNCTION inside '#if {c}'")
            if ty.kind == "struct":
                self.err(ty, f.line, f"{where}: USTRUCTs cannot contain UFUNCTIONs")
            for s in f.specs:
                if s not in FUNC_SPECS:
                    self.err(ty, f.line, f"{where}: unknown function specifier '{s}'")
            if f.name in names:
                self.err(ty, f.line, f"{where}: UFUNCTIONs cannot be overloaded")
            names[f.name] = f
            if f.name in parent_funcs:
                self.err(ty, f.line, f"{where}: override of UFUNCTION in {parent_funcs[f.name]} cannot have its own UFUNCTION()")
            if f.name in own or f.name in inherited:
                self.err(ty, f.line, f"{where}: same name as a property")
            net = [s for s in ("Server", "Client", "NetMulticast") if s in f.specs]
            if net:
                if f.ret != "void":
                    self.err(ty, f.line, f"{where}: replicated functions cannot return a value")
                if not ("Reliable" in f.specs or "Unreliable" in f.specs):
                    self.err(ty, f.line, f"{where}: replicated functions need Reliable or Unreliable")
                if f.static:
                    self.err(ty, f.line, f"{where}: static functions cannot be replicated")
                for p in f.params:
                    if "&" in p.type and "const" not in p.type:
                        self.err(ty, f.line, f"{where}: replicated functions cannot contain out parameters")
            # UnrealHeaderTool writes these functions itself, with const pointers to a UCLASS(Const) (C2511).
            if net or "BlueprintNativeEvent" in f.specs or "BlueprintImplementableEvent" in f.specs:
                for p in f.params:
                    if p.type.rstrip().endswith("*") and "const" not in p.type:
                        to = self.by_name.get(type_core(p.type).rstrip("* "))
                        if to and any("Const" in x.specs for x in [to] + self.supers(to)):
                            self.err(ty, f.line, f"{where}: {to.name} is a UCLASS(Const), so '{p.name}' has to be a const {to.name}*")
            bp = any(s in f.specs for s in ("BlueprintCallable", "BlueprintPure", "BlueprintImplementableEvent", "BlueprintNativeEvent"))
            outs = [p for p in f.params if "&" in p.type and "const" not in p.type]
            if "BlueprintPure" in f.specs and f.ret == "void" and not outs:
                self.err(ty, f.line, f"{where}: BlueprintPure needs a return value or an output parameter")
            if ("BlueprintImplementableEvent" in f.specs or "BlueprintNativeEvent" in f.specs) and f.access == "private":
                self.err(ty, f.line, f"{where}: a private function cannot be a Blueprint event")
            if "BlueprintNativeEvent" in f.specs and f.virtual:
                self.err(ty, f.line, f"{where}: BlueprintNativeEvent functions must be non-virtual")
            if "BlueprintImplementableEvent" in f.specs and f.inline:
                self.err(ty, f.line, f"{where}: BlueprintImplementableEvent must not have a body")
            if f.ret and f.ret != "void":
                self.check_type(ty, f.line, f"{where} return", f.ret, bp)
                if "&" in f.ret and "const" not in f.ret and bp:
                    pass
            for p in f.params:
                self.check_type(ty, f.line, f"{where} parameter {p.name}", p.type, bp, rpc=bool(net))
                hit = ty.name if p.name in {x.name for x in ty.props} else inherited.get(p.name)
                if p.name and hit:
                    self.err(ty, f.line, f"{where}: parameter '{p.name}' is already defined in {hit} (shadowing is not allowed)")
                if bp and p.default is not None and re.match(r"^T(Array|Map|Set)\b|^\{", p.default):
                    self.err(ty, f.line, f"{where}: C++ default for '{p.name}' cannot be parsed")
        if ty.kind == "class" and not src.path.endswith(".cpp"):
            pass

    def check_header(self, src, types):
        base = os.path.splitext(os.path.basename(src.path))[0]
        reflected = [t for t in types if t.reflected]
        gen = [k for k, (p, _) in enumerate(src.includes) if p.endswith(".generated.h")]
        if reflected and not gen:
            self.err(src, reflected[0].line, f"no '#include \"{base}.generated.h\"'")
        if gen:
            path, line = src.includes[gen[0]]
            if os.path.basename(path) != base + ".generated.h":
                self.err(src, line, f"includes {path}, expected {base}.generated.h")
            if gen[0] != len(src.includes) - 1:
                self.err(src, line, ".generated.h must be the last include")


# ── Output ───────────────────────────────────────────────────────────────

def rpc_functions(ty):
    return [f for f in ty.funcs if any(s in f.specs for s in ("Server", "Client", "NetMulticast"))]


def needs_impl(f):
    return any(s in f.specs for s in ("Server", "Client", "NetMulticast", "BlueprintNativeEvent"))


def include_name(path):
    m = re.search(r"[/\\](?:Public|Classes|Private)[/\\](.*)$", path)
    return (m.group(1) if m else os.path.basename(path)).replace("\\", "/")


def hidden(checker, t):
    """Inherited data members, repeated in the class as using-declarations.
    MSVC (C4458) reports a local or parameter that hides any member, inherited
    or not, private or not; clang looks in the class itself only. check.py
    defines QR_SHADOW_PASS in a second pass to close that gap."""
    own = t.fields | t.other_funcs | {f.name for f in t.funcs}
    out = {}
    for s in checker.supers(t):
        for n in sorted(s.fields - own):
            out.setdefault(n, f"using {s.name}::{n};")
    return " ".join(out.values())


def write_generated(out_dir, src, types, interfaces, no_oi, checker):
    base = os.path.splitext(os.path.basename(src.path))[0]
    fid = "FID_" + re.sub(r"\W", "_", base)
    h = ["// Written by Tools/CompileCheck/uht.py. Do not edit.",
         '#include "UObject/ObjectMacros.h"', '#include "UObject/ScriptMacros.h"',
         "#undef CURRENT_FILE_ID", f"#define CURRENT_FILE_ID {fid}"]
    c = ["// Written by Tools/CompileCheck/uht.py. Do not edit.",
         '#include "UObject/GeneratedCppIncludes.h"', f'#include "{include_name(src.path)}"']
    fwd = []
    for t in types:
        if not t.reflected:
            continue
        api = (t.api + " ") if t.api else ""
        if "MinimalAPI" in t.specs:
            api = t.module.upper() + "_API "
        if t.kind == "enum":
            q = (t.scope + "::" if t.scope else "") + t.name
            if t.specs.get("scoped") is not None and not t.scope:
                fwd.append(f"enum class {t.name} : {t.underlying or 'int'};")
                fwd.append(f"template<> struct TIsUEnumClass<{t.name}> {{ enum {{ Value = true }}; }};")
                fwd.append(f"template<> {t.module.upper()}_API UEnum* StaticEnum<{t.name}>();")
                c.append(f"template<> UEnum* StaticEnum<{q}>() {{ return nullptr; }}")
            continue
        if t.kind == "delegate" or not t.body_lines:
            continue
        line = t.body_lines[0]
        body_macro = f"#define {fid}_{line}_GENERATED_BODY "
        if t.kind in ("struct", "class"):
            h += ["#ifdef QR_SHADOW_PASS", f"#define {fid}_{line}_HIDDEN {hidden(checker, t)}", "#else", f"#define {fid}_{line}_HIDDEN", "#endif"]
            body_macro += f"{fid}_{line}_HIDDEN "
        body = []
        if t.kind == "struct":
            if t.bases:
                body.append(f"typedef {t.bases[0]} Super;")
            body.append(f"{api}static class UScriptStruct* StaticStruct();")
            body.append(f"static void Z_StubThunks();")
            fwd.append(f"struct {t.name};")
            c.append(f"class UScriptStruct* {t.name}::StaticStruct() {{ return nullptr; }}")
            c.append(f"void {t.name}::Z_StubThunks() {{")
            for p in t.props:
                c.append(f"\t(void)sizeof(decltype({t.name}::{p.name}));" if not p.array else f"\t(void)0;")
            c.append(f"\t(void)sizeof({t.name}); {t.name} Z_Default; (void)Z_Default;")
            c.append("}")
            h.append(body_macro + " ".join(body))
            continue
        if t.kind == "uinterface":
            body = ["public:", f"typedef {t.name} ThisClass; typedef {t.bases[0] if t.bases else 'UInterface'} Super;",
                    f"{api}static UClass* GetPrivateStaticClass(); static UClass* StaticClass() {{ return GetPrivateStaticClass(); }}",
                    f"{t.name}(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get()) : Super(ObjectInitializer) {{}}",
                    "private:"]
            fwd.append(f"class {t.name};")
            c.append(f"UClass* {t.name}::GetPrivateStaticClass() {{ return nullptr; }}")
            h.append(body_macro + " ".join(body))
            continue
        if t.kind == "iinterface":
            u = "U" + t.name[1:]
            body = ["protected:", f"virtual ~{t.name}() {{}}", "public:",
                    f"typedef {u} UClassType; typedef {t.name} ThisClass;",
                    "virtual UObject* _getUObject() const { return nullptr; }"]
            for f in t.funcs:
                if needs_impl(f):
                    const = " const" if f.const else ""
                    if f.name + "_Implementation" not in t.other_funcs:
                        ret = "{}" if f.ret == "void" else f"{{ return {{}}; }}"
                        body.append(f"virtual {f.ret} {f.name}_Implementation({f.decl_params()}){const} {ret}")
                if "BlueprintNativeEvent" in f.specs or "BlueprintImplementableEvent" in f.specs:
                    ps = ", ".join(x for x in (("const " if f.const else "") + "UObject* O", f.decl_params()) if x)
                    body.append(f"{api}static {f.ret} Execute_{f.name}({ps});")
                    c.append(f"{f.ret} {t.name}::Execute_{f.name}({ps}) {{ UE_STUB_RETURN({f.ret}) }}")
                    c.append(f"{f.ret} {t.name}::{f.name}({f.decl_params()}){' const' if f.const else ''} {{ UE_STUB_RETURN({f.ret}) }}")
            fwd.append(f"class {t.name};")
            h.append(body_macro + " ".join(body))
            continue
        # UCLASS
        sup = t.bases[0] if t.bases else "UObject"
        body = ["public:", f"typedef {t.name} ThisClass; typedef {sup} Super;",
                f"{api}static UClass* GetPrivateStaticClass(); static UClass* StaticClass() {{ return GetPrivateStaticClass(); }}",
                "static void Z_StubThunks();"]
        for f in t.funcs:
            if not needs_impl(f):
                continue
            const = " const" if f.const else ""
            if f.name + "_Implementation" not in t.other_funcs:
                body.append(f"virtual {f.ret} {f.name}_Implementation({f.decl_params()}){const};")
            if "WithValidation" in f.specs and f.name + "_Validate" not in t.other_funcs:
                body.append(f"virtual bool {f.name}_Validate({f.decl_params()});")
        if any(b in interfaces for b in t.bases[1:]):
            body.append(f"virtual UObject* _getUObject() const override {{ return const_cast<{t.name}*>(this); }}")
        if t.ctors:
            oi = [k for k in t.ctors if len(k.params) >= 1 and "FObjectInitializer" in k.params[0].type]
            default = [k for k in t.ctors if not k.params]
            if oi:
                body.append(f"static UObject* Z_Construct(const FObjectInitializer& X) {{ return new {t.name}(X); }}" if "Abstract" not in t.specs else "")
            elif default:
                body.append(f"static UObject* Z_Construct(const FObjectInitializer&) {{ return new {t.name}(); }}" if "Abstract" not in t.specs else "")
        else:
            body.append(f"{api}{t.name}(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get()){'' if sup in no_oi else ' : Super(ObjectInitializer)'} {{}}")
            if "Abstract" not in t.specs:
                body.append(f"static UObject* Z_Construct(const FObjectInitializer& X) {{ return new {t.name}(X); }}")
        body.append(f"private: {t.name}({t.name}&&) = delete; {t.name}(const {t.name}&) = delete; public:")
        body.append("private:")
        fwd.append(f"class {t.name};")
        h.append(body_macro + " ".join(x for x in body if x))
        c.append(f"UClass* {t.name}::GetPrivateStaticClass() {{ return nullptr; }}")
        for f in t.funcs:
            const = " const" if f.const else ""
            if needs_impl(f) or "BlueprintImplementableEvent" in f.specs:
                c.append(f"{f.ret} {t.name}::{f.name}({f.decl_params()}){const} {{ UE_STUB_RETURN({f.ret}) }}")
        c.append(f"void {t.name}::Z_StubThunks() {{")
        for f in t.funcs:
            const = " const" if f.const else ""
            guard = [x for x in f.cond]
            if guard:
                c.append(f"#if {guard[-1]}")
            ptr = f"(*)({f.type_params()})" if f.static else f"({t.name}::*)({f.type_params()}){const}"
            c.append(f"\t(void)static_cast<{f.ret} {ptr}>(&{t.name}::{f.name});")
            if needs_impl(f):
                c.append(f"\t(void)static_cast<{f.ret} ({t.name}::*)({f.type_params()}){const}>(&{t.name}::{f.name}_Implementation);")
            if "WithValidation" in f.specs:
                c.append(f"\t(void)static_cast<bool ({t.name}::*)({f.type_params()})>(&{t.name}::{f.name}_Validate);")
            if guard:
                c.append("#endif")
        if "Abstract" not in t.specs:
            c.append(f"\t(void)&{t.name}::Z_Construct;")
        c.append("}")
    os.makedirs(out_dir, exist_ok=True)
    text = "\n".join(h[:3] + fwd + h[3:]) + "\n"
    cpp = "\n".join(c) + "\n"
    for name, body in ((base + ".generated.h", text), (base + ".gen.cpp", cpp)):
        path = os.path.join(out_dir, name)
        if not (os.path.exists(path) and open(path, encoding="utf-8").read() == body):
            with open(path, "w", encoding="utf-8") as f:
                f.write(body)


def module_dirs(root):
    """{module: directory} for every Build.cs under Source and Plugins."""
    out = {}
    for top in ("Source", "Plugins"):
        for d, _, files in os.walk(os.path.join(root, top)):
            for f in files:
                if f.endswith(".Build.cs"):
                    out[f[:-len(".Build.cs")]] = d
    return out


def headers_of(directory):
    for d, _, files in os.walk(directory):
        for f in sorted(files):
            if f.endswith(".h"):
                yield os.path.join(d, f)


def load_stubs(stub_dir):
    types = []
    for path in headers_of(stub_dir):
        try:
            _, found = parse_file(path)
        except Exception as e:                       # a stub the parser can't read must not hide the project's own errors
            print(f"uht: could not read stub {path}: {e}", file=sys.stderr)
            continue
        types += [t for t in found if t.kind in ("class", "struct", "iinterface")]
        for t in found:
            if t.kind in ("class", "struct") and t.body_lines:
                t.reflected = True
    return types


def run(root, out, stub_dir, modules=None):
    """Generate for every module. Returns (errors, model)."""
    dirs = module_dirs(root)
    if modules:
        dirs = {m: d for m, d in dirs.items() if m in modules}
    files, all_types = [], []
    for module, d in sorted(dirs.items()):
        for path in headers_of(d):
            src, types = parse_file(path, module)
            files.append((module, src, types))
            all_types += types
    checker = Checker(all_types, load_stubs(stub_dir))
    interfaces = {t.name for t in all_types if t.kind == "iinterface"}
    no_oi = {t.name for t in all_types if t.ctors and not any(k.params and "FObjectInitializer" in k.params[0].type for k in t.ctors)}
    for module, src, types in files:
        checker.check_header(src, types)
        for t in types:
            checker.check(t)
        if any(t.reflected for t in types) or any(p.endswith(".generated.h") for p, _ in src.includes):
            write_generated(os.path.join(out, module), src, types, interfaces, no_oi, checker)
    seen = {}
    for module, src, _ in files:
        b = os.path.basename(src.path).lower()
        if b in seen and any(p.endswith(".generated.h") for p, _ in src.includes):
            checker.err(src, 1, f"two reflected headers share the name {b} ({seen[b]})")
        seen[b] = src.path
    return checker, files


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    here = os.path.dirname(os.path.abspath(__file__))
    ap.add_argument("--root", default=os.path.normpath(os.path.join(here, "..", "..")))
    ap.add_argument("--out", required=True)
    ap.add_argument("--stubs", default=os.path.join(here, "stubs"))
    a = ap.parse_args()
    checker, files = run(a.root, a.out, a.stubs)
    for path, line, msg in checker.errors:
        print(f"{os.path.relpath(path, a.root)}:{line}: uht: {msg}")
    n = sum(1 for _, _, ts in files for t in ts if t.reflected)
    print(f"uht: {len(files)} headers, {n} reflected types, {len(checker.errors)} error(s)")
    return 1 if checker.errors else 0


if __name__ == "__main__":
    sys.exit(main())
