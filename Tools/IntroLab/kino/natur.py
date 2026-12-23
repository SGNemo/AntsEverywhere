# -*- coding: utf-8 -*-
"""Foto-gescannte Natur für den Kinofilm: Gräser, Kräuter, Moos, trockene Halme, Rinde (Poly Haven, CC0; modelle_laden.py)
und geformte Erdkrümel. Alles in cm, Fuß bei z = 0."""
import glob
import os

import bpy
import numpy as np
from mathutils import Matrix

from tier import Mat, nrm

HIER = os.path.dirname(os.path.abspath(__file__))
MO = os.path.join(HIER, "quellen", "modelle")


def _bild(m, pfad, daten, uv=None):
    x = m.n("ShaderNodeTexImage"); x.image = bpy.data.images.load(pfad, check_existing=True); x.interpolation = "Cubic" if not daten else "Linear"
    if daten:
        x.image.colorspace_settings.name = "Non-Color"
    if uv is not None:
        m.l(uv, x.inputs[0])
    return x


def _datei(name, art):
    f = glob.glob(os.path.join(MO, name, "textures", "%s_%s_*" % (name, art)))
    return f[0] if f else None


def scan_mat(name, trocken=.25, licht=.42, satt=.92, hell=1.0, saum=(.95, 1.25, .42), nass=0.0):
    """Blattmaterial aus den Fotos: grün und verwelkt je nach Zufall gemischt, Licht scheint durch, feine Adern und Schmutz"""
    m = Mat("scan_%s_%g" % (name, trocken))
    zu = m.n("ShaderNodeObjectInfo").outputs["Random"]
    z2 = m.math("FRACT", m.math("MULTIPLY", zu, 7.31)); z3 = m.math("FRACT", m.math("MULTIPLY", zu, 23.7))
    pos = m.n("ShaderNodeNewGeometry").outputs["Position"]
    col = _bild(m, _datei(name, "diff"), False).outputs[0]
    d = _datei(name, "dry_diff")
    if d and trocken > 0:
        t = _bild(m, d, False).outputs[0]
        # verwelkt wird es fleckig, von Halm zu Halm verschieden
        w = m.math("ADD", m.noise(pos, .55, 4, .6), m.math("MULTIPLY", z2, .55))
        s = 1.12 - trocken * .95
        w = m.math("MULTIPLY", m.math("SUBTRACT", w, s - .12), 1 / .24, clamp=True)
        col = m.mix(w, col, m.mix(1, t, (.80, .72, .60), "MULTIPLY"))
    hs = m.n("ShaderNodeHueSaturation"); m.l(col, hs.inputs["Color"])
    m.l(m.math("ADD", .488, m.math("MULTIPLY", z3, .022)), hs.inputs["Hue"]); hs.inputs["Saturation"].default_value = satt
    m.l(m.math("MULTIPLY", m.math("ADD", .72, m.math("MULTIPLY", z2, .56)), hell), hs.inputs["Value"]); col = hs.outputs[0]
    # Flecken, Staub und Erdspritzer
    fl = m.math("GREATER_THAN", m.noise(pos, 14, 4, .75), .66)
    col = m.mix(m.math("MULTIPLY", fl, .45), col, (.10, .068, .038))
    col = m.mix(m.math("MULTIPLY", m.noise(pos, 3.2, 5, .7), .22), col, (.20, .165, .115))
    m.l(col, m.b.inputs["Base Color"])
    ro = _datei(name, "rough")
    if ro:
        r = m.n("ShaderNodeRGBToBW"); m.l(_bild(m, ro, True).outputs[0], r.inputs[0])
        m.l(m.math("ADD", .20 - .1 * nass, m.math("MULTIPLY", r.outputs[0], .62)), m.b.inputs["Roughness"])
    nm = m.n("ShaderNodeNormalMap"); nm.inputs[0].default_value = 1.4
    no = _datei(name, "nor_gl")
    if no:
        m.l(_bild(m, no, True).outputs[0], nm.inputs[1])
    bu = m.n("ShaderNodeBump"); bu.inputs["Strength"].default_value = .35; bu.inputs["Distance"].default_value = .006
    m.l(nm.outputs[0], bu.inputs["Normal"]); m.l(m.noise(pos, 70, 4, .7), bu.inputs["Height"])
    m.l(bu.outputs[0], m.b.inputs["Normal"])
    m.b.inputs["Specular IOR Level"].default_value = .38
    tr, mx = m.n("ShaderNodeBsdfTranslucent"), m.n("ShaderNodeMixShader")
    m.l(m.mix(1, col, saum, "MULTIPLY"), tr.inputs[0]); m.l(bu.outputs[0], tr.inputs[1]); mx.inputs[0].default_value = licht
    m.l(m.b.outputs[0], mx.inputs[1]); m.l(tr.outputs[0], mx.inputs[2]); aus = mx.outputs[0]
    al = _datei(name, "alpha")
    if al:
        tp, cut = m.n("ShaderNodeBsdfTransparent"), m.n("ShaderNodeMixShader")
        a = m.n("ShaderNodeRGBToBW"); m.l(_bild(m, al, True).outputs[0], a.inputs[0])
        m.l(m.math("MULTIPLY", m.math("SUBTRACT", a.outputs[0], .35), 1 / .3, clamp=True), cut.inputs[0]); m.l(tp.outputs[0], cut.inputs[1]); m.l(aus, cut.inputs[2]); aus = cut.outputs[0]
    m.l(aus, m.out.inputs[0])
    return m.m


