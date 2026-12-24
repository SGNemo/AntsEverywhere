"""Fußspitze, die hinter dem linken Erdklumpen allein hervorschaut, aus der Ameisenebene nehmen: retusche.py BILD x0 y0 x1 y1 (Kasten in Bildpunkten)"""
import sys
import cv2, numpy as np, OpenEXR
import entwickeln
T = sys.argv[1]; x0, y0, x1, y1 = map(int, sys.argv[2:6])
with OpenEXR.File(T + "_tier.exr") as d:
    k = d.channels(); V = (k["RGBA"].pixels if "RGBA" in k else np.stack([k[x].pixels for x in "RGBA"], -1)).astype(np.float32)
weg = np.zeros(V.shape[:2], np.float32); weg[y0:y1, x0:x1] = 1; weg = cv2.GaussianBlur(weg, (0, 0), .8)[..., None]
V = V * (1 - weg); al = np.clip(V[..., 3:], 0, 1)
L = np.maximum(V[..., :3] + (1 - al) * entwickeln.lesen(T + "_weit.exr"), 0)
cv2.imwrite(T + "_held.png", (np.concatenate([np.clip(V[..., 2::-1], 0, 1), al], -1) * 255 + .5).astype(np.uint8))
cv2.imwrite(T + ".jpg", entwickeln.bild(L, 1, .90, .35, .5)[..., ::-1], [cv2.IMWRITE_JPEG_QUALITY, 97])
