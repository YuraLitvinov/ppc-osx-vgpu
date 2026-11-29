#!/usr/bin/env python3
"""Make the VGA BIOS for the emulated Radeon 9700 PRO (1002:4E44) from QEMU's SeaVGABIOS ATI image.

SeaBIOS runs a PCI ROM only when its PCI data structure names the card's own vendor and device, and
qemu/pc-bios/vgabios-ati.bin names 1002:5159.  Writes vm/roms/vgabios-ati-4e44.rom (id patched, 8-bit
checksum fixed) and prints its path.   tools/make-vgabios-rom.py [device-id-hex [source.rom]]
With a source ROM (a real card BIOS) the output is vm/roms/<source name>-<id>.rom instead.
"""
import os
import sys

repo = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
dev = int(sys.argv[1], 16) if len(sys.argv) > 1 else 0x4E44
src = sys.argv[2] if len(sys.argv) > 2 else os.path.join(repo, "qemu", "pc-bios", "vgabios-ati.bin")
d = bytearray(open(src, "rb").read())
assert d[:2] == b"\x55\xaa"
pcir = d[0x18] | d[0x19] << 8
assert d[pcir:pcir + 4] == b"PCIR"
d[pcir + 6], d[pcir + 7] = dev & 0xFF, dev >> 8
size = d[2] * 512 if len(sys.argv) <= 2 else len(d)
d[size - 1] = 0
d[size - 1] = (-sum(d[:size])) & 0xFF
os.makedirs(os.path.join(repo, "vm", "roms"), exist_ok=True)
out = os.path.join(repo, "vm", "roms", ("vgabios-ati-%04x.rom" % dev) if len(sys.argv) <= 2 else "%s-%04x.rom" % (os.path.splitext(os.path.basename(src))[0], dev))
open(out, "wb").write(d)
print(out)
