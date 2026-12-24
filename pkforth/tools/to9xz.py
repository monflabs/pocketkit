#!/usr/bin/env python3
"""to9xz: pack a TI-92 Plus program (pkforth --target ti92p, assembled by asm68k.py at org 0
with --reloc) into a .9xz file, an ASM program for AMS, to send to the calculator with TI
Connect or TiLP. Python 3 only.

    python3 pkforth/tools/asm68k.py prog.asm -o prog.bin --reloc prog.rel
    python3 pkforth/tools/to9xz.py prog.bin prog.rel [-o prog.9xz] [--name NAME] [--folder main]

NAME, the program's name on the calculator (1 to 8 letters and digits, starting with a
letter), is the file's name by default; the folder is main.

The layout is GCC4TI's (TIGCC's linker, ld-tigcc: export/exp_tios.c, export/export.c,
formats/tios.h):
  the variable     a 2-byte size (high byte first: the bytes after it), the program, 0000h,
                   the relocation table, the tag F3h (an ASM program)
  the table        for each 32-bit field that holds an address in the program: the address's
                   offset, then the field's offset (2 bytes each, high byte first), the last
                   field first, so that AMS, reading it backwards from the tag up to the 0000h,
                   finds them in order; it adds the program's address to each field
  the file         a header of 86 bytes ("**TI92P*", the folder, the name, the type 21h, the
                   file's size, low byte first), the variable, then a checksum: the sum of the
                   variable's bytes, its size included, low byte first
Offsets are 2-byte signed numbers there: a program with relocations must stay under 32 KB.
"""
import os, re, sys


def pack(binary, relocs, name, folder="main"):
    if len(binary) % 2:
        binary += b"\0"
    table = b""
    for loc in sorted(relocs, reverse=True):
        if loc % 2 or loc + 4 > len(binary):
            raise ValueError("relocation at %Xh: not a field of the program" % loc)
        target = int.from_bytes(binary[loc:loc + 4], "big")
        if target > len(binary):
            raise ValueError("relocation at %Xh: the address %Xh is outside the program (assembled at org 0?)" % (loc, target))
        if loc > 0x7FFF or target > 0x7FFF:
            raise ValueError("relocation at %Xh (to %Xh): the program is too large for AMS's table, which reaches 32 KB" % (loc, target))
        table += target.to_bytes(2, "big") + loc.to_bytes(2, "big")
    body = binary + b"\0\0" + table + b"\xF3"
    if len(body) > 0xFFF0:
        raise ValueError("the program is too large for a variable (%d bytes)" % len(body))
    var = len(body).to_bytes(2, "big") + body
    head = (b"**TI92P*" + b"\x01\x00" + folder.encode().ljust(8, b"\0") + bytes(40)
            + b"\x01\x00\x52\x00\x00\x00" + name.encode().ljust(8, b"\0") + b"\x21" + bytes(3)
            + (86 + len(var) + 2).to_bytes(4, "little") + b"\xA5\x5A" + bytes(4))
    assert len(head) == 86
    return head + var + (sum(var) & 0xFFFF).to_bytes(2, "little")


def main(argv):
    args, out, name, folder = [], None, None, "main"
    i = 0
    while i < len(argv):
        a = argv[i]
        if a in ("-o", "--name", "--folder") and i + 1 < len(argv):
            if a == "-o":
                out = argv[i + 1]
            elif a == "--name":
                name = argv[i + 1]
            else:
                folder = argv[i + 1]
            i += 2
            continue
        if a.startswith("-") or len(args) == 2:
            sys.exit(__doc__.split("\n\n")[1])
        args.append(a)
        i += 1
    if len(args) != 2:
        sys.exit(__doc__.split("\n\n")[1])
    binf, relf = args
    base = os.path.splitext(binf)[0]
    out = out or base + ".9xz"
    name = (name or os.path.basename(base)).lower()
    for what, n in (("name", name), ("folder", folder)):
        if not re.fullmatch(r"[a-z][a-z0-9_]{0,7}", n):
            sys.exit("to9xz: the %s %r is not 1 to 8 letters, digits or _, starting with a letter" % (what, n))
    binary = open(binf, "rb").read()
    relocs = [int(l, 16) for l in open(relf).read().split()]
    try:
        data = pack(binary, relocs, name, folder)
    except ValueError as e:
        sys.exit("to9xz: " + str(e))
    open(out, "wb").write(data)


if __name__ == "__main__":
    main(sys.argv[1:])
