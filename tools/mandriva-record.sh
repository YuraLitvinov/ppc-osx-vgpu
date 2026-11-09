#!/bin/bash
# Record a few seconds of a guest program's draws for tools/ppc-replay (the host GPU, no VM needed).
#   tools/mandriva-record.sh [out-dir] [seconds] [command]     default: record/x86-glxgears 6 glxgears
# Boots the guest headless with the Vulkan renderer (RENDERER=vulkan) and recording armed, runs the command
# as user "user" on the Radeon's X display with recording on, stops it.  Replay afterwards with
#   qemu/build/ppc-replay <out-dir> 0 100000 out.ppm
set -eu
repo=$(cd "$(dirname "$0")/.." && pwd)
out=$(realpath -m "${1:-$repo/record/x86-glxgears}")
secs=${2:-6}
cmd=${3:-glxgears}
g=$repo/tools/mandriva-guest.sh
$g stop >/dev/null 2>&1 || true
sleep 3
rm -rf "$out"; mkdir -p "$out"
PPCGPU_RECORD=$out RENDERER=vulkan $g start | tail -1
sleep 45                       # the desktop comes up by itself
touch "$out/ON"
$g ssh "(su - user -c 'DISPLAY=:0 $cmd' >/tmp/rec-cmd.out 2>&1 &); sleep $secs; pkill -x ${cmd%% *}" || true
rm -f "$out/ON"
sleep 2
$g stop
ls -la "$out" | tail -3
