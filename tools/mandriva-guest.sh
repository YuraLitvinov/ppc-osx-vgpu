#!/bin/bash
# Run the installed Mandriva 2008 guest (tools/mandriva-install.sh) on qemu-system-x86_64 with
# our emulated Radeon 9700 PRO, and talk to it.
#
#   tools/mandriva-guest.sh start       boot in the background (serial log, monitor, ssh on :2222)
#   tools/mandriva-guest.sh ssh [cmd]   root shell or one command (root/root, over the forwarded port)
#   tools/mandriva-guest.sh shot f.png [vga|gpu]   screenshot of the std VGA (default) or of the Radeon's screen
#   tools/mandriva-guest.sh gui         boot with a window on your screen; the guest's serial console is
#                                       this terminal (log in as root / root; Ctrl-C ends the VM)
#   tools/mandriva-guest.sh stop
#
# The card sits behind a PCI bridge on purpose: the 2.6.22 guest kernel marks every VGA-class device
# on the root bus "ROM shadowed at 0xC0000" and then reads the std VGA's SeaVGABIOS instead of the
# card's own ROM through sysfs, so X gets garbage PLL parameters.  Behind a bridge (VGA routing off)
# it reads the card's ROM.  The card is at PCI bus 1 slot 1 (xorg.conf BusID "PCI:1:1:0").
set -u
repo=$(cd "$(dirname "$0")/.." && pwd)
q=$repo/qemu
rom=${X86_ROM:-$repo/vm/roms/ATI.9700PRO.128.Samsung.020801.noinit.rom}
[ -f "$rom" ] || "$repo/tools/make-noinit-rom.py" > /dev/null
work=$repo/vm/x86-guest/mandriva
cmd=${1:-}
ssh_guest() {
    local ap=$work/askpass.sh
    printf '#!/bin/sh\necho root\n' > "$ap"; chmod +x "$ap"
    SSH_ASKPASS=$ap SSH_ASKPASS_REQUIRE=force DISPLAY=:0 exec ssh -p 2222 -o StrictHostKeyChecking=no \
        -o UserKnownHostsFile=/dev/null -o LogLevel=ERROR -o HostKeyAlgorithms=+ssh-rsa \
        -o KexAlgorithms=+diffie-hellman-group14-sha1,diffie-hellman-group1-sha1 \
        -o PubkeyAcceptedAlgorithms=+ssh-rsa -o Ciphers=+aes128-cbc,aes256-cbc,3des-cbc -o MACs=+hmac-sha1 \
        -o PreferredAuthentications=password,keyboard-interactive -o ConnectTimeout=20 root@127.0.0.1 "$@"
}
case $cmd in
start)
    cd "$work" || exit 1
    rm -f mon.sock boot-serial.log
    setsid nohup "$q/build/x86/qemu-system-x86_64" -L "$q/pc-bios" -machine pc -accel kvm -m 1024 -smp 2 \
        -display none -nodefaults -pidfile qemu.pid -device VGA,id=vga \
        -device pci-bridge,id=br1,chassis_nr=1 \
        -device "ati-radeon-9700,id=gpu,bus=br1,addr=1,romfile=$rom,vgamem_mb=128" \
        -drive file=disk.qcow2,format=qcow2,if=ide,index=0 \
        -netdev user,id=n0,hostfwd=tcp:127.0.0.1:2222-:22 -device e1000,netdev=n0 \
        -serial file:boot-serial.log -monitor unix:mon.sock,server,nowait > qemu-boot.out 2>&1 < /dev/null &
    for _ in $(seq 1 60); do grep -q "login:" boot-serial.log 2>/dev/null && { echo "up (login prompt on the serial log)"; exit 0; }; sleep 3; done
    echo "no login prompt after 3 minutes" >&2; exit 1 ;;
gui)
    cd "$work" || exit 1
    echo "Mandriva 2008 on the x86 build with the emulated Radeon 9700 PRO."
    echo "Window tabs: the std VGA text console, and the Radeon's own screen."
    echo "This terminal is the serial console: log in as root / root.  Ctrl-C ends the VM."
    exec "$q/build/x86/qemu-system-x86_64" -L "$q/pc-bios" -machine pc -accel kvm -m 1024 -smp 2 \
        -display gtk -nodefaults -device VGA,id=vga \
        -device pci-bridge,id=br1,chassis_nr=1 \
        -device "ati-radeon-9700,id=gpu,bus=br1,addr=1,romfile=$rom,vgamem_mb=128" \
        -drive file=disk.qcow2,format=qcow2,if=ide,index=0 \
        -netdev user,id=n0,hostfwd=tcp:127.0.0.1:2222-:22 -device e1000,netdev=n0 \
        -serial stdio -monitor none ;;
ssh)  shift; ssh_guest "$@" ;;
shot)
    cd "$work" || exit 1
    out=$(realpath -m "${2:-shot.png}")
    dev=${3:-vga}
    python3 - "$out" "$dev" <<'PY'
import socket, sys, time
from PIL import Image
c = socket.socket(socket.AF_UNIX); c.connect('mon.sock'); c.settimeout(3)
try: c.recv(4096)
except Exception: pass
c.sendall(('screendump %s.ppm %s\n' % (sys.argv[1], sys.argv[2])).encode()); time.sleep(1.5)
Image.open(sys.argv[1] + '.ppm').save(sys.argv[1])
PY
    ;;
stop) [ -f "$work/qemu.pid" ] && kill "$(cat "$work/qemu.pid")" && echo stopped ;;
*) sed -n 2,12p "$0"; exit 2 ;;
esac
