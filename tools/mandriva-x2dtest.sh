#!/bin/bash
# Run the 2D test on the Radeon with XAA on and off and print the pixel difference.
#   tools/mandriva-x2dtest.sh out-dir     (guest must be up: tools/mandriva-guest.sh start)
set -eu
repo=$(cd "$(dirname "$0")/.." && pwd)
g=$repo/tools/mandriva-guest.sh
out=${1:?out dir}
mkdir -p "$out"
$g ssh 'cat > /tmp/x2dtest.c && gcc -std=gnu99 -O1 -o /usr/local/bin/x2dtest /tmp/x2dtest.c -lX11' < "$repo/tools/mandriva-x2dtest.c"
for mode in noaccel accel; do
    $g ssh 'pkill xdraw; pkill x2dtest' >/dev/null 2>&1 || true
    if [ $mode = noaccel ]; then
        $g ssh 'grep -q NoAccel /etc/X11/xorg.conf || sed -i "/Driver *\"radeon\"/a\    Option \"NoAccel\" \"true\"" /etc/X11/xorg.conf'
    else
        $g ssh 'sed -i "/Option \"NoAccel\"/d" /etc/X11/xorg.conf'
    fi
    $g startx >/dev/null
    $g ssh '(DISPLAY=:0 /usr/local/bin/x2dtest >/tmp/x2d.out 2>&1 &); sleep 8; cat /tmp/x2d.out' | tail -1
    $g shot "$out/$mode.png" gpu
done
python3 - "$out" <<'PY'
import sys
import numpy as np
from PIL import Image
a = np.array(Image.open(sys.argv[1] + "/noaccel.png").convert("RGB")).astype(int)
b = np.array(Image.open(sys.argv[1] + "/accel.png").convert("RGB")).astype(int)
d = (abs(a - b).sum(axis=2) > 0)
print("differing pixels: %d of %d" % (d.sum(), d.size))
if d.any():
    ys, xs = np.nonzero(d)
    print("bounding box x %d..%d y %d..%d" % (xs.min(), xs.max(), ys.min(), ys.max()))
    Image.fromarray((d * 255).astype("uint8")).save(sys.argv[1] + "/diff.png")
PY
