#!/usr/bin/env python3
"""Boot a Linux guest on qemu-system-x86_64 with our emulated Radeon 9700 PRO
and run commands in its initramfs shell over the serial port.

    tools/make-x86-guest-initrd.sh                 once
    tools/x86-radeon-guest.py [command ...]        default: modprobe radeon

Needs qemu/build/x86 (cd qemu/build/x86 && ../../configure --target-list=x86_64-softmmu
... && ninja qemu-system-x86_64) and the x86 video BIOS of a Radeon 9700 PRO
(PCI 1002:4E44) at vm/roms/ATI.9700PRO.128.Samsung.020801.rom, or X86_ROM=path.
The guest is the host's own kernel (vm/x86-guest/kver) with radeon.ko; the
output is the guest's kernel log, which shows whether the driver found the card,
the BIOS, the GART and passed its ring and IB tests.
"""
import os
import socket
import subprocess
import sys
import time

repo = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
work = os.path.join(repo, "vm", "x86-guest")
rom = os.environ.get("X86_ROM", os.path.join(repo, "vm", "roms", "ATI.9700PRO.128.Samsung.020801.rom"))
qemu_bin = os.path.join(repo, "qemu", "build", "x86", "qemu-system-x86_64")
kver = open(os.path.join(work, "kver")).read().strip()
os.chdir(work)                      # short relative socket path (AF_UNIX limit)
sock = "ser.sock"
if os.path.exists(sock):
    os.unlink(sock)
accel = "kvm" if os.access("/dev/kvm", os.R_OK | os.W_OK) else "tcg"
cmd = [qemu_bin, "-L", os.path.join(repo, "qemu", "pc-bios"), "-machine", "q35", "-accel", accel,
       "-m", "1024", "-display", "none", "-nodefaults", "-device", "VGA",
       "-device", "ati-radeon-9700,romfile=%s,vgamem_mb=128" % rom,
       "-serial", "unix:%s,server,nowait" % sock, "-monitor", "none",
       "-kernel", "/boot/vmlinuz-" + kver, "-initrd", os.path.join(work, "initrd.img"),
       "-append", "console=ttyS0 root=/dev/null rd.break=pre-mount rd.shell loglevel=7"]
qemu = subprocess.Popen(cmd, stdout=open("qemu.out", "w"), stderr=subprocess.STDOUT)
try:
    for _ in range(50):
        if os.path.exists(sock):
            break
        time.sleep(0.2)
    c = socket.socket(socket.AF_UNIX)
    c.connect(sock)
    c.settimeout(2)

    def read(t):
        end, got = time.time() + t, b""
        while time.time() < end:
            try:
                d = c.recv(65536)
                if not d:
                    break
                got += d
            except socket.timeout:
                if got.rstrip().endswith(b"#"):
                    break
        return got

    out = read(60)
    while b"/#" not in out[-200:]:
        more = read(10)
        if not more:
            break
        out += more
    for k in sys.argv[1:] or ["modprobe radeon; echo MODPROBE_DONE"]:
        c.sendall((k + "\n").encode())
        print(">>> " + k)
        print(read(40).decode(errors="replace"), flush=True)
finally:
    qemu.kill()
