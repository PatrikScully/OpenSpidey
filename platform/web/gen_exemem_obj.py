#!/usr/bin/env python3
"""Turn platform/exemem_syms.ld into a wasm object with absolute symbols.

wasm-ld has no linker scripts and no --defsym, and it crashes on absolute
symbols in an object without data. So the object has one small data segment
with 64 KB alignment. With -sGLOBAL_BASE=0x2E0C000 (EXEMEM_END) and this
object first on the link line, that segment always lands on ANCHOR. Every
variable is then an offset from ANCHOR, which wraps around for the lower
addresses. ExeMem_Init tests the result at startup.

usage: gen_exemem_obj.py exemem_syms.ld out.o
"""
import re
import sys

SYMBOL_DATA = 1
SYMBOL_ABSOLUTE = 0x200
SYMBOL_TABLE = 8
SEGMENT_INFO = 5
ANCHOR = 0x02E10000
ANCHOR_ALIGN_LOG2 = 16


def leb(value):
    out = bytearray()
    while True:
        byte = value & 0x7F
        value >>= 7
        if not value:
            out.append(byte)
            return bytes(out)
        out.append(byte | 0x80)


def section(number, body):
    return bytes([number]) + leb(len(body)) + body


def name(text):
    raw = text.encode()
    return leb(len(raw)) + raw


def main():
    with open(sys.argv[1]) as f:
        symbols = re.findall(r"^(\w+)\s*=\s*(0x[0-9a-fA-F]+);", f.read(), re.M)
    symbols.append(("spideyExeData", "0x0053B000"))   # EXEMEM_START, see exemem.cpp
    table = leb(len(symbols))
    for symbol, address in symbols:
        table += bytes([SYMBOL_DATA]) + leb(SYMBOL_ABSOLUTE) + name(symbol)
        table += leb(0) + leb((int(address, 16) - ANCHOR) % 2**64) + leb(4)
    # one segment of four bytes at i32.const 0
    data = leb(1) + leb(0) + b"\x41\x00\x0b" + leb(4) + b"EXEM"
    info = leb(1) + name(".rodata.exemem_anchor") + leb(ANCHOR_ALIGN_LOG2) + leb(0)
    linking = name("linking") + leb(2)
    linking += section(SEGMENT_INFO, info) + section(SYMBOL_TABLE, table)
    with open(sys.argv[2], "wb") as f:
        f.write(b"\0asm\1\0\0\0" + section(11, data) + section(0, linking))


if __name__ == "__main__":
    main()
