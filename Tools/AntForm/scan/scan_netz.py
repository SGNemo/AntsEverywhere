# -*- coding: utf-8 -*-
"""Macht aus einem Mikro-CT-Volumen eine Oberfläche.
  python3 -I scan_netz.py VOLUMEN ZIEL.npz [--schritt 2] [--glatt 1.0] [--schwelle auto] [--kasten z0,z1,y0,y1,x0,x1] [--dreiecke 1500000]
VOLUMEN: mehrseitiges TIFF oder Ordner mit Schnittbildern. Netz in Mikrometern (--voxel). Rohdaten nie einchecken."""
import argparse
import glob
import os

import numpy as np


def laden(pfad, schritt, kasten):
    import tifffile
    if os.path.isdir(pfad):
        d = sorted(glob.glob(os.path.join(pfad, "*.tif*")))
        lies, n = (lambda i: tifffile.imread(d[i])), len(d)
    else:
        try:
            m = tifffile.memmap(pfad, mode="r"); lies, n = (lambda i: m[i]), len(m)
        except ValueError:                                    # gepackt gespeichert
            t = tifffile.TiffFile(pfad); s = t.series[0]; lies, n = (lambda i: s.pages[i].asarray()), len(s.pages)
    k = kasten or [0, n, 0, None, 0, None]; z1 = min(k[1], n)
    r = []
    for z in range(k[0], z1 - schritt + 1, schritt):          # immer schritt Schichten mitteln: weniger Rauschen als Auslassen
        b = np.mean([lies(z + i)[k[2]:k[3], k[4]:k[5]].astype(np.float32) for i in range(schritt)], 0)
        h, w = (s // schritt * schritt for s in b.shape)
        r.append(b[:h, :w].reshape(h // schritt, schritt, w // schritt, schritt).mean((1, 3)))
    return np.stack(r).astype(np.float32), np.array([k[0], k[2], k[4]], float)


def netz(V, schwelle, glatt, dreiecke):
    from scipy import ndimage as nd
    from skimage import filters, measure
    if glatt:
        V = nd.gaussian_filter(V, glatt)
    if schwelle is None:
        schwelle = float(filters.threshold_otsu(V[::2, ::2, ::2]))
    M, n = nd.label(V > schwelle)
    gross = np.bincount(M.ravel()); gross[0] = 0
    k = gross.argmax(); fremd = nd.binary_dilation(M == k, iterations=2)
    V = np.where(fremd, V, np.minimum(V, schwelle * .5))      # nur das größte Stück bleibt, ohne harte Schnittkante
    V = np.pad(V, 1, constant_values=float(V.min()))
    v, f, _, _ = measure.marching_cubes(V, schwelle); v -= 1
    if len(f) > dreiecke:
        import fast_simplification as fs
        v, f = fs.simplify(v.astype(np.float32), f.astype(np.int32), 1 - dreiecke / len(f))
    return v, f, schwelle, gross[k] / gross.sum(), n


def main():
    p = argparse.ArgumentParser()
    p.add_argument("volumen"); p.add_argument("ziel")
    p.add_argument("--schritt", type=int, default=2); p.add_argument("--glatt", type=float, default=1.0)
    p.add_argument("--schwelle", type=float); p.add_argument("--voxel", type=float, default=2.44)
    p.add_argument("--kasten", type=lambda s: [int(x) for x in s.split(",")]); p.add_argument("--dreiecke", type=int, default=1500000)
    a = p.parse_args()
    V, o = laden(a.volumen, a.schritt, a.kasten)
    v, f, s, anteil, n = netz(V, a.schwelle, a.glatt, a.dreiecke)
    v = ((v + .5) * a.schritt + o) * a.voxel
    np.savez_compressed(a.ziel, v=v[:, ::-1].astype(np.float32), f=f.astype(np.int32))      # Achsen x, y, z; Umlauf zeigt nach außen (an einer Kugel geprüft)
    print("Volumen", V.shape, "Schwelle %.1f" % s, "Stücke", n, "Anteil des größten %.3f" % anteil, "Netz", len(v), len(f))


if __name__ == "__main__":
    main()
