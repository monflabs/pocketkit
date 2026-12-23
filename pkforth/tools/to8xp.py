#!/usr/bin/env python3
"""Pack a program for the TI-84 Plus CE (--target ti84ce) into a .8xp file.

    python3 pkforth/tools/to8xp.py prog.bin NAME [prog.8xp]

prog.bin is z80asm's output of pkforth's .asm (z88dk-z80asm -mez80 -b), which already starts
with the two bytes EFh 7Bh that mark an eZ80 assembly program. NAME is the program's name on
the calculator: 1 to 8 upper-case letters or digits, starting with a letter. Send the .8xp
with TI Connect CE or tilp, and run it with Asm(prgmNAME) on OS 5.3 and earlier.

The layout is the TI-83 Plus family's variable file, as CE-Programming's convbin writes it
(src/ti8x.c): a signature, a 42-byte comment, then one variable (a protected program, type 6)
and a 16-bit checksum of the variable's bytes.
"""
import os, re, struct, sys

SIGNATURE = b"**TI83F*\x1a\x0a\x00"
PROTECTED_PROGRAM = 6
MAX_DATA = 0x10000 - 0x130          # convbin's TI8X_MAXDATA_SIZE


def pack(code, name, comment="pkforth"):
    """The bytes of a .8xp holding code as program NAME."""
    if not re.fullmatch(r"[A-Z][A-Z0-9]{0,7}", name):
        raise ValueError("bad program name %r: 1 to 8 upper-case letters or digits, starting with a letter" % name)
    if code[:2] != b"\xef\x7b":
        raise ValueError("the program does not start with EFh 7Bh: compile it with --target ti84ce")
    data = struct.pack("<H", len(code)) + code              # the program variable: its size, its bytes
    if len(data) > MAX_DATA:
        raise ValueError("%d bytes: more than a program can hold (%d)" % (len(code), MAX_DATA - 2))
    var = (struct.pack("<HHB", 0x0D, len(data), PROTECTED_PROGRAM) + name.encode().ljust(8, b"\0")
           + bytes([0, 0]) + struct.pack("<H", len(data)) + data)   # version 0, not archived
    head = SIGNATURE + comment.encode()[:42].ljust(42, b"\0") + struct.pack("<H", len(var))
    return head + var + struct.pack("<H", sum(var) & 0xFFFF)


def unpack(blob):
    """(name, code) of a .8xp made of one program; ValueError if it is not one."""
    if blob[:11] != SIGNATURE:
        raise ValueError("not a TI-83 Plus family variable file")
    size, = struct.unpack_from("<H", blob, 0x35)
    var = blob[0x37:0x37 + size]
    if struct.unpack_from("<H", blob, 0x37 + size)[0] != sum(var) & 0xFFFF:
        raise ValueError("bad checksum")
    n, = struct.unpack_from("<H", var, 0x11)
    return var[5:13].rstrip(b"\0").decode(), var[0x13:0x13 + n]


def main(argv):
    if len(argv) not in (2, 3):
        sys.exit(__doc__)
    binf, name = argv[0], argv[1].upper()
    out = argv[2] if len(argv) == 3 else os.path.splitext(binf)[0] + ".8xp"
    try:
        blob = pack(open(binf, "rb").read(), name)
    except ValueError as e:
        sys.exit("to8xp: " + str(e))
    open(out, "wb").write(blob)
    print("%s: program %s, %d bytes" % (out, name, len(blob)))


if __name__ == "__main__":
    main(sys.argv[1:])
