#!/bin/bash
# Debian guest for games: relative mouse (no tablet, no VMware absolute mouse), the window runs through
# XWayland (the only way its mouse grab works under Wayland) and grabs the mouse as soon as the pointer enters it.
#   tools/debian-game.sh             Ctrl+Alt+G releases / grabs the mouse
# Everything else (RENDERER=vulkan, CDROM, SSH_PORT, ...) works as for tools/debian-guest.sh.
export NO_TABLET=1 GDK_BACKEND=x11 GUI_DISPLAY="gtk,grab-on-hover=on"
exec "$(dirname "$0")/debian-guest.sh" gui
