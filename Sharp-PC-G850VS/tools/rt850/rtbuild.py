#!/usr/bin/env python3
"""Build rt850 and its RAM snapshots, on macOS, Linux or Windows.

    python3 Sharp-PC-G850VS/tools/rt850/rtbuild.py            # rt850, then build/booted.ram and user.ram
    python3 Sharp-PC-G850VS/tools/rt850/rtbuild.py clean

The Makefile and mkboot.sh do the same on systems with make and sh. The C compiler is found
by pkforth/build.py ($CC, cc, gcc, clang or MSVC's cl). g800's Z80 core is in g800/ here;
the CPI/CPD fix is applied to a copy, z80fix.c (see README.md). The ROM image must be in
../../roms (roms/fetch.py downloads it).
"""
import os, subprocess, sys

HERE = os.path.dirname(os.path.abspath(__file__))
KIT = os.path.dirname(os.path.dirname(HERE))
ROMS = os.path.join(KIT, "roms")
BUILD = os.path.join(KIT, "build")
sys.path.insert(0, os.path.join(os.path.dirname(KIT), "pkforth"))
import build as cbuild  # noqa: E402   pkforth/build.py: compile() with any C compiler

G800 = os.environ.get("G800") or os.path.join(HERE, "g800")
RT = cbuild.exe(os.path.join(HERE, "rt850"))
Z80FIX = os.path.join(HERE, "z80fix.c")
DEFINES = ["Z80_LITTLEENDIAN", "Z80_TRACE"]


def cflags():
    """g800's z80.h declares its signed byte as plain char (typedef char int8). char is
    unsigned on ARM Linux, which breaks relative jumps and (IX+d): make it signed."""
    return [] if cbuild.compiler()[1] else ["-fsigned-char"]

# g800's z80.c sets carry and P/V of CPI, CPD, CPIR and CPDR from the subtraction; a real Z80
# leaves carry unchanged and sets P/V when BC <> 0 afterwards (the same patch as the Makefile)
CP_FLAGS_G800 = b"SET_CYS(_acc) | MASK_N | SET_VS8(_acc, A, MEM8(HL))"
CP_FLAGS_Z80 = b"CY | MASK_N | (BC != 1 ? MASK_PV: 0)"


def z80fix():
    src = os.path.join(G800, "z80.c")
    if cbuild.stale(Z80FIX, [src, __file__]):
        data = open(src, "rb").read()
        fixed = data.replace(CP_FLAGS_G800, CP_FLAGS_Z80)
        if fixed.count(CP_FLAGS_Z80) != 4:
            sys.exit("z80.c: CPI/CPD patch did not apply")
        open(Z80FIX, "wb").write(fixed)
    return Z80FIX


def ensure_rt850():
    srcs = [os.path.join(HERE, "rt850.c"), z80fix()]
    if cbuild.stale(RT, srcs + [os.path.join(G800, "z80.h"), __file__]):      # also when the flags change
        cbuild.compile(os.path.join(HERE, "rt850"), srcs, includes=[G800], defines=DEFINES, std="gnu99",
                       warnings=False, extra=cflags())
    return RT


def rt850(cmds):
    return subprocess.run([RT, ROMS], input="\n".join(cmds) + "\n", capture_output=True, text=True,
                          cwd=HERE).stdout


def ensure_snapshots():
    """build/booted.ram (cold boot, MEMORY CLEAR answered Y) and build/user.ram (the same with
    0100-1FFF reserved, as MON USER1FFF does): what mkboot.sh makes."""
    booted, user = os.path.join(BUILD, "booted.ram"), os.path.join(BUILD, "user.ram")
    if os.path.exists(booted) and os.path.exists(user) and not cbuild.stale(booted, [RT]):
        return
    if not os.path.exists(os.path.join(ROMS, "rom00.bin")):
        sys.exit("the ROM image is missing: python3 Sharp-PC-G850VS/roms/fetch.py")
    os.makedirs(BUILD, exist_ok=True)
    rt850(["boot 4000000", "screen", "key 07", "save " + booted])
    rt850(["load " + booted, "bank 3", "reg hl 2000", "reg de 0100", "call EFDC", "bank 1", "reg a 20",
           "reg bc 9000", "reg de 0000", "call BFEE", "save " + user])
    if not (os.path.exists(booted) and os.path.exists(user)):
        sys.exit("rt850 did not save the snapshots")


def clean():
    for f in (RT, Z80FIX):
        if os.path.exists(f):
            os.remove(f)


if __name__ == "__main__":
    if sys.argv[1:] == ["clean"]:
        clean()
    else:
        ensure_rt850()
        ensure_snapshots()
