#!/usr/bin/env python3
"""Tests of --target fx890p and z1gr: Casio's FX-890P / Z-1 and Z-1GR, under the machines' own
ROMs on tools/z1sim.

    python3 pkforth/tests/z1.py [fx890p|z1gr] [-v]

The machine's words (tests/z1/*.fs, checked on the display), then the way a user runs a program:
the .z1 file sent to the serial port, read with BLOAD, started with CALL, and BASIC after it. The
ROM images are not in the repository (tests/machine.py, FX890PSim): without one, its machine is
skipped.
"""
import os, subprocess, sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import machine, run_tests  # noqa: E402

PROGRAM = ': MAIN PAGE ." HELLO " 6 7 * . ;\n'


def rows(out):
    """The display's rows, of the text command"""
    return [l[3:-1].rstrip() for l in out if l[1:3] == " |"]


def whole_path(m):
    """The failures of a program loaded and run as a user does."""
    d = os.path.join(machine.BUILD, "tests", m.target + "-path")
    os.makedirs(d, exist_ok=True)
    src, z1, back = (os.path.join(d, "hello" + e) for e in (".fs", ".z1", ".bak"))
    with open(src, "w") as f:
        f.write(PROGRAM)
    r = subprocess.run([machine.PKFORTH, *m.options, src, "-o", z1], capture_output=True, text=True)
    if r.returncode:
        return ["compile failed: " + r.stderr]
    size = os.path.getsize(z1) - 16
    clear = r.stdout.split("CLEAR ")[1].split(" ")[0]       # what pkforth says to type
    fails = []

    def check(what, got, want):
        if got != want:
            fails.append("%s: got %r, want %r" % (what, got, want))

    out = m.z1sim(["type clear " + clear, "key ret", "run 200", "serial " + z1, 'type bload"com0:"', "key ret", "run 6000",
                   "key cls", "type call 8192", "key ret", "run 500", "text",
                   "key ret cls", "type print 1+2", "key ret", "run 200", "text",
                   "sendto " + back, 'type bsave"com0:",8192,%d,8192' % size, "key ret", "run 6000", "sendto off"])
    r = rows(out)
    check("the program's display", r[0], "HELLO 42")
    check("BASIC after it", r[5], " 3")
    with open(z1, "rb") as f, open(back, "rb") as g:
        a, b = f.read(), g.read()
    check("BSAVE's header is pkforth's", b[:16].hex(), a[:16].hex())
    out = m.z1sim(["type clear 1024,1024,3072", "key ret", "run 200", "key cls", "serial " + z1, 'type bload"com0:"',
                   "key ret", "run 6000", "type call 8192", "key ret", "run 500", "text"])
    check("too small an area", [l for l in rows(out) if "ASM AREA" in l], ["ASM AREA TOO SMALL: SEE CLEAR"])
    r = subprocess.run([machine.PKFORTH, *m.options, "--model", "small", src, "-o", z1], capture_output=True, text=True)
    check("--model small is refused", (r.returncode != 0, "in one segment" in r.stderr), (True, True))
    return fails


def main():
    args = [a for a in sys.argv[1:] if not a.startswith("-")]
    ok = True
    sys.argv = sys.argv[:1] + (["-v"] if "-v" in sys.argv else [])
    for t in args or ["fx890p", "z1gr"]:
        cls = machine.MACHINES[t]
        if not cls.available():
            print("skip  --target %s: no ROM image at %s" % (t, cls.rom_path()))
            continue
        m = cls()
        m.screen = True
        ok &= run_tests.main(m, [os.path.join(HERE, "z1")], os.path.join(machine.BUILD, "tests", t + "-screen"))
        fails = whole_path(m)
        print(("FAIL" if fails else "ok  ") + "  BLOAD, CALL, BASIC after it, BSAVE (--target %s)" % t)
        for f in fails:
            print("      " + f)
        ok &= not fails
    return ok


if __name__ == "__main__":
    sys.exit(0 if main() else 1)
