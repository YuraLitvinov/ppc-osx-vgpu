#!/bin/bash
# Run the Debian 12 guest (tools/debian-install.sh) on qemu-system-x86_64 with the emulated Radeon 9700 PRO as
# its only display.
#
#   tools/debian-guest.sh start        boot in the background (serial log, monitor, ssh on :2224)
#   tools/debian-guest.sh gui          boot with a window (the Radeon is the only display)
#   tools/debian-guest.sh ssh [cmd]    run a command in the guest as root (password root; set SSH_PORT to the
#                                      port gui/start printed if it is not the default 2224)
#   tools/debian-guest.sh shot f.png   screenshot of the Radeon's screen
#   tools/debian-guest.sh setup-x      once: X settings for this card (no colour tiling) and a ~/.xinitrc for user
#   tools/debian-guest.sh stop
# Options (environment): QEMU_PC_NORTHBRIDGE=440bx (default; empty = plain i440FX), X86_BIOS=patched SeaBIOS, RENDERER=vulkan (the default; set another to override), PPCGPU_RECORD=dir, WITH_VGA=1, INPUT_MOUSE=a4tech|/dev/input/eventN,
# GUI_DISPLAY=sdl (or gtk,grab-on-hover=on) if the gtk window cannot grab the mouse; NO_TABLET=1 (relative mouse for games), QEMU_EXTRA="...", DEB_WORK=dir, SSH_PORT=n, BYTE_SWAP=on|off|auto.
set -eu
repo=$(cd "$(dirname "$0")/.." && pwd)
self=$repo/tools/$(basename "$0")
q=${QEMU_SRC:-$repo/qemu}
work=${DEB_WORK:-$repo/vm/x86-guest/debian}
# ssh forwarding port: SSH_PORT if set.  Commands that talk to a guest (ssh, setup-x, shot) use the port of the
# guest already running from this disk; start and gui use the first free port from 2224 up.
running_port() {
    local p c
    for p in /proc/[0-9]*; do
        [ "$(readlink "$p/cwd" 2>/dev/null)" = "$work" ] || continue
        c=$(tr '\0' ' ' < "$p/cmdline" 2>/dev/null) || continue
        case "$c" in *qemu-system-x86_64*) echo "$c" | sed -n 's/.*hostfwd=tcp:127.0.0.1:\([0-9]*\)-:22.*/\1/p'; return;; esac
    done
}
port=${SSH_PORT:-}
if [ -z "$port" ]; then
    case "${1:-}" in
    ssh|setup-x|shot) port=$(running_port); port=${port:-2224} ;;
    *) port=$(python3 -c "
import socket
for p in range(2224, 2300):
    s = socket.socket()
    try:
        s.bind(('127.0.0.1', p)); print(p); break
    except OSError:
        pass
    finally:
        s.close()") ;;
    esac
fi
# The card's own video BIOS: the real 9700 PRO ROM, which POSTs the card under SeaBIOS and answers INT 10h
# (X86_ROM=path picks another file; there is no fallback to a generated BIOS).
rom=${X86_ROM:-$repo/vm/roms/ATI.9700PRO.128.Samsung.020801.rom}
[ -f "$rom" ] || { echo "$rom: no such file (the real Radeon 9700 PRO BIOS; set X86_ROM=path)" >&2; exit 1; }
mkdir -p "$work"
ap=$work/askpass.sh
printf '#!/bin/sh\necho root\n' > "$ap"; chmod +x "$ap"
ssh_guest() {
    SSH_ASKPASS=$ap SSH_ASKPASS_REQUIRE=force DISPLAY=:0 ssh -p "$port" -o StrictHostKeyChecking=no \
        -o UserKnownHostsFile=/dev/null -o LogLevel=ERROR -o PreferredAuthentications=password \
        -o PubkeyAuthentication=no root@127.0.0.1 "$@"
}
vga_dev=(); [ -z "${WITH_VGA:-}" ] || vga_dev=(-device VGA,id=vga)
if [ -n "${CDROM:-}" ]; then
    [ "$CDROM" = dvd ] && CDROM=$HOME/Downloads/mandriva-linux-2008-dvd-lc-i586.iso
    [ -f "$CDROM" ] || { echo "CDROM: no such file ($CDROM)" >&2; exit 1; }
    cd_rom+=(-drive "file=$CDROM,media=cdrom,readonly=on,if=ide,index=2")
fi
# NO_TABLET=1: no USB tablet, only the PS/2 relative mouse (click in the window to grab the mouse, Ctrl+Alt+G to
# release): what games need, because they warp the pointer and an absolute tablet pulls it back (inverted/jumpy look).
# It also turns off the VMware backdoor (vmport): Debian's kernel would otherwise drive the PS/2 mouse as a VMware
# "VMMouse", which is absolute too.
machine=pc
if [ -n "${NO_TABLET:-}" ]; then usb_dev=(); machine=pc,vmport=off; else usb_dev=(-device piix3-usb-uhci -device usb-tablet); fi
if [ -n "${INPUT_MOUSE:-}" ]; then
    [ "$INPUT_MOUSE" = a4tech ] && INPUT_MOUSE=$(ls /dev/input/by-id/*COMPANY_USB_Device*event-mouse 2>/dev/null | head -1)
    node=$(readlink -f "$INPUT_MOUSE" 2>/dev/null)
    [ -c "$node" ] && [ -r "$node" ] && [ -w "$node" ] || { echo "no access to $INPUT_MOUSE; sudo chmod 666 ${node:-the node}" >&2; exit 1; }
    usb_dev+=(-object "input-linux,id=hostmouse,evdev=$node")
fi
# Chipset: an Intel 440BX host bridge with an AGP bridge by default (the Catalyst XP driver wants an AGP chipset;
# without it no AGP/non-local surface heap exists and its bus test fails).  It needs the SeaBIOS build patched for the
# 7190 id (X86_BIOS=path, default vm/roms/bios-440bx.bin).  QEMU_PC_NORTHBRIDGE= (empty) selects the plain i440FX.
nb=${QEMU_PC_NORTHBRIDGE-440bx}
bios_arg=()
if [ "$nb" = 440bx ]; then
    export QEMU_PC_NORTHBRIDGE=440bx
    br1_dev=${BR1_DEV:-i440bx-agp}
    bios=${X86_BIOS:-$repo/vm/roms/bios-440bx.bin}
    [ -f "$bios" ] || { echo "$bios: no such file (SeaBIOS patched for the 440BX; X86_BIOS=path, or QEMU_PC_NORTHBRIDGE= for the plain i440FX)" >&2; exit 1; }
    bios_arg=(-bios "$bios")
else
    unset QEMU_PC_NORTHBRIDGE
    br1_dev=${BR1_DEV:-pci-bridge}
fi
common=(-L "$q/pc-bios" -machine $machine -accel kvm -m 2048 -smp 2 -nodefaults "${vga_dev[@]}" "${bios_arg[@]}"
    -device $br1_dev,id=br1,chassis_nr=1
    -device "ati-radeon-9700,id=gpu,bus=br1,addr=1,romfile=$rom,vgamem_mb=128,legacy-vga=on,renderer=${RENDERER:-vulkan}"
    -drive file=${QEMU_DRIVE:-disk.qcow2},format=qcow2,if=ide,index=0
    -netdev "user,id=n0,hostfwd=tcp:127.0.0.1:$port-:22" -device e1000,netdev=n0
    "${usb_dev[@]}")
# Sound: an Intel HD Audio card played through the host's PulseAudio/PipeWire (AUDIODEV=pipewire to use
# PipeWire directly, NO_AUDIO=1 for a silent guest).
if [ -z "${NO_AUDIO:-}" ]; then
    common+=(-audiodev "${AUDIODEV:-pa},id=snd0" -device intel-hda -device hda-duplex,audiodev=snd0)
fi
case "${1:-}" in
start)
    cd "$work"; rm -f mon.sock boot-serial.log
    setsid nohup "${QEMU_BIN:-$q/build/x86/qemu-system-x86_64}" "${common[@]}" -display none -pidfile qemu.pid ${QEMU_EXTRA:-} \
        -serial file:boot-serial.log -monitor unix:mon.sock,server,nowait > qemu-boot.out 2>&1 < /dev/null &
    for _ in $(seq 1 100); do grep -q "login:" boot-serial.log 2>/dev/null && { echo "up (login prompt on the serial log)"; exit 0; }; sleep 3; done
    echo "no login prompt after 5 minutes" >&2; exit 1 ;;
gui)
    cd "$work"
    echo "ssh into this guest: SSH_PORT=$port $self ssh" >&2
    echo "Ctrl+C goes to the guest serial console; close the window or run '$self stop' to end the VM" >&2
    # On a Wayland desktop the gtk window cannot grab the mouse (games need the grab); XWayland can.
    [ -n "${GDK_BACKEND:-}" ] || export GDK_BACKEND=x11
    exec "$q/build/x86/qemu-system-x86_64" "${common[@]}" -display ${GUI_DISPLAY:-gtk} ${QEMU_EXTRA:-} \
        -chardev stdio,id=ser0,signal=off -serial chardev:ser0 -monitor none ;;
setup-x)
    # X on the Radeon: no colour tiling (our card has no tiling aperture, so tiled pixmaps come out scrambled and
    # no text is drawn), and a ~/.xinitrc for user that starts Openbox on a coloured background with a terminal.
    ssh_guest 'mkdir -p /etc/X11/xorg.conf.d && cat > /etc/X11/xorg.conf.d/20-radeon.conf' <<'EOS'
Section "Device"
    Identifier "r300"
    Driver "radeon"
    Option "ColorTiling" "off"
    Option "ColorTiling2D" "off"
EndSection
EOS
    ssh_guest 'cat > /home/user/.xinitrc && chown user:user /home/user/.xinitrc' <<'EOS'
xsetroot -solid '#335577' &
xterm &
exec openbox-session
EOS
    echo "done: log in as user on the Radeon's console and run startx" ;;
ssh)  shift; ssh_guest "$@" ;;
shot)
    cd "$work"; out=$(realpath -m "${2:-shot.png}")
    python3 - "$out" <<'PY'
import socket, sys, time
from PIL import Image
c = socket.socket(socket.AF_UNIX); c.connect('mon.sock'); c.settimeout(3)
try: c.recv(4096)
except Exception: pass
c.sendall(('screendump %s.ppm gpu\n' % sys.argv[1]).encode()); time.sleep(1.5)
Image.open(sys.argv[1] + '.ppm').save(sys.argv[1])
PY
    ;;
stop) [ -f "$work/qemu.pid" ] && kill "$(cat "$work/qemu.pid")" && echo stopped ;;
*) sed -n 2,13p "$0" ;;
esac
