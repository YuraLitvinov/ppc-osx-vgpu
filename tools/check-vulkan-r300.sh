#!/bin/bash
# Check the Vulkan R300 backend on this (x86-64 Linux) host.
#
#   tools/check-vulkan-r300.sh [--live] [recording-dir]
#
# 1. build qemu-system-ppc and ppc-replay
# 2. replay the Pump Action balloon draw (draw 61883 of a PPCGPU_RECORD
#    recording, default record/pump-rec) twice, normally and with
#    REPLAY_SPLIT=1 (one draw per triangle, the reference): the pictures must
#    agree (mean abs diff < 1.0; 0.01 with the storage-image framebuffer,
#    about 20 with the old input-attachment one)
# 3. replay the same draw with PPCGPU_NO_FBIMAGE=1 and the recording's original
#    shaders: it must differ again (> 5), which proves the switch works
# 4. with --live: boot Mac OS X headless (Xvfb :99, --snapshot) and check the
#    log and the screen; needs a free disk image (no other VM running)
#
# Exit status 0: everything checked passed.
set -u
repo=$(cd "$(dirname "$0")/.." && pwd)
live=0
[ "${1:-}" = "--live" ] && { live=1; shift; }
rec=${1:-$repo/record/pump-rec}
tmp=$(mktemp -d)
fail=0
pass() { echo "PASS  $*"; }
bad()  { echo "FAIL  $*"; fail=1; }
# The live part refuses to start with a qemu-system-ppc already running, so one
# alive at exit is ours: stop it by name (killing the wrapper alone could leave it).
cleanup() {
    [ -n "${vm_pid:-}" ] && kill "$vm_pid" 2>/dev/null
    [ "$live" = 1 ] && [ -n "${vm_pid:-}" ] && pkill -x qemu-system-ppc 2>/dev/null
    [ -n "${xvfb_pid:-}" ] && kill "$xvfb_pid" 2>/dev/null
    rm -rf "$tmp"
}
trap cleanup EXIT

echo "== build"
if ninja -C "$repo/qemu/build" qemu-system-ppc >"$tmp/ninja.log" 2>&1; then pass "qemu-system-ppc builds"; else bad "ninja (see below)"; tail -20 "$tmp/ninja.log"; fi
if "$repo/tools/build-replay.sh" >"$tmp/replay-build.log" 2>&1 && [ -x "$repo/qemu/build/ppc-replay" ]; then pass "ppc-replay builds"; else bad "build-replay.sh"; tail -20 "$tmp/replay-build.log"; fi
replay=$repo/qemu/build/ppc-replay

echo "== replay of the balloon draw"
if [ ! -f "$rec/draws.bin" ]; then
    echo "SKIP  no recording at $rec (record with PPCGPU_RECORD=dir, see qemu/hw/display/ppc_mac_gpu_vulkan/src/record.rs)"
else
    python3 "$repo/tools/conv_glsl.py" "$rec" "$tmp/rec-new" >/dev/null
    "$replay" "$tmp/rec-new" 61883 61884 "$tmp/a.ppm" >/dev/null 2>"$tmp/a.log" || bad "replay (new shaders) failed: $(tail -2 "$tmp/a.log")"
    REPLAY_SPLIT=1 "$replay" "$tmp/rec-new" 61883 61884 "$tmp/b.ppm" >/dev/null 2>"$tmp/b.log" || bad "replay (split) failed: $(tail -2 "$tmp/b.log")"
    grep -q "storage images" "$tmp/a.log" && pass "backend reports storage-image framebuffer access" || bad "backend is not using storage images: $(grep framebuffer "$tmp/a.log")"
    d=$(python3 "$repo/tools/ppm_diff.py" "$tmp/a.ppm" "$tmp/b.ppm" 2>/dev/null)
    if [ -n "$d" ] && python3 -c "import sys; sys.exit(0 if float('$d') < 1.0 else 1)"; then pass "balloon: normal vs per-triangle reference differ by $d (< 1.0)"; else bad "balloon: normal vs per-triangle reference differ by ${d:-?} (need < 1.0)"; fi

    PPCGPU_NO_FBIMAGE=1 "$replay" "$rec" 61883 61884 "$tmp/c.ppm" >/dev/null 2>"$tmp/c.log" || bad "replay (PPCGPU_NO_FBIMAGE=1) failed: $(tail -2 "$tmp/c.log")"
    grep -q "input attachments" "$tmp/c.log" && pass "PPCGPU_NO_FBIMAGE=1 selects input attachments" || bad "PPCGPU_NO_FBIMAGE=1 did not select input attachments"
    d=$(python3 "$repo/tools/ppm_diff.py" "$tmp/c.ppm" "$tmp/b.ppm" 2>/dev/null)
    if [ -n "$d" ] && python3 -c "import sys; sys.exit(0 if float('$d') > 5.0 else 1)"; then pass "old path still shatters the balloon (diff $d > 5), so the switch works"; else bad "old path diff ${d:-?} (expected > 5)"; fi
fi

if [ $live = 1 ]; then
    echo "== live boot (headless)"
    if pgrep -x qemu-system-ppc >/dev/null; then
        bad "a qemu-system-ppc is already running (the disk image would be busy)"
    else
        pgrep -x Xvfb >/dev/null || { Xvfb :99 -screen 0 1280x1024x24 >"$tmp/xvfb.log" 2>&1 & xvfb_pid=$!; sleep 2; }
        (cd "$repo" && env -u WAYLAND_DISPLAY GDK_BACKEND=x11 DISPLAY=:99 ./ppcosx --snapshot --monitor --res 1024x768 >"$tmp/vm.log" 2>&1 </dev/null) &
        vm_pid=$!
        for _ in $(seq 1 100); do grep -q "frame=1500" "$tmp/vm.log" 2>/dev/null && break; sleep 3; done
        grep -q "frame=1500" "$tmp/vm.log" && pass "guest reached the desktop (frame 1500)" || bad "guest did not get to frame 1500 in 300 s"
        grep -q "framebuffer access: storage images" "$tmp/vm.log" && pass "log: storage-image framebuffer access" || bad "log lacks 'framebuffer access: storage images'"
        grep -q "shader stage" "$tmp/vm.log" && bad "log has shader errors: $(grep -m1 'shader stage' "$tmp/vm.log")" || pass "log: no shader errors"
        sleep 5
        python3 "$repo/tools/vmctl.py" cmd "screendump $tmp/s.ppm" >/dev/null 2>&1
        if python3 - "$tmp/s.ppm" <<'EOF'
import sys
from PIL import Image
im = Image.open(sys.argv[1]).convert("RGB")
cols = len(set(im.resize((64, 48)).getdata()))
sys.exit(0 if cols > 40 else 1)   # a real desktop has many colours; a black or blank screen does not
EOF
        then pass "screen shows a rendered desktop"; else bad "screen looks blank"; fi
    fi
fi

echo
[ $fail = 0 ] && echo "ALL CHECKS PASSED" || echo "SOME CHECKS FAILED"
exit $fail
