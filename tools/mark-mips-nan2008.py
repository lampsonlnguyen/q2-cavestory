#!/usr/bin/env python3
"""Repair the ELF flag lost by GNU ld with legacy startup/runtime objects.
This does not convert floating-point instructions or prove mixed ABI safety.
"""
import pathlib
import struct
import sys

def mark(path):
    p = pathlib.Path(path)
    data = bytearray(p.read_bytes())
    if len(data) < 52 or data[:6] != b"\x7fELF\x01\x01":
        raise ValueError("Expected little-endian ELF32")
    if struct.unpack_from("<HH", data, 16) != (2, 8):
        raise ValueError("Expected MIPS executable")
    flags = struct.unpack_from("<I", data, 36)[0]
    if flags & 0xf0000000 != 0x70000000 or not flags & 0x1000:
        raise ValueError("Expected MIPS32r2 o32")
    struct.pack_into("<I", data, 36, flags | 0x400)
    p.write_bytes(data)
    print(f"NaN2008 flag: {flags:#x} -> {flags | 0x400:#x}")

if __name__ == "__main__":
    if len(sys.argv) != 2:
        raise SystemExit("Usage: mark-mips-nan2008.py ELF")
    mark(sys.argv[1])
