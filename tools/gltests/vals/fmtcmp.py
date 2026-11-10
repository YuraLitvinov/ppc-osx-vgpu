#!/usr/bin/env python3
"""fmtcmp.py host.raw guest.png : per internal format and cell, max channel error and mean error."""
import re, sys
from PIL import Image
src = open(__file__.replace("fmtcmp.py", "fmtgrid.c")).read()
names = re.findall(r'\{"([A-Z0-9_]+)", GL_', src)
host = Image.frombytes("RGB", (640, 800), open(sys.argv[1], "rb").read())
guest = Image.open(sys.argv[2]).convert("RGB")
cells = [("16x16", 4, 16), ("64x64 L0", 30, 64), ("32x32 L1", 100, 32)]
for i, n in enumerate(names):
    y0 = 4 + i * 68
    out = []
    for cn, x0, s in cells:
        mx = 0; tot = 0; bad0 = 0
        for y in range(y0, y0 + s):
            for x in range(x0, x0 + s):
                a = host.getpixel((x, y)); b = guest.getpixel((x, y))
                e = max(abs(p - q) for p, q in zip(a, b)); mx = max(mx, e); tot += e; bad0 += e > 0
        out.append(f"{cn}: max {mx:3d} diff px {bad0:4d}/{s*s}")
    print(f"{n:16s} " + " | ".join(out))
