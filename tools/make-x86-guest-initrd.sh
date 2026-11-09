#!/bin/sh
# Build a minimal initramfs (a shell, lspci, the radeon driver and its firmware)
# from this host's kernel, for tools/x86-radeon-guest.py.  No root needed.
#
#   tools/make-x86-guest-initrd.sh [kernel-version]
#
# The kernel version defaults to the newest one that has both /boot/vmlinuz-<v>
# and /lib/modules/<v>.  Output: vm/x86-guest/initrd.img (vm/ is git-ignored).
set -eu
repo=$(cd "$(dirname "$0")/.." && pwd)
kver=${1:-}
if [ -z "$kver" ]; then
    for f in $(ls -v -r /boot/vmlinuz-* 2>/dev/null); do
        v=${f#/boot/vmlinuz-}
        [ -d "/lib/modules/$v" ] && { kver=$v; break; }
    done
fi
[ -n "$kver" ] || { echo "no kernel with /boot/vmlinuz-<v> and /lib/modules/<v> found" >&2; exit 1; }
mkdir -p "$repo/vm/x86-guest"
echo "kernel $kver"
dracut --force --no-hostonly --no-hostonly-cmdline --kver "$kver" --kmoddir "/lib/modules/$kver" \
    --modules "base" --add-drivers "radeon" --install "lspci dmesg modprobe" --no-early-microcode \
    --omit "plymouth systemd systemd-initrd rootfs-block dm lvm crypt nfs network" \
    "$repo/vm/x86-guest/initrd.img"
echo "$kver" > "$repo/vm/x86-guest/kver"
echo "built $repo/vm/x86-guest/initrd.img"
