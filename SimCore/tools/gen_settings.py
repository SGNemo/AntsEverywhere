#!/usr/bin/env python3
"""Erzeugt include/antsim/SettingsTable.h + src/SettingsTable.cpp aus den Einstellungs-Structs der Header (für "antsim --set name=wert" und "antsim params").
Liest Felder der Form `typ name = wert;` in SoilSettings, AntSettings, MotionSettings und FoodSettings."""
import os, re, sys
root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
inc = os.path.join(root, "include", "antsim")

def fields(header, struct):
    s = open(os.path.join(inc, header), encoding="utf-8").read()
    m = re.search(r"struct\s+%s\s*\{" % struct, s)
    if not m: sys.exit("struct %s nicht gefunden in %s" % (struct, header))
    i, depth = m.end(), 1
    while depth:
        depth += {"{": 1, "}": -1}.get(s[i], 0); i += 1
    body = re.sub(r"//[^\n]*", "", s[m.end():i - 1])
    out = []
    for decl in body.split(";"):
        decl = decl.strip()
        mm = re.match(r"^(float|int|bool|uint|unsigned int|NestStart)\s+(.*)$", decl, re.S)
        if not mm or "(" in decl: continue
        typ, rest = mm.groups()
        for part in rest.split(","):
            name = part.split("=")[0].strip()
            if re.match(r"^[A-Za-z_]\w*$", name): out.append((typ, name))
    return out

groups = [("soil", "SoilSettings", "SoilSettings.h"), ("ants", "AntSettings", "AntSettings.h"),
          ("motion", "MotionSettings", "MotionSettings.h"), ("motion.food", "FoodSettings", "MotionSettings.h")]
lines = ['// Automatisch erzeugt von tools/gen_settings.py – nicht von Hand ändern.',
         '#include "antsim/SettingsTable.h"', '#include <cstdio>', '#include <cstdlib>', '', 'using namespace AntSim;', '',
         'namespace {',
         'bool B(const std::string& v) { return v == "1" || v == "true" || v == "ja" || v == "True"; }',
         'NestStart NS(const std::string& v) { return (v == "1" || v == "Zufaellig" || v == "zufaellig") ? NestStart::Zufaellig : NestStart::Vorne; }',
         '}', '',
         'bool ApplySetting(SoilSettings& soil, AntSettings& ants, MotionSettings& motion, const std::string& k, const std::string& v, std::string& err)',
         '{']
conv = {"float": "(float)std::atof(v.c_str())", "int": "std::atoi(v.c_str())", "bool": "B(v)",
        "uint": "(uint)std::strtoul(v.c_str(), nullptr, 10)", "unsigned int": "(uint)std::strtoul(v.c_str(), nullptr, 10)", "NestStart": "NS(v)"}
fmt = {"float": ('"%g"', "(double)"), "int": ('"%d"', ""), "bool": ('"%s"', ""), "uint": ('"%u"', ""), "unsigned int": ('"%u"', ""), "NestStart": ('"%d"', "(int)")}
seen = set(); lst = []
prefix = {"soil": "soil.", "ants": "ants.", "motion": "motion.", "motion.food": "food."}
# eindeutige Namen mit Bereich (soil./ants./motion./food.), z. B. für doppelte Namen wie "enabled"
for obj, struct, header in groups:
    for typ, name in fields(header, struct):
        lines.append('    if (k == "%s%s") { %s.%s = %s; return true; }' % (prefix[obj], name, obj, name, conv[typ]))
# kurze Namen: der erste Bereich gewinnt (Reihenfolge wie ColonyLab --set)
for obj, struct, header in groups:
    for typ, name in fields(header, struct):
        if name in seen: continue
        seen.add(name)
        lines.append('    if (k == "%s") { %s.%s = %s; return true; }' % (name, obj, name, conv[typ]))
        lst.append((obj, struct, typ, name))
lines += ['    err = "Unbekannter Wert \'" + k + "\' (siehe antsim params)";', '    return false;', '}', '',
          'void ListSettings(SoilSettings& soil, AntSettings& ants, MotionSettings& motion)', '{']
last = None
for obj, struct, typ, name in lst:
    if struct != last:
        lines.append('    std::printf("# %s\\n");' % struct); last = struct
    f, c = fmt[typ]
    val = '%s.%s ? "true" : "false"' % (obj, name) if typ == "bool" else "%s%s.%s" % (c, obj, name)
    lines.append('    std::printf("%s = " %s "\\n", %s);' % (name, f, val))
lines += ['}', '']
open(os.path.join(root, "src", "SettingsTable.cpp"), "w", encoding="utf-8").write("\n".join(lines))
open(os.path.join(inc, "SettingsTable.h"), "w", encoding="utf-8").write(
    "// Automatisch erzeugt von tools/gen_settings.py\n#pragma once\n#include <string>\n#include \"antsim/Api.h\"\n#include \"antsim/SoilSettings.h\"\n#include \"antsim/AntSettings.h\"\n#include \"antsim/MotionSettings.h\"\n\n"
    "ANTSIM_API bool ApplySetting(AntSim::SoilSettings& soil, AntSim::AntSettings& ants, AntSim::MotionSettings& motion, const std::string& k, const std::string& v, std::string& err);\n"
    "ANTSIM_API void ListSettings(AntSim::SoilSettings& soil, AntSim::AntSettings& ants, AntSim::MotionSettings& motion);\n")
print("%d Einstellungen" % len(lst))
