# -*- coding: utf-8 -*-
"""Bach für den Gesamtentwurf: erst `python3 bach.py boden` (Bett in out/bach), dann
  python3 bild.py ZIEL ganz --licht warm --szene out/bach --extra bach_extra.py,biotop.py
Eigener Namensraum, damit sich die Variablen der Skripte nicht überschreiben."""
_bach = os.path.join(HERE, "bach.py")
exec(compile(open(_bach, encoding="utf-8").read(), _bach, "exec"), {"__name__": "bach", "__file__": _bach, "glob": globals()})
