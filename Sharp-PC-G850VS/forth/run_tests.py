#!/usr/bin/env python3
"""pkforth's tests on the PC-G850VS: compile with --target g850 and run on rt850.

    python3 Sharp-PC-G850VS/forth/run_tests.py            # pkforth/tests/*.fs and Sharp-PC-G850VS/forth/tests/*.fs
    python3 Sharp-PC-G850VS/forth/run_tests.py break -v   # tests whose name contains "break", verbose

The tests are pkforth's own (any target) plus the ones in tests/ here, which need the
PC-G850VS (the BREAK key). First, the ROM addresses pkforth's g850 runtime defines
(pkforth/rt/z80/targets/g850/) are checked against inc/g850.inc.
"""
import glob, os, re, sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import rt850machine as rm  # noqa: E402


def number(t):
    return int(t[:-1], 16) if t[-1] in "hH" else int(t)


def check_rom_symbols():
    inc = {}
    for line in open(os.path.join(rm.KIT, "inc", "g850.inc"), encoding="utf-8"):
        m = re.match(r"(\w+)\s+equ\s+([0-9][0-9A-Fa-f]*[hH]?)\b", line)
        if m:
            inc[m.group(1).upper()] = number(m.group(2))
    bad, n = [], 0
    for f in glob.glob(os.path.join(rm.PKFORTH, "rt", "z80", "targets", "g850", "*.asm")):
        for line in open(f, encoding="utf-8"):
            m = re.match(r"(\w+)\s+equ\s+([0-9][0-9A-Fa-f]*[hH]?)\b", line)
            if m:
                n += 1
                name, val = m.group(1).upper(), number(m.group(2))
                if inc.get(name) != val:
                    bad.append("%s: %s = %04Xh, g850.inc has %s" % (os.path.basename(f), name, val,
                               "%04Xh" % inc[name] if name in inc else "no such name"))
    print(("ok    " if not bad else "FAIL  ") + "%d ROM symbols of pkforth's g850 runtime match inc/g850.inc" % n)
    for b in bad:
        print("      " + b)
    return not bad


def main():
    ok = check_rom_symbols()
    pk = rm.pkforth_module("run_tests")
    ok &= pk.main(rm.RT850(), dirs=[rm.PKTESTS, os.path.join(HERE, "tests")], out=os.path.join(rm.OUT, "tests"))
    return ok


if __name__ == "__main__":
    sys.exit(0 if main() else 1)
