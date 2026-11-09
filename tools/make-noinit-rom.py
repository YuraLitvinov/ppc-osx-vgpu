#!/usr/bin/env python3
"""Make a copy of a Radeon x86 video BIOS whose init entry returns at once.

    tools/make-noinit-rom.py [in.rom [out.rom]]
        default: vm/roms/ATI.9700PRO.128.Samsung.020801.rom -> ...noinit.rom

The BIOS init (POST) spins for minutes on our emulated card, which has nothing to initialise
(SeaBIOS waits on it at boot, X's int10 module runs it and the guest resets).  The tables the
drivers read (PLL parameters, connectors) stay untouched.  The three bytes at offset 3 (the
init jump) become RETF, NOP, NOP, and the last byte is fixed so the 8-bit checksum stays 0.
"""
import os
import sys

repo = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
src = sys.argv[1] if len(sys.argv) > 1 else os.path.join(repo, "vm/roms/ATI.9700PRO.128.Samsung.020801.rom")
dst = sys.argv[2] if len(sys.argv) > 2 else src.replace(".rom", ".noinit.rom")
b = bytearray(open(src, "rb").read())
if b[:2] != b"\x55\xaa" or b[3] != 0xE9 or sum(b) & 0xFF:
    sys.exit("%s: not a ROM with a jump at offset 3 and a valid checksum" % src)
b[3:6] = bytes([0xCB, 0x90, 0x90])
b[-1] = (b[-1] - (sum(b) & 0xFF)) & 0xFF
open(dst, "wb").write(b)
print("wrote %s (%d bytes, checksum %d)" % (dst, len(b), sum(b) & 0xFF))
