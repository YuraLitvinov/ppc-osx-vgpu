#!/bin/bash
# Install Mandriva Free 2008.0 (i586 DVD) unattended into vm/x86-guest/mandriva/disk.qcow2,
# on qemu-system-x86_64 with our emulated Radeon 9700 PRO present.
#
#   tools/mandriva-install.sh [path-to-mandriva-linux-2008-dvd-lc-i586.iso]
#
# Answers come from tools/mandriva/auto_inst.cfg.pl (drakx auto-install: dev tools, Mesa 7.0.1
# with the r300 DRI driver, X, sshd, root/root and user/user, serial console).  The installer
# boots with the ISO's own kernel and initrd, takes the answers from a floppy image, and QEMU
# exits when the installer reboots.  About two minutes with KVM.  Needs qemu/build/x86 and the
# 9700 PRO x86 BIOS at vm/roms/ATI.9700PRO.128.Samsung.020801.rom (or X86_ROM=...).
set -eu
repo=$(cd "$(dirname "$0")/.." && pwd)
iso=${1:-${CDROM:-}}
rom=${X86_ROM:-$repo/vm/roms/ATI.9700PRO.128.Samsung.020801.rom}
work=${MDV_WORK:-$repo/vm/x86-guest/mandriva}
q=${QEMU_SRC:-$repo/qemu-11.1}
[ -f "$iso" ] || { echo "no ISO: pass the path as an argument or set CDROM=path (got: ${iso:-nothing})" >&2; exit 1; }
[ -x "$q/build/x86/qemu-system-x86_64" ] || { echo "build qemu/build/x86 first" >&2; exit 1; }
mkdir -p "$work"; cd "$work"
[ -f vmlinuz ] || isoinfo -R -i "$iso" -x /i586/isolinux/alt0/vmlinuz > vmlinuz
[ -f all.rdz ] || isoinfo -R -i "$iso" -x /i586/isolinux/alt0/all.rdz > all.rdz
cp "$repo/tools/mandriva/auto_inst.cfg.pl" auto_inst.cfg.pl
rm -f floppy.img disk.qcow2
mformat -C -f 1440 -i floppy.img ::
mcopy -i floppy.img auto_inst.cfg.pl ::auto_inst.cfg.pl
qemu-img create -q -f qcow2 disk.qcow2 10G
echo "installing (about two minutes)..."
"$q/build/x86/qemu-system-x86_64" -L "$q/pc-bios" -machine pc -accel kvm -m 1024 -smp 2 \
    -display none -nodefaults -device VGA \
    -device "ati-radeon-9700,romfile=$rom,vgamem_mb=128" \
    -drive file=disk.qcow2,format=qcow2,if=ide,index=0 \
    -drive file="$iso",media=cdrom,readonly=on,if=ide,index=2 \
    -drive file=floppy.img,format=raw,if=floppy,index=0 \
    -netdev user,id=n0 -device e1000,netdev=n0 -no-reboot \
    -kernel vmlinuz -initrd all.rdz \
    -append "kickstart=floppy automatic=method:cdrom console=ttyS0,115200 console=tty0" \
    -serial file:install-serial.log
echo "installed: $work/disk.qcow2 ($(qemu-img info disk.qcow2 | grep 'disk size'))"
