#!/usr/bin/env python3
"""Erzeugt src/SaveFields.inl: welche Felder der Welt (ab SimWorld) in den Spielstand kommen.

Gespeichert wird von selbst JEDES Feld der Klassen und Structs, die von SimWorld aus erreichbar sind. Nach einer Änderung
an Feldern in include/antsim einfach neu starten (CMake macht es beim Bauen von selbst, compare.sh auch).
Ausnahmen:
  - Zeiger, shared_ptr und Werte aus den Einstellungen (*Params, *Settings): entstehen beim Laden neu
  - Felder mit dem Vermerk  // [nicht speichern]  in derselben Zeile oder in der Zeile darüber (nur Zwischenwerte!)
--check: nichts schreiben, Fehler, wenn die Datei veraltet ist. --list: Felder zeigen."""
import os, re, sys
root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
inc = os.path.join(root, "include", "antsim")
out_path = os.path.join(root, "src", "SaveFields.inl")

LEAF = {"bool", "byte", "ushort", "int", "uint", "float", "double", "int64_t", "long long", "signed char",
        "int2", "int3", "int4", "float2", "float3", "float4", "Random"}
SKIP = re.compile(r"\[nicht speichern\]")
MARK = "@@SKIP@@"


def fail(msg):
    sys.exit("gen_save.py: " + msg)


def clean(text):
    """Kommentare weg; der Vermerk [nicht speichern] bleibt als Marke am Zeilenanfang stehen."""
    out, pending = [], False
    text = re.sub(r"/\*.*?\*/", "", text, flags=re.S)
    for line in text.split("\n"):
        code, _, comment = line.partition("//")
        mark = bool(SKIP.search(comment))
        if code.lstrip().startswith("#"):
            out.append(""); continue
        if not code.strip():
            pending = pending or mark
            continue
        out.append((MARK + " " if mark or pending else "") + code)
        pending = False
    return "\n".join(out)


def block(text, i):
    """Ende des Blocks, dessen { an Stelle i steht (Stelle nach der })."""
    depth = 0
    while True:
        depth += {"{": 1, "}": -1}.get(text[i], 0)
        i += 1
        if depth == 0: return i


structs = {}  # voller Name -> [(Typ, Name, Feldlänge oder None)]
nested = {}   # voller Name -> Namen der inneren Structs


def split(text, sep):
    parts, depth, cur = [], 0, ""
    for c in text:
        if c in "(<{[": depth += 1
        if c in ")>}]": depth -= 1
        if c == sep and depth == 0: parts.append(cur); cur = ""
        else: cur += c
    return parts + [cur]


def members(name, body):
    fields = []
    structs[name] = fields; nested[name] = []
    i, start = 0, 0
    while i < len(body):
        c = body[i]
        if c == "{":
            head = body[start:i]
            m = re.search(r"\b(struct|class|enum)\s+(?:ANTSIM_API\s+)?(\w+)[^()=;]*$", head)
            end = block(body, i)
            if m:
                if m.group(1) != "enum":
                    nested[name].append(m.group(2)); members(name + "::" + m.group(2), body[i + 1:end - 1])
                i = start = end
                if re.match(r"\s*;", body[i:]): i = start = body.index(";", i) + 1
                continue
            if "(" in head.replace("alignas(", ""):  # Funktion mit Rumpf
                i = start = end
                continue
            i = end
            continue
        if c == ";":
            declare(name, fields, body[start:i]); start = i + 1
        i += 1


def declare(owner, fields, d):
    skip = MARK in d
    d = re.sub(r"\b(public|private|protected)\s*:", "", d.replace(MARK, "")).strip()
    if not d or re.match(r"(static|using|typedef|friend|template|enum|struct|class|extern)\b", d): return
    if "(" in re.split(r"[={]", d)[0]: return  # Funktion
    if re.search(r"\boperator\b", d): return
    d = re.sub(r"^(mutable|alignas\(\d+\))\s+", "", d)
    m = re.match(r"(const\s+)?((?:unsigned\s+|signed\s+)?(?:long\s+long|[\w:]+))(\s*<.*?>+)?\s*(.*)$", d, re.S)
    if not m: fail("%s: nicht verstanden: %s" % (owner, d))
    typ = re.sub(r"\s+", " ", (m.group(2) + (m.group(3) or "")).strip()).replace("AntSim::", "").replace("std::", "")
    if typ == "unsigned int": typ = "uint"
    for part in split(m.group(4), ","):
        mm = re.match(r"\s*(\*?)\s*(\w+)\s*(?:\[([\w:]+)\])?\s*(?:[={].*)?$", part, re.S)
        if not mm: fail("%s: nicht verstanden: %s" % (owner, d))
        if mm.group(1) or skip or typ.startswith("shared_ptr") or re.search(r"(Params|Settings)$", typ): continue
        fields.append((typ, mm.group(2), mm.group(3)))


for f in sorted(os.listdir(inc)):
    if not f.endswith(".h") or f in ("umath.h", "Native.h", "SaveGame.h"): continue
    text = clean(open(os.path.join(inc, f), encoding="utf-8").read())
    pos = 0
    for m in re.finditer(r"^    (struct|class)\s+(?:ANTSIM_API\s+)?(\w+)\s*(?::[^{;]*)?\{", text, re.M):
        if m.start() < pos: continue
        end = block(text, m.end() - 1)
        members(m.group(2), text[m.end():end - 1]); pos = end


def resolve(owner, typ):
    """Voller Name eines Struct-Typs, vom Struct owner aus gesehen."""
    scope = owner
    while scope:
        if typ in nested.get(scope, []): return scope + "::" + typ
        scope = scope.rpartition("::")[0]
    return typ if typ in structs else None


order, state = [], {}


def visit(name):
    if name in state: return
    state[name] = 1
    for typ, field, _ in structs[name]:
        m = re.match(r"(?:NativeArray|vector)\s*<\s*(.+?)\s*>$", typ)
        t = m.group(1) if m else typ
        if t in LEAF: continue
        r = resolve(name, t)
        if not r: fail("%s.%s: Typ %s kann der Spielstand nicht. Entweder tools/gen_save.py erweitern oder, wenn es nur ein "
                       "Zwischenwert ist, // [nicht speichern] an das Feld schreiben." % (name, field, typ))
        visit(r)
    order.append(name)


visit("SimWorld")
lines = ["// Automatisch erzeugt von tools/gen_save.py – nicht von Hand ändern. Eingebunden von SaveGame.cpp.",
         "// Je Typ alle Felder, die in den Spielstand kommen, mit ihrem Namen.", ""]
for name in order:
    if "--list" in sys.argv:
        print(name); [print("    %-28s %s%s" % (t, f, "[%s]" % n if n else "")) for t, f, n in structs[name]]
    lines.append("template <typename V> static void Walk(%s& o, V& v)" % name)
    lines.append("{")
    for typ, field, n in structs[name]: lines.append('    v("%s", o.%s);' % (field, field))
    lines += ["}"]
text = "\n".join(lines) + "\n"
old = open(out_path, encoding="utf-8").read() if os.path.exists(out_path) else ""
if "--check" in sys.argv:
    if old != text: fail("src/SaveFields.inl ist veraltet: python3 SimCore/tools/gen_save.py ausführen und mit einchecken")
elif old != text:
    open(out_path, "w", encoding="utf-8", newline="\n").write(text)
if "--list" not in sys.argv: print("%d Typen im Spielstand" % len(order))
