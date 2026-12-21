#!/usr/bin/env python3
"""Erzeugt für jede SimCore/src/*.cpp eine Hülle im Unreal-Modul AntSimCore (Unreal kompiliert nur Dateien im Modulordner).
Nach neuen/gelöschten .cpp-Dateien in SimCore/src einmal ausführen (compare.sh macht es automatisch)."""
import glob, os
root = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
src = os.path.join(root, "SimCore", "src")
dst = os.path.join(root, "Unreal", "AntsEverywhere", "Source", "AntSimCore", "Private", "SimCore")
os.makedirs(dst, exist_ok=True)
want = set()
for f in sorted(glob.glob(os.path.join(src, "*.cpp"))):
    name = os.path.basename(f)
    want.add("SC_" + name)
    rel = os.path.relpath(f, dst).replace(os.sep, "/")
    body = ("// Automatisch erzeugt von SimCore/tools/sync_unreal.py: kompiliert %s im Unreal-Modul mit.\n"
            "#include \"%s\"\n" % (name, rel))
    path = os.path.join(dst, "SC_" + name)
    if not os.path.exists(path) or open(path).read() != body:
        open(path, "w").write(body)
for f in glob.glob(os.path.join(dst, "SC_*.cpp")):
    if os.path.basename(f) not in want:
        os.remove(f)
print("%d Dateien" % len(want))
