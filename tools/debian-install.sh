#!/bin/bash
# Install Debian 12 unattended into vm/x86-guest/debian/disk.qcow2, on qemu-system-x86_64 with our
# emulated Radeon 9700 PRO present.  Needs network (the netinst ISO fetches packages from deb.debian.org).
#
#   tools/debian-install.sh [path-to-debian-12-amd64-netinst.iso]
#   tools/debian-install.sh manual [iso]     the ordinary installer in a window on the Radeon, onto a
#                                            separate disk (vm/x86-guest/debian-manual); run the result with
#                                            DEB_WORK=$PWD/vm/x86-guest/debian-manual tools/debian-guest.sh gui
#
# Answers: tools/debian/preseed.cfg, appended to the installer's initrd.  Progress is in install-serial.log
# next to the disk; QEMU exits when the installer reboots.
set -eu
manual=0; [ "${1:-}" = manual ] && { manual=1; shift; }
repo=$(cd "$(dirname "$0")/.." && pwd)
iso=${1:-${CDROM:-}}
suffix=""; if [ $manual = 1 ]; then suffix=-manual; fi
work=${DEB_WORK:-$repo/vm/x86-guest/debian$suffix}
q=${QEMU_SRC:-$repo/qemu-11.1}
[ -f "$iso" ] || { echo "no ISO: pass the path as an argument or set CDROM=path (got: ${iso:-nothing})" >&2; exit 1; }
[ -x "$q/build/x86/qemu-system-x86_64" ] || { echo "build qemu/build/x86 first" >&2; exit 1; }
rom=${X86_ROM:-$("$repo/tools/make-vgabios-rom.py")}
mkdir -p "$work"; cd "$work"
if [ $manual = 1 ]; then
    rm -f disk.qcow2; qemu-img create -q -f qcow2 disk.qcow2 16G
    echo "manual install: the installer opens in a window (the Radeon is the only display); disk $work/disk.qcow2"
    exec "$q/build/x86/qemu-system-x86_64" -L "$q/pc-bios" -machine pc -accel kvm -m 2048 -smp 2 \
        -display gtk -nodefaults \
        -device pci-bridge,id=br1,chassis_nr=1 \
        -device "ati-radeon-9700,id=gpu,bus=br1,addr=1,romfile=$rom,vgamem_mb=128,legacy-vga=on" \
        -drive file=disk.qcow2,format=qcow2,if=ide,index=0 \
        -drive file="$iso",media=cdrom,readonly=on,if=ide,index=2 -boot d \
        -netdev user,id=n0 -device e1000,netdev=n0 \
        -device piix3-usb-uhci -device usb-tablet -serial stdio -monitor none
fi
isoinfo -R -i "$iso" -x /install.amd/vmlinuz > vmlinuz
isoinfo -R -i "$iso" -x /install.amd/initrd.gz > initrd.orig.gz
cp "$repo/tools/debian/preseed.cfg" preseed.cfg
echo preseed.cfg | cpio -o -H newc 2>/dev/null | gzip > preseed.cpio.gz
cat initrd.orig.gz preseed.cpio.gz > initrd.gz
rm -f disk.qcow2
qemu-img create -q -f qcow2 disk.qcow2 16G
echo "installing (network install, about 10-20 minutes); log: $work/install-serial.log"
"$q/build/x86/qemu-system-x86_64" -L "$q/pc-bios" -machine pc -accel kvm -m 2048 -smp 2 \
    -display none -nodefaults \
    -device pci-bridge,id=br1,chassis_nr=1 \
    -device "ati-radeon-9700,id=gpu,bus=br1,addr=1,romfile=$rom,vgamem_mb=128,legacy-vga=on" \
    -drive file=disk.qcow2,format=qcow2,if=ide,index=0 \
    -drive file="$iso",media=cdrom,readonly=on,if=ide,index=2 \
    -netdev user,id=n0 -device e1000,netdev=n0 -no-reboot \
    -kernel vmlinuz -initrd initrd.gz \
    -append "auto=true priority=critical console=ttyS0,115200n8 --- quiet" \
    -serial file:install-serial.log
echo "installed: $work/disk.qcow2 ($(qemu-img info disk.qcow2 | grep 'disk size'))"
