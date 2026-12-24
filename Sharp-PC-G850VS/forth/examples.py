#!/usr/bin/env python3
"""The pkforth example applications (examples/forth/*.fs): compile each with --target g850 and
run it on rt850, with the keys its "\\ setup keys" lines type, then check its "\\ expect" lines
(screen rows, pixels, sound), as run_tests.py does for the tests.

    python3 forth/examples.py            # every example
    python3 forth/examples.py loan -v    # the ones whose name contains "loan", with the screen

The machine is set up as examples/forth/README.md asks: MON USER3FFF, so the program and its
stacks have 0100h-3FFFh, and BASIC and the RAM disk the memory above (build/user3fff.ram).
"""
import os, sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import rt850machine as rm  # noqa: E402

USER_END = 0x3FFF


def user_snapshot(end):
    """build/userXXXX.ram: booted, then MON USERXXXX (the ROM's USER command, 03:EFDC), and the screen
    cleared as in user.ram (tools/rt850/mkboot.sh). Made again when older than booted.ram or this file."""
    snap = os.path.join(rm.BUILD, "user%04x.ram" % end)
    booted = os.path.join(rm.BUILD, "booted.ram")
    if not os.path.exists(snap) or os.path.getmtime(snap) < max(os.path.getmtime(booted), os.path.getmtime(__file__)):
        rm.rt850(["load " + booted, "bank 3", "reg hl %04X" % (end + 1), "reg de 0100", "call EFDC",
                  "bank 1", "reg a 20", "reg bc 9000", "reg de 0000", "call BFEE", "save " + snap])
    return snap


def main():
    pk = rm.pkforth_module("run_tests")
    m = rm.RT850()
    m.snap = user_snapshot(USER_END)
    m.max_bin = USER_END + 1 - 0x100 - 512          # code and data; the stacks need the rest
    return pk.main(m, dirs=[os.path.join(rm.KIT, "examples", "forth")], out=os.path.join(rm.OUT, "examples"))


if __name__ == "__main__":
    sys.exit(0 if main() else 1)
