#!/usr/bin/env python3
"""Install Alpine Linux unattended into vm/x86-guest/alpine/disk.qcow2 on qemu-system-x86_64 with our emulated
Radeon 9700 PRO as the display adapter.

    tools/alpine-install.py [alpine-standard-x86_64.iso]

Boots the live ISO's kernel with the console on the serial port, logs in as root, runs setup-alpine with an
answer file (root password: root, sshd on, installs to /dev/sda) and powers off.  Run the result with
tools/alpine-guest.sh.  Needs network (packages come from dl-cdn.alpinelinux.org).
"""
import os
import re
import socket
import subprocess
import sys
import time

repo = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
work = os.environ.get("ALP_WORK", os.path.join(repo, "vm", "x86-guest", "alpine"))
iso = sys.argv[1] if len(sys.argv) > 1 else os.environ.get("CDROM", "")
if not os.path.isfile(iso):
    sys.exit("no ISO: pass the path as an argument or set CDROM=path")
q = os.path.join(repo, "qemu")
rom = subprocess.check_output([os.path.join(repo, "tools", "make-vgabios-rom.py")]).decode().strip()
os.makedirs(work, exist_ok=True)
os.chdir(work)
for f, src in (("vmlinuz", "/boot/vmlinuz-lts"), ("initramfs", "/boot/initramfs-lts")):
    open(f, "wb").write(subprocess.check_output(["isoinfo", "-R", "-i", iso, "-x", src]))
if os.path.exists("disk.qcow2"):
    os.unlink("disk.qcow2")
subprocess.check_call(["qemu-img", "create", "-q", "-f", "qcow2", "disk.qcow2", "8G"])
if os.path.exists("ser.sock"):
    os.unlink("ser.sock")
cmd = [os.path.join(q, "build", "x86", "qemu-system-x86_64"), "-L", os.path.join(q, "pc-bios"), "-machine", "pc",
       "-accel", "kvm", "-m", "2048", "-smp", "2", "-display", "none", "-nodefaults",
       "-device", "pci-bridge,id=br1,chassis_nr=1",
       "-device", "ati-radeon-9700,id=gpu,bus=br1,addr=1,romfile=%s,vgamem_mb=128,legacy-vga=on" % rom,
       "-drive", "file=disk.qcow2,format=qcow2,if=ide,index=0",
       "-drive", "file=%s,media=cdrom,readonly=on,if=ide,index=2" % iso,
       "-netdev", "user,id=n0", "-device", "e1000,netdev=n0", "-no-reboot",
       "-kernel", "vmlinuz", "-initrd", "initramfs",
       "-append", "console=tty0 console=ttyS0,115200 modules=loop,squashfs,sd-mod,sr_mod,isofs alpine_dev=sr0:iso9660",
       "-serial", "unix:ser.sock,server,nowait", "-monitor", "unix:mon.sock,server,nowait"]
qemu = subprocess.Popen(cmd, stdout=open("install-qemu.out", "w"), stderr=subprocess.STDOUT)
log = open("install-serial.log", "w")
try:
    for _ in range(100):
        if os.path.exists("ser.sock"):
            break
        time.sleep(0.2)
    c = socket.socket(socket.AF_UNIX)
    c.connect("ser.sock")
    c.settimeout(1)
    buf = ""

    def expect(pat, timeout):
        global buf
        end = time.time() + timeout
        while time.time() < end:
            if re.search(pat, buf):
                m = re.search(pat, buf)
                buf = buf[m.end():]
                return True
            try:
                d = c.recv(65536).decode(errors="replace")
                log.write(d)
                log.flush()
                buf += d
            except socket.timeout:
                pass
        raise SystemExit("timeout waiting for %r; last output:\n%s" % (pat, buf[-600:]))

    def send(s):
        c.sendall((s + "\n").encode())
        time.sleep(0.2)

    mon = socket.socket(socket.AF_UNIX)
    for _ in range(50):
        try:
            mon.connect("mon.sock")
            break
        except OSError:
            time.sleep(0.2)
    mon.settimeout(1)
    SHIFT = {c: k for c, k in zip('~!@#$%^&*()_+{}|:"<>?', '`1234567890-=[]\\;\',./')}
    PLAIN = {' ': 'spc', '-': 'minus', '=': 'equal', '[': 'bracket_left', ']': 'bracket_right', '\\': 'backslash',
             ';': 'semicolon', "'": 'apostrophe', ',': 'comma', '.': 'dot', '/': 'slash', '`': 'grave_accent'}
    NAMES = {'`': 'grave_accent', '-': 'minus', '=': 'equal', '[': 'bracket_left', ']': 'bracket_right',
             '\\': 'backslash', ';': 'semicolon', "'": 'apostrophe', ',': 'comma', '.': 'dot', '/': 'slash'}

    def mon_type(text):
        for ch in text:
            if ch == "\n":
                key = "ret"
            elif ch in SHIFT:
                base = SHIFT[ch]
                key = "shift-" + NAMES.get(base, base)
            elif ch.isupper():
                key = "shift-" + ch.lower()
            else:
                key = PLAIN.get(ch, ch)
            mon.sendall(("sendkey %s\n" % key).encode())
            time.sleep(0.08)

    try:
        expect(r"login: ", 150)
    except SystemExit:
        # no getty on the serial line: start one from the keyboard console
        mon_type("root\n")
        time.sleep(3)
        mon_type("echo 'ttyS0::respawn:/sbin/getty -L 115200 ttyS0 vt100' >> /etc/inittab; kill -HUP 1\n")
        expect(r"login: ", 60)
    send("root")
    expect(r"# ", 30)
    answers = r'''KEYMAPOPTS="us us"
HOSTNAMEOPTS="-n r300"
INTERFACESOPTS="auto lo
iface lo inet loopback

auto eth0
iface eth0 inet dhcp
"
DNSOPTS="-n 10.0.2.3"
TIMEZONEOPTS="-z UTC"
PROXYOPTS="none"
APKREPOSOPTS="-1 -c"
USEROPTS="none"
SSHDOPTS="-c openssh"
NTPOPTS="-c none"
DISKOPTS="-m sys /dev/sda"
LBUOPTS="none"
APKCACHEOPTS="none"
'''
    send("cat > /tmp/answers <<'EOF'")
    for line in answers.splitlines():
        send(line)
    send("EOF")
    send("echo root:root | chpasswd")
    expect(r"# ", 30)
    send("ERASE_DISKS=/dev/sda setup-alpine -f /tmp/answers; echo SETUP_EXIT=$?")
    expect(r"SETUP_EXIT=(\d+)", 900)
    send("poweroff")
    qemu.wait(timeout=120)
    print("installed: %s/disk.qcow2" % work)
finally:
    if qemu.poll() is None:
        qemu.kill()