def lade(name, wahl, mat, glatt=1):
    """[(Mesh in cm mit Fuß im Ursprung, größte Ausdehnung)] der Objekte, deren Name in wahl endet"""
    with bpy.data.libraries.load(os.path.join(MO, name, name + ".blend")) as (a, b):
        b.objects = [o for o in a.objects if any(o == name + "_" + w or o == w for w in wahl)]
    r = []
    for o in b.objects:
        if o.type != "MESH":
            continue
        bpy.context.scene.collection.objects.link(o)
        for x in list(o.modifiers):
            o.modifiers.remove(x)
        if glatt:
            x = o.modifiers.new("s", "SUBSURF"); x.levels = x.render_levels = glatt; x.boundary_smooth = "PRESERVE_CORNERS"
        me = bpy.data.meshes.new_from_object(o.evaluated_get(bpy.context.evaluated_depsgraph_get()))
        me.transform(Matrix.Scale(100, 4) @ Matrix.Diagonal((*o.scale, 1)))
        c = np.empty(len(me.vertices) * 3, np.float32); me.vertices.foreach_get("co", c); c = c.reshape(-1, 3)
        z = np.percentile(c[:, 2], .5); u = c[c[:, 2] < z + .08 * np.ptp(c[:, 2])].mean(0)
        me.transform(Matrix.Translation((-u[0], -u[1], -z)))
        me.materials.clear(); me.materials.append(mat)
        for q in me.polygons:
            q.use_smooth = True
        r.append((me, float(np.abs(c - [u[0], u[1], z]).max())))
        bpy.data.objects.remove(o)
    return r


# ------------------------------------------------------------------ Erde
def krume_form(saat, fein=6, lang=1.0):
    """Erdkrümel: viele kleine Klümpchen, die aneinanderkleben, mit Poren; Größe ~1"""
    from scipy.spatial import cKDTree
    r = np.random.default_rng(saat)
    bpy.ops.mesh.primitive_ico_sphere_add(subdivisions=fein, radius=1); o = bpy.context.object
    me = o.data; v = np.empty(len(me.vertices) * 3, np.float32); me.vertices.foreach_get("co", v); v = v.reshape(-1, 3).astype(float)
    # grobe Gestalt: verbeulte Knolle
    d = np.zeros(len(v))
    for k, a in ((5, .22), (14, .12)):
        c = nrm(r.normal(size=(k, 3))); w = r.normal(size=k); d += a * (np.exp(-((v[:, None] - c[None]) ** 2).sum(-1) * k * .3) * w).sum(1)
    p = v * (1 + d)[:, None]
    for k, a in ((26, .22), (130, .105), (700, .046), (3500, .020)):
        c = nrm(r.normal(size=(k, 3))); g = r.uniform(.55, 1.3, k); e = 2.0 / np.sqrt(k)
        di, i = cKDTree(c).query(nrm(p + r.normal(0, .02 * e, 3)), k=2)
        h = np.sqrt(np.maximum(1 - (di[:, 0] / (e * 1.05)) ** 2, 0)) * g[i[:, 0]] - .55
        p = p + v * (a * h)[:, None]
    p = p * [lang, 1, .82]; p = p / (np.percentile(np.linalg.norm(p, axis=1), 90) * 2)
    me.vertices.foreach_set("co", p.astype(np.float32).ravel()); me.update()
    for f in me.polygons:
        f.use_smooth = True
    bpy.context.scene.collection.objects.unlink(o)
    bpy.context.scene.collection.objects.link(o)
    return o


def erd_farbe(m, tc, zu, dunkel=1.0):
    """Lehmige Gartenerde: Humus, Lehm, helle Quarzpünktchen, Staub obenauf"""
    n1 = m.noise(tc, 1.6, 5, .62); n2 = m.noise(tc, 9, 5, .7); n3 = m.noise(tc, 38, 3, .6)
    a = m.math("ADD", m.math("MULTIPLY", n1, .55), m.math("MULTIPLY", n2, .45))
    a = m.math("ADD", a, m.math("MULTIPLY", m.math("SUBTRACT", zu, .5), .14))
    k = dunkel
    c = m.ramp(a, [(.28, (.040 * k, .026 * k, .0165 * k)), (.45, (.082 * k, .055 * k, .034 * k)), (.60, (.140 * k, .097 * k, .061 * k)), (.78, (.215 * k, .157 * k, .103 * k))])
    q = m.math("GREATER_THAN", n3, .69)
    c = m.mix(m.math("MULTIPLY", q, .75), c, (.42, .35, .26))
    s = m.math("LESS_THAN", n3, .30)
    return m.mix(m.math("MULTIPLY", s, .7), c, (.012, .008, .006))


