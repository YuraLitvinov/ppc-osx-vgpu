#!/usr/bin/env python3
"""bigcmp.py cells.txt host.raw guest.png : per cell of bigmips, pixels that differ."""
import sys
from PIL import Image
tex = [(256,256),(512,512),(1024,256),(512,32),(1024,16),(256,1024),(1024,1024),(64,512)]
host = Image.frombytes("RGB", (1024, 768), open(sys.argv[2], "rb").read())
guest = Image.open(sys.argv[3]).convert("RGB")
last = None; tot = 0
for line in open(sys.argv[1]):
    if not line.startswith("cell"): continue
    _, t, l, x, y, w, h = line.split(); t, l, x, y, w, h = map(int, (t, l, x, y, w, h))
    bad = 0; ex = None
    for yy in range(y, y + h):
        for xx in range(x, x + w):
            a = host.getpixel((xx, yy)); b = guest.getpixel((xx, yy))
            if a != b:
                bad += 1
                if ex is None: ex = (xx - x, yy - y, a, b)
    tot += bad
    if t != last: print(f"tex {tex[t][0]}x{tex[t][1]}:"); last = t
    print(f"   L{l} {w}x{h}: " + ("ok" if not bad else f"{bad}/{w*h} bad e.g. {ex}"))
print("total bad pixels", tot)
