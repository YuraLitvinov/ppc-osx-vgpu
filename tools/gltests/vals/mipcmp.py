#!/usr/bin/env python3
"""mipcmp.py host.raw guest.png : per mip-level cell, count pixels that differ (layout must match mipgrid.c)."""
import sys
from PIL import Image
tex = [(128,128),(128,32),(100,60),(64,64),(96,24),(40,40)]
host = Image.frombytes("RGB", (640,480), open(sys.argv[1],"rb").read())
guest = Image.open(sys.argv[2]).convert("RGB")
print("guest screen", guest.size)
y = 4
bad_total = 0
for i,(tw,th) in enumerate(tex):
    x = 4; k = 0; line = []
    while True:
        lw = max(tw>>k,1); lh = max(th>>k,1)
        bad = 0; ex = None
        for yy in range(y,y+lh):
            for xx in range(x,x+lw):
                a = host.getpixel((xx,yy)); b = guest.getpixel((xx,yy))
                if a != b:
                    bad += 1
                    if ex is None: ex = (xx-x,yy-y,a,b)
        bad_total += bad
        line.append(f"L{k} {lw}x{lh}: " + ("ok" if not bad else f"{bad}/{lw*lh} bad e.g. {ex}"))
        x += lw+4; k += 1
        if (lw==1 and lh==1) or (tw&(tw-1)) or (th&(th-1)): break    # non-power-of-two: level 0 only
    print(f"tex {tw}x{th}:"); [print("   "+l) for l in line]
    y += th+4
print("total bad pixels", bad_total)