def krume_mat(name="krume", dunkel=1.0):
    m = Mat(name)
    tc = m.n("ShaderNodeTexCoord").outputs["Object"]; zu = m.n("ShaderNodeObjectInfo").outputs["Random"]
    ve = m.n("ShaderNodeVectorMath", operation="ADD"); m.l(tc, ve.inputs[0])
    cb = m.n("ShaderNodeCombineXYZ"); m.l(m.math("MULTIPLY", zu, 60), cb.inputs[0]); m.l(cb.outputs[0], ve.inputs[1]); t = ve.outputs[0]
    m.l(erd_farbe(m, t, zu, dunkel), m.b.inputs["Base Color"])
    m.l(m.math("ADD", .62, m.math("MULTIPLY", m.noise(t, 12, 3), .5), clamp=True), m.b.inputs["Roughness"]); m.b.inputs["Specular IOR Level"].default_value = .32
    bu = m.n("ShaderNodeBump"); bu.inputs["Strength"].default_value = .8; bu.inputs["Distance"].default_value = .03
    m.l(m.noise(t, 26, 6, .75), bu.inputs["Height"]); m.l(bu.outputs[0], m.b.inputs["Normal"])
    return m.m


def nadeln(mitte, radius, zahl, saat, hoch, sammlung, erlaubt):
    """braune Fichtennadeln, einzeln und unregelmäßig hingestreut (wie im Steam-Bild); erlaubt(objekt, x, y) darf eine Nadel ablehnen"""
    r = np.random.default_rng(saat); m = Mat("nadel"); zu = m.n("ShaderNodeObjectInfo").outputs["Random"]; tc = m.n("ShaderNodeTexCoord").outputs["Object"]
    m.l(m.mix(m.noise(tc, 9, 5, .7), m.ramp(zu, [(0, (.090, .042, .018)), (.45, (.170, .085, .036)), (.8, (.230, .135, .062)), (1, (.075, .070, .026))]), (.035, .020, .011)), m.b.inputs["Base Color"])
    m.b.inputs["Roughness"].default_value = .48
    u = np.linspace(0, 1, 40); seg = 14; w = np.linspace(0, 2 * np.pi, seg, endpoint=False); formen = []
    for k in range(6):
        ra = .026 * np.minimum(1, np.minimum(u / .05 + .35, (1 - u) / .10 + .02)); ka = 1 + .16 * np.cos(4 * w)
        c = np.stack([(u - .5) * r.uniform(1.0, 1.7), r.uniform(.03, .14) * np.sin(np.pi * u) + .012 * np.sin(u * 23 + k), .010 * np.sin(u * 17)], 1)
        v = c[:, None] + np.stack([0 * w[None] * ra[:, None], np.cos(w) * ka * ra[:, None], np.sin(w) * ka * ra[:, None] * .8], -1)
        i, j = np.meshgrid(np.arange(39), np.arange(seg), indexing="ij"); a, b = i * seg + j, i * seg + (j + 1) % seg
        me = bpy.data.meshes.new("nadel%d" % k); me.from_pydata(v.reshape(-1, 3).tolist(), [], np.stack([a, b, b + seg, a + seg], -1).reshape(-1, 4).tolist())
        me.polygons.foreach_set("use_smooth", np.ones(len(me.polygons), bool)); me.materials.append(m.m); formen.append(me)
    for k in range(zahl):
        a, d = r.random() * 2 * np.pi, radius * np.sqrt(r.random()); x, y, dr, gr = mitte[0] + d * np.cos(a), mitte[1] + d * np.sin(a), r.uniform(0, 2 * np.pi), r.uniform(.6, 1.0)
        dx, dy = np.cos(dr) * .4 * gr, np.sin(dr) * .4 * gr; h = lambda p, q: float(np.asarray(hoch(np.array([p]), np.array([q]))).ravel()[0])
        z0, z1 = h(x - dx, y - dy), h(x + dx, y + dy)
        if abs(z1 - z0) > .5:
            continue
        o = bpy.data.objects.new("nadel", formen[k % 6]); sammlung.objects.link(o)
        o.matrix_world = Matrix.Translation((x, y, max((z0 + z1) / 2, h(x, y)) + .03 * gr)) @ Matrix.Rotation(dr, 4, "Z") @ Matrix.Rotation(-np.arctan2(z1 - z0, .8 * gr), 4, "Y") @ Matrix.Rotation(r.uniform(-.6, .6), 4, "X") @ Matrix.Scale(gr, 4)
        if not erlaubt(o, x, y):
            bpy.data.objects.remove(o)
