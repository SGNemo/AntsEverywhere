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
          ("motion", "MotionSettings", "MotionSettings.h"), ("motion.food", "FoodSettings", "MotionSettings.h"),
          ("ants.colony", "ColonySettings", "ColonySettings.h"), ("ants.habitat", "HabitatSettings", "HabitatSettings.h"),
          ("ants.foraging", "ForagingSettings", "ForagingSettings.h"), ("ants.year", "YearSettings", "YearSettings.h"),
          ("ants.hygiene", "HygieneSettings", "HygieneSettings.h"), ("ants.alarm", "AlarmSettings", "AlarmSettings.h"),
          ("ants.tasks", "TaskSettings", "TaskSettings.h"), ("ants.connect", "ConnectSettings", "ConnectSettings.h")]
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
prefix = {"soil": "soil.", "ants": "ants.", "motion": "motion.", "motion.food": "food.", "ants.colony": "colony.", "ants.habitat": "habitat.",
          "ants.foraging": "foraging.", "ants.year": "year.", "ants.hygiene": "hygiene.", "ants.alarm": "alarm.", "ants.tasks": "tasks.", "ants.connect": "connect."}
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
lines += ['    err = "Unbekannter Wert \'" + k + "\' (siehe antsim params)";', '    return false;', '}', '']
# GetSetting: Wert als Text (gleiche Schlüssel wie ApplySetting)
lines += ['bool GetSetting(const SoilSettings& soil, const AntSettings& ants, const MotionSettings& motion, const std::string& k, std::string& out, std::string& err)',
          '{', '    char b[64];']
def getline(key, obj, typ, name):
    f, c = fmt[typ]
    val = '%s.%s ? "true" : "false"' % (obj, name) if typ == "bool" else "%s%s.%s" % (c, obj, name)
    return '    if (k == "%s") { std::snprintf(b, sizeof b, %s, %s); out = b; return true; }' % (key, f, val)
for obj, struct, header in groups:
    for typ, name in fields(header, struct):
        lines.append(getline(prefix[obj] + name, obj, typ, name))
seen2 = set()
for obj, struct, header in groups:
    for typ, name in fields(header, struct):
        if name in seen2: continue
        seen2.add(name); lines.append(getline(name, obj, typ, name))
lines += ['    err = "Unbekannter Wert \'" + k + "\' (siehe antsim params)";', '    return false;', '}', '']
# SettingNames: alle Schlüssel mit Bereich (für Konsolen-Vervollständigung)
lines += ['std::vector<std::string> SettingNames()', '{', '    return {']
for obj, struct, header in groups:
    for typ, name in fields(header, struct):
        lines.append('        "%s%s",' % (prefix[obj], name))
lines += ['    };', '}', '']
# ListSettingsText: alles als Text "name = wert" je Zeile (ListSettings druckt das)
lines += ['std::string ListSettingsText(const SoilSettings& soil, const AntSettings& ants, const MotionSettings& motion)', '{',
          '    std::string r; char b[160];']
last = None
for obj, struct, typ, name in lst:
    if struct != last:
        lines.append('    r += "# %s\\n";' % struct); last = struct
    f, c = fmt[typ]
    val = '%s.%s ? "true" : "false"' % (obj, name) if typ == "bool" else "%s%s.%s" % (c, obj, name)
    lines.append('    std::snprintf(b, sizeof b, "%s = " %s "\\n", %s); r += b;' % (name, f, val))
lines += ['    return r;', '}', '',
          'void ListSettings(SoilSettings& soil, AntSettings& ants, MotionSettings& motion) { std::fputs(ListSettingsText(soil, ants, motion).c_str(), stdout); }', '']
open(os.path.join(root, "src", "SettingsTable.cpp"), "w", encoding="utf-8").write("\n".join(lines))
open(os.path.join(inc, "SettingsTable.h"), "w", encoding="utf-8").write(
    "// Automatisch erzeugt von tools/gen_settings.py\n#pragma once\n#include <string>\n#include <vector>\n#include \"antsim/Api.h\"\n#include \"antsim/SoilSettings.h\"\n#include \"antsim/AntSettings.h\"\n#include \"antsim/MotionSettings.h\"\n\n"
    "ANTSIM_API bool ApplySetting(AntSim::SoilSettings& soil, AntSim::AntSettings& ants, AntSim::MotionSettings& motion, const std::string& k, const std::string& v, std::string& err);\n"
    "ANTSIM_API void ListSettings(AntSim::SoilSettings& soil, AntSim::AntSettings& ants, AntSim::MotionSettings& motion);\n"
    "/// Wert als Text (gleiche Schlüssel wie ApplySetting: soil./ants./motion./food.name oder kurz). false = unbekannt.\n"
    "ANTSIM_API bool GetSetting(const AntSim::SoilSettings& soil, const AntSim::AntSettings& ants, const AntSim::MotionSettings& motion, const std::string& k, std::string& out, std::string& err);\n"
    "/// Alle Schlüssel mit Bereich, z. B. \"soil.sizeX\".\n"
    "ANTSIM_API std::vector<std::string> SettingNames();\n"
    "/// Alle Werte als Text, eine Zeile je Wert (wie antsim params).\n"
    "ANTSIM_API std::string ListSettingsText(const AntSim::SoilSettings& soil, const AntSim::AntSettings& ants, const AntSim::MotionSettings& motion);\n")
print("%d Einstellungen" % len(lst))
