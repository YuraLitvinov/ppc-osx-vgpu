#!/usr/bin/env python3
"""statecmp.py host.raw guest.png : per-case max channel error and number of pixels differing by more than TOL."""
import re, sys
from PIL import Image
TOL = 2
src = open(__file__.replace("statecmp.py", "statetest.c")).read()
names = re.findall(r'^    \{"([^"]+)"', src, re.M)
host = Image.frombytes("RGB", (640, 480), open(sys.argv[1], "rb").read())
guest = Image.open(sys.argv[2]).convert("RGB")
bad_cases = 0
for i, n in enumerate(names):
    x0 = 4 + (i % 8) * 40; y0 = 4 + (i // 8) * 40
    mx = 0; bad = 0; ex = None
    for y in range(y0, y0 + 32):
        for x in range(x0, x0 + 32):
            a = host.getpixel((x, y)); b = guest.getpixel((x, y))
            e = max(abs(p - q) for p, q in zip(a, b))
            mx = max(mx, e)
            if e > TOL:
                bad += 1
                if ex is None: ex = (x - x0, y - y0, a, b)
    bad_cases += bad > 0
    print(f"{n:28s} max err {mx:3d}  pixels off >{TOL}: {bad:4d}/1024" + (f"   e.g. {ex}" if ex else ""))
print("cases with differences:", bad_cases, "of", len(names))
