#!/bin/bash
# Run the installed Mandriva 2008 guest (tools/mandriva-install.sh) on qemu-system-x86_64 with
# our emulated Radeon 9700 PRO, and talk to it.
#
#   tools/mandriva-guest.sh start       boot in the background (serial log, monitor, ssh on :2222)
#   tools/mandriva-guest.sh ssh [cmd]   root shell or one command (root/root, over the forwarded port)
#   tools/mandriva-guest.sh shot f.png [vga|gpu]   screenshot of the std VGA (default) or of the Radeon's screen
#   tools/mandriva-guest.sh gui         boot with a window on your screen; the guest's serial console is
#                                       this terminal (log in as root / root; Ctrl-C ends the VM)
#   tools/mandriva-guest.sh startx      (re)start X on the card, in the running guest
#   tools/mandriva-guest.sh demo        startx, then a window with coloured rectangles and text (stays
#                                       in the foreground: Ctrl-C ends it).  "gui" runs this for you.
#   tools/mandriva-guest.sh setup-boot-x  once, in a running guest: make the guest start X on the Radeon and
#                                       the demo window by itself at every boot (rc.local), so the Radeon's
#                                       screen shows an image without any help from the host
#   tools/mandriva-guest.sh stop
#
# RENDERER=vulkan picks the card's 3D renderer (default: software); PPCGPU_RECORD=dir records draws
# for tools/ppc-replay.  WITH_VGA=1 adds the std VGA device (default: the Radeon is the only display).
# QEMU_EXTRA="..." adds QEMU options to "start" (e.g. -trace ppc_mac_gpu_mmio_write -D file).
# BYTE_SWAP=on|off|auto (default auto = by machine: off on x86) sets the model's guest byte order switch.
# The card sits behind a PCI bridge on purpose: the 2.6.22 guest kernel marks every VGA-class device
# on the root bus "ROM shadowed at 0xC0000" and then reads the std VGA's SeaVGABIOS instead of the
# card's own ROM through sysfs, so X gets garbage PLL parameters.  Behind a bridge (VGA routing off)
# it reads the card's ROM.  The card is at PCI bus 1 slot 1 (xorg.conf BusID "PCI:1:1:0").
set -u
repo=$(cd "$(dirname "$0")/.." && pwd)
self=$repo/tools/$(basename "$0")   # absolute: gui and demo call this script again after cd
q=$repo/qemu
# Pointer: a USB tablet (absolute, so the host pointer is the guest pointer).  INPUT_MOUSE=a4tech (or a
# /dev/input/eventN path) also feeds that physical host mouse to the guest through QEMU's input-linux; the
# host loses it (EVIOCGRAB) until the VM ends, and the node must be readable and writable by you.
usb_dev=(-device piix3-usb-uhci -device usb-tablet)
if [ -n "${INPUT_MOUSE:-}" ]; then
    [ "$INPUT_MOUSE" = a4tech ] && INPUT_MOUSE=$(ls /dev/input/by-id/*COMPANY_USB_Device*event-mouse 2>/dev/null | head -1)
    node=$(readlink -f "$INPUT_MOUSE" 2>/dev/null)
    [ -c "$node" ] || { echo "INPUT_MOUSE: no such input device ($INPUT_MOUSE)" >&2; exit 1; }
    [ -r "$node" ] && [ -w "$node" ] || { echo "no access to $node; run:  sudo chmod 666 $node" >&2; exit 1; }
    echo "Host mouse $node goes to the guest; the host loses it until the VM ends." >&2
    usb_dev+=(-object "input-linux,id=hostmouse,evdev=$node")
fi
# CDROM=path-to.iso attaches an ISO as the guest's CD drive (/dev/hdc; mount -t iso9660 -o ro /dev/hdc /mnt/cdrom).
# CDROM=dvd means the Mandriva 2008 DVD in ~/Downloads.
if [ -n "${CDROM:-}" ]; then
    [ "$CDROM" = dvd ] && CDROM=$HOME/Downloads/mandriva-linux-2008-dvd-lc-i586.iso
    [ -f "$CDROM" ] || { echo "CDROM: no such file ($CDROM)" >&2; exit 1; }
    usb_dev+=(-drive "file=$CDROM,media=cdrom,readonly=on,if=ide,index=2")
fi
# The card's video BIOS: SeaVGABIOS with the card's legacy VGA (boot text, virtual terminals) by
# default; VBIOS=real uses the real 9700 PRO BIOS with its init skipped and no legacy VGA.
if [ "${VBIOS:-vga}" = real ]; then
    rom=${X86_ROM:-$repo/vm/roms/ATI.9700PRO.128.Samsung.020801.noinit.rom}
    [ -f "$rom" ] || "$repo/tools/make-noinit-rom.py" > /dev/null
    legacy=off
else
    rom=${X86_ROM:-$("$repo/tools/make-vgabios-rom.py")}
    legacy=on
fi
work=${MDV_WORK:-$repo/vm/x86-guest/mandriva}
cmd=${1:-}
ssh_guest() {
    local ap=$work/askpass.sh
    printf '#!/bin/sh\necho root\n' > "$ap"; chmod +x "$ap"
    SSH_ASKPASS=$ap SSH_ASKPASS_REQUIRE=force DISPLAY=:0 ssh -p ${SSH_PORT:-2222} -o StrictHostKeyChecking=no \
        -o UserKnownHostsFile=/dev/null -o LogLevel=ERROR -o HostKeyAlgorithms=+ssh-rsa \
        -o KexAlgorithms=+diffie-hellman-group14-sha1,diffie-hellman-group1-sha1 \
        -o PubkeyAcceptedAlgorithms=+ssh-rsa -o Ciphers=+aes128-cbc,aes256-cbc,3des-cbc -o MACs=+hmac-sha1 \
        -o PreferredAuthentications=password,keyboard-interactive -o ConnectTimeout=20 root@127.0.0.1 "$@"
}
case $cmd in
start)
    cd "$work" || exit 1
    vga_dev=(); [ -z "${WITH_VGA:-}" ] || vga_dev=(-device VGA,id=vga)
    rm -f mon.sock boot-serial.log
    setsid nohup "$q/build/x86/qemu-system-x86_64" -L "$q/pc-bios" -machine pc -accel kvm -m 1024 -smp 2 \
        -display none -nodefaults -pidfile qemu.pid "${vga_dev[@]}" \
        -device pci-bridge,id=br1,chassis_nr=1 \
        -device "ati-radeon-9700,id=gpu,bus=br1,addr=1,romfile=$rom,vgamem_mb=128,legacy-vga=$legacy,byte-swap=${BYTE_SWAP:-auto}${RENDERER:+,renderer=$RENDERER}" \
        -drive file=disk.qcow2,format=qcow2,if=ide,index=0 \ 
        -netdev user,id=n0,hostfwd=tcp:127.0.0.1:${SSH_PORT:-2222}-:22 -device e1000,netdev=n0 \
        "${usb_dev[@]}" ${QEMU_EXTRA:-} -serial file:boot-serial.log -monitor unix:mon.sock,server,nowait > qemu-boot.out 2>&1 < /dev/null &
    for _ in $(seq 1 60); do grep -q "login:" boot-serial.log 2>/dev/null && { echo "up (login prompt on the serial log)"; exit 0; }; sleep 3; done
    echo "no login prompt after 3 minutes" >&2; exit 1 ;;
gui)      
    cd "$work" || exit 1
    vga_dev=(); [ -z "${WITH_VGA:-}" ] || vga_dev=(-device VGA,id=vga)
    echo "Mandriva 2008 on the x86 build with the emulated Radeon 9700 PRO."
    echo "The window shows the Radeon (the only display; WITH_VGA=1 adds the std VGA)."
    echo "This terminal is the serial console: log in as root / root.  Ctrl-C ends the VM."
    ( "$self" autodemo > "$work/demo.log" 2>&1 & )
    echo "The Radeon tab shows X and a demo window once the guest is up (log: $work/demo.log)."
    exec "$q/build/x86/qemu-system-x86_64" -L "$q/pc-bios" -machine pc -accel kvm -m 256 -smp 1 \
        -display gtk -nodefaults "${vga_dev[@]}" \
        -device pci-bridge,id=br1,chassis_nr=1 \
        -drive file=disk.qcow2,format=qcow2,if=ide,index=0 \
        -fda /home/yurii-sama/Downloads/winmefloppy/winme.img \
        -device "ati-radeon-9700,id=gpu,bus=br1,addr=1,romfile=$rom,vgamem_mb=128,legacy-vga=on,renderer=${RENDERER:-vulkan}" \
        -drive "file=/home/yurii-sama/Downloads/winme.iso,media=cdrom,readonly=on,if=ide,index=3" \
        -netdev user,id=n0,hostfwd=tcp:127.0.0.1:${SSH_PORT:-2222}-:22 -device e1000,netdev=n0 \
        "${usb_dev[@]}" ${QEMU_EXTRA:-} ;;
startx)
    # A killed X can leave the card's ROM BAR enabled in sysfs, and the next X then reads no BIOS
    # (no PLL parameters: "No valid modes found"), so reset it first.
    ssh_guest 'killall xterm Xorg X 2>/dev/null; sleep 2; killall -9 Xorg X 2>/dev/null
        echo 0 > /sys/bus/pci/devices/0000:01:01.0/rom 2>/dev/null
        # ... and it switches the std VGA off (PCI command = 0), which also makes our card look primary
        printf "\\007" | dd of=/sys/bus/pci/devices/0000:00:02.0/config bs=1 seek=4 conv=notrunc 2>/dev/null
        # an earlier X also leaves VGA routing on in the PCI bridge (bit 3 of Bridge Control, offset 0x3e):
        # the card then looks like the primary VGA and X reads the std VGA BIOS at 0xC0000 instead of its own
        for d in /sys/bus/pci/devices/*; do [ "$(cat $d/class)" = 0x060400 ] && B=$d; done
        if [ -n "$B" ]; then
            v=$(dd if=$B/config bs=1 skip=62 count=1 2>/dev/null | od -An -tu1 | tr -d " ")
            v=$(( v & 247 ))
            printf "$(printf "\\\\x%02x" $v)" | dd of=$B/config bs=1 seek=62 conv=notrunc 2>/dev/null
        fi
        modprobe radeon 2>/dev/null
        rm -f /tmp/.X0-lock /tmp/.X11-unix/X0 /var/log/Xorg.0.log
        (X :0 -nolisten tcp > /tmp/X.out 2>&1 &)
        for i in 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16 17 18 19 20; do [ -S /tmp/.X11-unix/X0 ] && break; sleep 1; done
        sleep 4
        sleep 2; echo "X: $(pidof X Xorg)"' ;;
autodemo)
    # what "gui" runs: nothing to do when the guest starts X itself (setup-boot-x), else the demo
    for _ in $(seq 1 90); do ssh_guest true >/dev/null 2>&1 && break; sleep 3; done
    if ssh_guest 'test -x /usr/local/sbin/start-radeon-x'; then
        echo "the guest starts X on the Radeon by itself at boot (setup-boot-x was done)"
    else
        exec "$self" demo
    fi ;;
demo)
    for _ in $(seq 1 90); do ssh_guest true >/dev/null 2>&1 && break; sleep 3; done
    "$self" startx | tail -1
    cat "$repo/tools/mandriva-xdraw.c" | ssh_guest 'cat > /tmp/xdraw.c && gcc -std=gnu99 -O1 -o /tmp/xdraw /tmp/xdraw.c -lX11'
    echo "demo window is up on the Radeon's screen"
    ssh_guest 'DISPLAY=:0 /tmp/xdraw' ;;
setup-boot-x)
    ssh_guest "sed -i '/^kernel /{/console=tty0/!s/ console=ttyS0,115200/ console=tty0 console=ttyS0,115200/}' /boot/grub/menu.lst"
    ssh_guest 'cp -n /etc/X11/xorg.conf /etc/X11/xorg.conf.orig; cat > /etc/X11/xorg.conf' < "$repo/tools/mandriva/xorg.conf" || exit 1
    cat "$repo/tools/mandriva-xdraw.c" | ssh_guest 'cat > /tmp/xdraw.c && gcc -std=gnu99 -O1 -o /usr/local/bin/xdraw /tmp/xdraw.c -lX11' || exit 1
    ssh_guest 'cat > /usr/local/sbin/start-radeon-x && chmod +x /usr/local/sbin/start-radeon-x' <<'EOS'
#!/bin/sh
# Start X on the emulated Radeon (display :0) and the demo window; run from rc.local at boot.
modprobe radeon
echo 0 > /sys/bus/pci/devices/0000:01:01.0/rom 2>/dev/null
rm -f /tmp/.X0-lock /tmp/.X11-unix/X0
X :0 -nolisten tcp > /var/log/X-boot.out 2>&1 &
for i in 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16 17 18 19 20 21 22 23 24 25 26 27 28 29 30; do
    [ -S /tmp/.X11-unix/X0 ] && break
    sleep 1
done
sleep 3
if [ -x /usr/bin/startkde ]; then
    su - user -c "DISPLAY=:0 startkde" > /var/log/kde-session.out 2>&1 &
else
    DISPLAY=:0 /usr/local/bin/xdraw > /var/log/xdraw.out 2>&1 &
fi
EOS
    ssh_guest 'grep -q start-radeon-x /etc/rc.d/rc.local || echo "/usr/local/sbin/start-radeon-x &" >> /etc/rc.d/rc.local; tail -3 /etc/rc.d/rc.local' ;;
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
