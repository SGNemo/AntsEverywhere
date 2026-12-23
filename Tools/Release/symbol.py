#!/usr/bin/env python3
"""Programmsymbol und Startbild der .exe zeichnen: python3 Tools/Release/symbol.py [vorschau.png]
Unreal nimmt beide von selbst: Build/Windows/Application.ico (Symbol) und Content/Splash/Splash.bmp (Bild beim Start)."""
import math, sys
from pathlib import Path
from PIL import Image, ImageDraw, ImageFilter, ImageFont

ZIEL = Path(__file__).resolve().parents[2] / "Unreal/AntsEverywhere"
S = 2048  # groß zeichnen, dann verkleinern


def kachel():
    """Ameise von oben (eigene Zeichnung) auf einer erdbraunen Kachel mit hellem Schein."""
    schein = Image.new("L", (S, S), 0)
    ImageDraw.Draw(schein).ellipse([S * .14, S * .14, S * .86, S * .86], fill=255)
    schein = schein.filter(ImageFilter.GaussianBlur(S * .12))
    grund = Image.composite(Image.new("RGB", (S, S), (233, 190, 122)), Image.new("RGB", (S, S), (120, 74, 36)), schein)

    ameise = Image.new("L", (S, S), 0)
    d = ImageDraw.Draw(ameise)

    def linie(punkte, breite):
        p = [(x * S, y * S) for x, y in punkte]
        d.line(p, fill=255, width=int(breite * S), joint="curve")
        for x, y in p:
            r = breite * S / 2
            d.ellipse([x - r, y - r, x + r, y + r], fill=255)

    def oval(x, y, rx, ry):
        d.ellipse([(x - rx) * S, (y - ry) * S, (x + rx) * S, (y + ry) * S], fill=255)

    for s in (-1, 1):
        def m(*ps):
            return [(.5 + s * x, y) for x, y in ps]
        linie(m((.04, .41), (.20, .33), (.27, .17)), .026)   # Vorderbein
        linie(m((.04, .46), (.24, .44), (.37, .53)), .026)   # Mittelbein
        linie(m((.04, .50), (.20, .59), (.29, .85)), .026)   # Hinterbein
        linie(m((.03, .23), (.13, .15), (.09, .05)), .021)   # Fühler
        linie(m((.03, .17), (.035, .125), (.008, .11)), .022)  # Kiefer
    oval(.5, .245, .085, .085)   # Kopf
    oval(.5, .40, .058, .085)    # Brust
    oval(.5, .495, .04, .05)
    oval(.5, .56, .024, .03)     # Stielchen
    oval(.5, .715, .115, .155)   # Hinterleib
    grund.paste((26, 17, 12), (0, 0), ameise)
    glanz = Image.new("L", (S, S), 0)
    g = ImageDraw.Draw(glanz)
    for x, y, rx, ry in ((.46, .66, .035, .06), (.475, .215, .025, .025), (.48, .375, .016, .03)):
        g.ellipse([(x - rx) * S, (y - ry) * S, (x + rx) * S, (y + ry) * S], fill=120)
    grund.paste((190, 160, 130), (0, 0), glanz.filter(ImageFilter.GaussianBlur(S * .012)))

    maske = Image.new("L", (S, S), 0)
    ImageDraw.Draw(maske).rounded_rectangle([S * .02, S * .02, S * .98, S * .98], S * .2, fill=255)
    grund.putalpha(maske)
    return grund


def main():
    bild = kachel()
    ico = ZIEL / "Build/Windows/Application.ico"
    ico.parent.mkdir(parents=True, exist_ok=True)
    bild.resize((256, 256), Image.LANCZOS).save(ico, sizes=[(n, n) for n in (16, 24, 32, 48, 64, 128, 256)], bitmap_format="bmp")
    splash = Image.new("RGB", (600, 260), (18, 14, 10))
    klein = bild.resize((170, 170), Image.LANCZOS)
    splash.paste(klein, (40, 45), klein)
    d = ImageDraw.Draw(splash)
    schrift = "/usr/share/fonts/truetype/dejavu/DejaVuSans%s.ttf"
    d.text((240, 92), "AntsEverywhere", font=ImageFont.truetype(schrift % "-Bold", 34), fill=(238, 228, 208))
    d.text((242, 140), "Lasius niger", font=ImageFont.truetype(schrift % "", 18), fill=(170, 155, 130))
    ziel = ZIEL / "Content/Splash/Splash.bmp"
    ziel.parent.mkdir(parents=True, exist_ok=True)
    splash.save(ziel)
    if len(sys.argv) > 1:
        v = Image.new("RGB", (900, 280), (128, 128, 128))
        x = 10
        for n in (256, 64, 32, 16):
            k = bild.resize((n, n), Image.LANCZOS)
            v.paste(k, (x, 10), k)
            x += n + 12
        v.paste(splash.resize((450, 195)), (430, 40))
        v.save(sys.argv[1])


main()
