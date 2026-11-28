#!/usr/bin/env python3
"""Draws the 8-frame missile silhouette strip used by the filter icons of the engine window 'Create new Air Wing' (sprite GFX_mk_missile_filter_strip).
Frame N (1-based) = missile family N: 1 guided, 2 hypersonic, 3 ballistic, 4 nuclear ballistic, 5 nuclear cruise, 6 SAM, 7 other, 8 spare. Each frame is 57x21 (the size of the game's plane strip frames).
Usage: make_filter_strip.py <out.tga>   (needs ImageMagick `magick`; 32-bit uncompressed TGA, the game rejects colour-mapped TGA)"""
import subprocess, sys
S = 4; W, H, N = 57, 21, 8
FILL, EDGE, NUKE = "#d9d6c9", "#2b2b2b", "#e8c21a"
def P(pts, ox):  # polygon in frame coordinates -> draw command
    return "polygon " + " ".join(f"{(ox + x) * S:.1f},{y * S:.1f}" for x, y in pts)
def mirror(pts): return [(x, 21 - y) for x, y in pts]
def body(x0, x1, y0, y1, nose): return [(x0, y0), (x1, y0), (nose, (y0 + y1) / 2), (x1, y1), (x0, y1)]
def shapes(f):
    if f in (1, 5, 7, 8):   # cruise: slim body, swept wings, tail fins
        parts = [body(8, 46, 8.5, 12.5, 53), [(23, 8.5), (32, 8.5), (27, 2.5), (23, 2.5)], mirror([(23, 8.5), (32, 8.5), (27, 2.5), (23, 2.5)]), [(8, 8.5), (14, 8.5), (8, 4)], mirror([(8, 8.5), (14, 8.5), (8, 4)])]
    elif f == 2:            # hypersonic: needle with delta wings
        parts = [body(5, 44, 9, 12, 55), [(14, 9), (36, 9), (14, 1.5)], mirror([(14, 9), (36, 9), (14, 1.5)])]
    elif f in (3, 4):       # ballistic: thick body, ogive nose, tail fins
        parts = [body(10, 40, 6, 15, 52), [(10, 6), (21, 6), (10, 0.5)], mirror([(10, 6), (21, 6), (10, 0.5)])]
    else:                   # SAM: short body, four fins
        parts = [body(10, 44, 8, 13, 51), [(10, 8), (18, 8), (10, 2)], mirror([(10, 8), (18, 8), (10, 2)]), [(31, 8), (35, 8), (33, 5)], mirror([(31, 8), (35, 8), (33, 5)])]
    return parts
cmds = []
for f in range(1, N + 1):
    ox = (f - 1) * W
    cmds.append(f"-fill '{FILL}' -stroke '{EDGE}' -strokewidth 3")
    for p in shapes(f): cmds.append(f"-draw \"{P(p, ox)}\"")
    if f in (4, 5): cmds.append(f"-fill '{NUKE}' -stroke '{EDGE}' -strokewidth 2 -draw \"circle {(ox + (30 if f == 4 else 38)) * S},{10.5 * S} {(ox + (30 if f == 4 else 38)) * S + 9},{10.5 * S}\"")
    if f == 7: cmds.append(f"-fill none -stroke '#7f9fbf' -strokewidth 2 -draw \"rectangle {(ox + 2) * S},{2 * S} {(ox + 55) * S},{19 * S}\"")
out = sys.argv[1]
cmd = f"magick -size {W * N * S}x{H * S} xc:none {' '.join(cmds)} -filter Lanczos -resize {W * N}x{H} -alpha on -type TrueColorAlpha -depth 8 -compress None {out}"
subprocess.check_call(cmd, shell=True)
