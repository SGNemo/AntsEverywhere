# -*- coding: utf-8 -*-
"""Wasser als Körper statt als Tuch: Die gerechneten Bahnen (felsfall.py) füllen ein Raster mit Wasser, daraus entsteht eine
geschlossene Oberfläche mit runden Rinnsalen, die am Fels anliegt und unten in das Becken übergeht. So hält Oberflächenspannung bei
2,5 cm Fallhöhe wirklich zusammen. Achsen und Maße wie felsfall.py (cm)."""
import bpy
import numpy as np
from scipy import ndimage as nd
from scipy.sparse import coo_matrix, csr_matrix
from scipy.sparse.csgraph import connected_components
from scipy.spatial import cKDTree
from skimage.measure import marching_cubes

H = .015                       # Raster
NASS = .012                    # so tief unter Fels und Becken liegt die Fläche, wo kein Wasser ist: Sie taucht dort weg


def fels_abstand(fv, ff):
    """Gibt f(Orte) = Abstand zum Fels (innen negativ) und Normale."""
    d = fv[ff]
    fl = np.cross(d[:, 1] - d[:, 0], d[:, 2] - d[:, 0])
    gr = np.linalg.norm(fl, axis=1)
    # große Dreiecke mehrfach belegen, damit der nächste Punkt überall nah ist
    r = np.random.default_rng(1)
    n = np.maximum(1, np.ceil(gr / 2 / .0004).astype(int)).clip(1, 400)
    k = np.repeat(np.arange(len(ff)), n)
    a = np.sqrt(r.random(len(k))); b = r.random(len(k))
    p = d[k, 0] * (1 - a)[:, None] + d[k, 1] * (a * (1 - b))[:, None] + d[k, 2] * (a * b)[:, None]
    p = np.r_[p, d.mean(1)]; k = np.r_[k, np.arange(len(ff))]
    nn = fl[k] / (gr[k][:, None] + 1e-12)
    baum = cKDTree(p)

    def f(q):
        e, i = baum.query(q, k=6, workers=-1)
        nor = nn[i].mean(1)
        nor /= np.linalg.norm(nor, axis=1, keepdims=True) + 1e-9
        s = ((q[:, None] - p[i]) * nn[i]).sum(2).mean(1)
        return np.where(np.abs(s) > e[:, 0], s, np.sign(s) * e[:, 0]), nor
    return f


