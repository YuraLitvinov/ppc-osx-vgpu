#!/usr/bin/env python3
"""Mean absolute pixel difference of two PPM images inside a crop.

    ppm_diff.py a.ppm b.ppm [x0 y0 x1 y1]     (default crop: the Pump Action balloon,
                                               draw 61883 of record/pump-rec)
Prints the number.  Needs numpy and Pillow.
"""
import sys

import numpy as np
from PIL import Image

a_path, b_path = sys.argv[1], sys.argv[2]
box = tuple(int(v) for v in sys.argv[3:7]) if len(sys.argv) >= 7 else (344, 212, 406, 276)
a = np.array(Image.open(a_path).convert("RGB").crop(box)).astype(float)
b = np.array(Image.open(b_path).convert("RGB").crop(box)).astype(float)
print("%.4f" % abs(a - b).mean())
