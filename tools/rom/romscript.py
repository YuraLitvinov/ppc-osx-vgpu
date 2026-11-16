#!/usr/bin/env python3
"""Decode the register init scripts in an ATI R300 video ROM.

Format taken from Catalyst ati2mtag.sys: FUN_001766e9 (script runner) and FUN_00176415
(one record).  A record starts with a 16-bit word w: op = w >> 13, reg = (w >> 2) & 0x7ff
(a dword register index, byte offset reg*4).
  op 0,1  write  u32 @+2                     (6 bytes); reg 0x14 is also written to 0xfe
  op 2,3  rmw    reg = (reg & u32@+2) | u32@+6   (10 bytes)
  op 4    delay  u16 @+2                     (4 bytes)
  op 5    action reg 8 -> FUN_00371a32, reg 9 -> FUN_00176333 (4 bytes)
  w == 0  end.  The byte before the script must be < 2.
The ROM info table is at the u16 at ROM offset 0x48; script offsets are u16 fields in it:
  +0xc main init, +0x4e memory config, +0x46 clock (PLL) table.
The clock table (FUN_0017650a / FUN_0017bc65) has its own header byte before it:
< 2 -> byte-opcode records, 2 -> the 10-byte records above.  Byte-opcode records:
  0x00 end | 0x01-0x3f  PLL[b0] <- u32@+1 (5 bytes) | 0x40-0x7f  PLL[b0&0x3f] lane b1 = (lane & b2) | b3 (4 bytes)
  0x81 delay 150 | 0x82 delay 15000 (5000 on flag 0x3c) | 0x83 poll PLL[0x14] bit 16 clear, 1000 tries
  0x84 poll PLL[0x14] bit 19 set | 0x85 PLL[0x12]=0x11, 0x1100, delay, clear PLL[0x14] bit 24, delay.
Delays go through a host callback (probably microseconds; not resolved).
"""
import struct, sys

SCRIPTS = ((0xC, "main init"), (0x4E, "memory config"))

def run(d, off, name):
    print(f"== {name} @ {off:#x} (byte before = {d[off-1]:#x}, must be < 2)")
    pos = n = 0
    while pos < 0x2000:
        rec = d[off + pos:off + pos + 10]
        w = struct.unpack_from('<H', rec, 0)[0]
        if w & 3:
            print(f"  invalid record (low bits set) {w:#x} at {off+pos:#x}"); return
        if w == 0:
            print(f"  end ({n} records, {pos} bytes)"); return
        op, reg = w >> 13, (w >> 2) & 0x7ff
        if op < 2:
            v = struct.unpack_from('<I', rec, 2)[0]
            print(f"  W    reg {reg:#05x} (+{reg*4:#x}) <- {v:#010x}" + (" (also 0xfe)" if reg == 0x14 else "")); pos += 6
        elif op < 4:
            a, o = struct.unpack_from('<II', rec, 2)
            print(f"  RMW  reg {reg:#05x} (+{reg*4:#x}) = (r & {a:#010x}) | {o:#010x}"); pos += 10
        elif op == 4:
            print(f"  DELAY {struct.unpack_from('<H', rec, 2)[0]}"); pos += 4
        elif op == 5:
            print(f"  ACTION reg {reg:#x}"); pos += 4
        else:
            print(f"  unknown op {op}"); return
        n += 1

def clock(d, off):
    print(f"== clock table @ {off:#x} (header byte = {d[off-1]:#x})")
    if d[off-1] == 2:
        return run(d, off, "clock table (10-byte records)")
    pos = 0
    while pos < 0x3000:
        b = d[off + pos]
        if b == 0:
            print(f"  end ({pos} bytes)"); return
        if b < 0x80 and not b & 0x40:
            print(f"  PLL[{b & 0x3f:#04x}] <- {struct.unpack_from('<I', d, off+pos+1)[0]:#010x}"); pos += 5
        elif b < 0x80:
            lane, m, v = d[off+pos+1], d[off+pos+2], d[off+pos+3]
            print(f"  PLL[{b & 0x3f:#04x}] byte {lane} = (byte & {m:#04x}) | {v:#04x}"); pos += 4
        else:
            names = {1: "DELAY 150", 2: "DELAY 15000", 3: "POLL PLL[0x14] bit16 clear",
                     4: "POLL PLL[0x14] bit19 set", 5: "PLL[0x12] reset sequence"}
            print("  " + names.get(b & 0x7f, f"unknown {b:#x}")); pos += 1

def main():
    d = open(sys.argv[1], 'rb').read()
    info = struct.unpack_from('<H', d, 0x48)[0]
    for field, name in SCRIPTS:
        run(d, struct.unpack_from('<H', d, info + field)[0], name)
    clock(d, struct.unpack_from('<H', d, info + 0x46)[0])

if __name__ == "__main__":
    main()