def koerper(bahnen, fv, ff, dt, dreiecke=60000):
    """bahnen: Liste (P, L, W, A, menge [cm³/s je Bahn]). Zurück: v, f, daten (Rand, Weiß, Fuß, quer, Laufzeit, Dicke), Normalen, Luft ohne das Ausblenden am Fuß"""
    lo, hi = np.array([-1.1, -1.3, -.2]), np.array([1.75, 1.45, 2.95])
    dim = np.ceil((hi - lo) / H).astype(int)
    masse, haftend = np.zeros(dim), np.zeros(dim)                                              # frei fallend, am Fels laufend
    pk, pt, pw = [], [], []
    for k, (P, L, W, A, menge) in enumerate(bahnen):
        n, S = A.shape
        # die Wassermenge schwankt langsam: Verdickungen laufen wie Perlen an den Rinnsalen hinunter
        t = np.arange(S) * dt
        for i in range(n):
            e = np.flatnonzero(A[i])[-1] + 1
            if e < 8:
                continue
            # im freien Fall wachsen sie; ganz reißen die Stränge auf so kurzer Strecke nicht ab
            fall = np.cumsum(L[i, :e] > .05) * dt
            stark = np.clip(.18 + fall * 8, 0, .60)
            # das Rinnsal pendelt etwas, je weiter es fällt
            p = P[i, :e] + np.c_[np.sin(t[:e] * 75 + k * 2.3), .6 * np.sin(t[:e] * 58 + k), 0 * t[:e]] * np.clip(fall * 1.1, 0, .035)[:, None]
            perle = 1 + stark * np.sin(t[:e] * 170 + 2.1 * np.sin(t[:e] * 61 + k) + k * 1.7) + .12 * np.sin(t[:e] * 330 + k)
            m = menge * dt * perle
            s = 3                                                                          # Zwischenschritte, damit schnelle Bahnen nicht perlen
            q = np.concatenate([p[:-1] + (p[1:] - p[:-1]) * j / s for j in range(s)])
            g = np.tile(m[:-1] / s, s)
            c = np.floor((q - lo) / H).astype(int)
            ok = ((c >= 0) & (c < dim)).all(1)
            ok &= q[:, 0] < 1.3                                                                 # rechts daneben hinge das Wasser über den Felsrand
            am = np.tile(L[i, :e - 1] < .02, s)
            np.add.at(masse, tuple(c[ok & ~am].T), g[ok & ~am])
            np.add.at(haftend, tuple(c[ok & am].T), g[ok & am])
            pk.append(p); pt.append(t[:e]); pw.append(W[i, :e] * .38 + np.clip(.10 - p[:, 2], 0, .10) * 2.4)
    wasser, film = (nd.gaussian_filter(x / H ** 3, 1.7) for x in (masse, haftend))                                          # Anteil Wasser je Zelle
    breit = nd.gaussian_filter(masse / H ** 3, 4.2)                                                                       # für den Fuß der Strahlen
    print("  Wasser im Raster %.3f cm³" % (masse.sum() + haftend.sum()))
    nah = nd.binary_dilation(wasser + film + breit > .03, iterations=4)
    idx = np.argwhere(nah)
    ort = lo + (idx + .5) * H
    fels = fels_abstand(fv, ff)
    s, _ = fels(ort)
    s = np.minimum(np.where(np.isfinite(s), s, 9), ort[:, 2])
    feld = np.zeros(dim)
    # Wasser rundet sich: unterhalb von einem Viertel Füllung reißt es, darüber steht es prall
    # am Fels ist der Film dünn, höchstens gut einen halben Millimeter: dicker stünde er wie Gelee. Rechts außen stand ein starrer Zapfen, dort läuft er aus
    voll = wasser[tuple(idx.T)] + 1.6 * film[tuple(idx.T)] * np.clip((.082 - s) / .055, 0, 1) * np.clip((1.16 - ort[:, 0]) / .12, 0, 1)
    # wo ein Strahl auftrifft, läuft er auf dem letzten Millimeter in den Film aus, statt als Rohr zu enden. Ungleichmäßig, denn ein runder
    # Kragen sah im Spiel aus wie eine Glocke (Runde 26)
    zack = .5 + .5 * np.sin(ort[:, 0] * 41 + 3 * np.sin(ort[:, 2] * 13)) * np.sin(ort[:, 1] * 37 + 2 * np.sin(ort[:, 0] * 19))
    voll = np.maximum(voll, (1.3 + 1.2 * zack) * breit[tuple(idx.T)] * np.clip((.055 + .055 * zack - s) / .08, 0, 1) ** 1.6)
    feld[tuple(idx.T)] = np.clip(voll / .62, 0, 1.6) * .9 + 1 / (1 + np.exp(np.clip((s + NASS) / .009, -40, 40)))
    feld = nd.gaussian_filter(feld, .8)
    v, f, _, _ = marching_cubes(feld, .5, mask=nd.binary_erosion(nah, iterations=2))
    me = bpy.data.meshes.new("koerper")
    me.from_pydata((lo + (v + .5) * H).tolist(), [], f.tolist())
    o = bpy.data.objects.new("koerper", me); bpy.context.scene.collection.objects.link(o)
    vv = lo + (v + .5) * H
    sv, _ = fels(vv); sv = np.minimum(sv, vv[:, 2])
    weg = sv[f].max(1) < -.004                                                               # nur, wo Wasser vor dem Fels steht
    f = f[~weg]
    # kleine Fetzen weg
    e = np.r_[f[:, :2], f[:, 1:]]
    _, lab = connected_components(coo_matrix((np.ones(len(e)), (e[:, 0], e[:, 1])), shape=(len(v), len(v))), directed=False)
    zahl = np.bincount(lab[f[:, 0]], minlength=lab.max() + 1)
    frei = np.bincount(lab, weights=np.where(np.isfinite(sv), sv, 9)) / np.maximum(np.bincount(lab), 1) > .05   # Tropfen in der Luft bleiben, Kleckse am Fels nicht
    print("  Stücke", sorted(zahl[zahl > 260].tolist())[::-1][:12])
    k = lab[f[:, 0]]
    f = f[(zahl[k] > 5000) | (frei[k] & (zahl[k] > 260))]
    b, inv = np.unique(f, return_inverse=True)
    me = bpy.data.meshes.new("k2"); me.from_pydata(vv[b].tolist(), [], inv.reshape(-1, 3).tolist()); o.data = me
    if len(f) > dreiecke:
        m = o.modifiers.new("d", "DECIMATE"); m.ratio = dreiecke / len(f)
    dg = bpy.context.evaluated_depsgraph_get()
    e = o.evaluated_get(dg).to_mesh()
    v = np.empty(len(e.vertices) * 3); e.vertices.foreach_get("co", v); v = v.reshape(-1, 3)
    e.calc_loop_triangles()
    f = np.empty(len(e.loop_triangles) * 3, np.int32); e.loop_triangles.foreach_get("vertices", f); f = f.reshape(-1, 3)
    bpy.data.objects.remove(o)
    # Normale aus dem Feld: glatter als aus den Dreiecken
    c = ((v - lo) / H - .5).T
    glatt = nd.gaussian_filter(feld, 1.7)
    nn = -np.stack([nd.map_coordinates(g, c, order=3, mode="nearest") for g in np.gradient(glatt)], 1)
    nn /= np.linalg.norm(nn, axis=1, keepdims=True) + 1e-9
    fn = np.cross(v[f[:, 1]] - v[f[:, 0]], v[f[:, 2]] - v[f[:, 0]])
    if ((fn * nn[f[:, 0]]).sum(1) < 0).mean() > .5:
        f = f[:, ::-1]
    s, _ = fels(v)
    dicke = np.minimum(s, v[:, 2] + .06)
    pk, pt, pw = map(np.concatenate, (pk, pt, pw))
    d, i = cKDTree(pk).query(v, k=24, workers=-1)
    g = 1 / (d + .01) ** 2; g /= g.sum(1, keepdims=True)
    luft = (g * pw[i]).sum(1)
    # auf der Fläche glätten, damit das Weiß ohne Sprünge ausläuft
    e = np.r_[f[:, [0, 1]], f[:, [1, 2]], f[:, [2, 0]]]; e = np.r_[e, e[:, ::-1]]
    M = csr_matrix((np.ones(len(e)), (e[:, 0], e[:, 1])), shape=(len(v), len(v))); M = M.multiply(1 / np.maximum(M.sum(1), 1)).tocsr()
    for _ in range(10):
        luft = .5 * luft + .5 * (M @ luft)
    # Laufzeit nur nach der Höhe (etwas nach vorn gekippt, damit auch flache Stellen zählen), quer = Ort: Nimmt man je Punkt die Zeit der
    # nächsten Bahn, mischen sich verschieden alte Bahnen, und das Muster steht wie Höhenlinien auf dem Wasser
    tiefer = -pk[:, 2] - .5 * pk[:, 1]
    st = np.linspace(tiefer.min(), tiefer.max(), 50)
    mitte = np.array([np.median(pt[np.abs(tiefer - x) < .05]) if (np.abs(tiefer - x) < .05).any() else np.nan for x in st])
    ok = np.isfinite(mitte)
    mitte = np.maximum.accumulate(nd.gaussian_filter1d(np.interp(st, st[ok], mitte[ok]), 2.5, mode="nearest")) + .004 * (st - st[0])
    zeit, quer = np.interp(-v[:, 2] - .5 * v[:, 1], st, mitte), v[:, 0]
    fuss = np.clip(1 - (v[:, 2] + .02) / .35, 0, 1)
    rand = np.clip(np.minimum((s + .002) / .030, (v[:, 2] - .01) / .15), 0, 1)          # unten geht es weich ins Becken über
    print("  Körper", len(f), "Dreiecke, dick im Mittel %.3f, 90%% %.3f" % (dicke[s > 0].mean(), np.percentile(dicke, 90)))
    return v, f, np.stack([rand, np.clip(luft, 0, 1) * np.clip((v[:, 2] - .02) / .20, 0, 1), fuss, quer, zeit, np.clip(dicke, 0, .3)], 1), nn, luft
