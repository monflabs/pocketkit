#!/usr/bin/env python3
"""Tests of --target fx870p and vx4: Casio's FX-870P and VX-4, under the machines' own ROM on
tools/vxsim; vx4-40k is a VX-4 with Casio's 32 KB RP-33.

    python3 pkforth/tests/vx.py [fx870p|vx4|vx4-40k] [-v]

The machine's words (tests/vx/*.fs, checked on the display), then the way a user runs a program:
the .bas file sent to the serial port, read with LOAD, started with RUN, and BASIC after it. The
ROM images are not in the repository (tests/machine.py, FX870PSim): without them, the tests are
skipped.
"""
import os, re, subprocess, sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(os.path.dirname(HERE), "tools"))
import machine, mkvxload, run_tests  # noqa: E402

PROGRAM = ': MAIN PAGE ." HELLO " 6 7 * . ;\n'


def rows(out):
    """The display's rows, of the text commands"""
    return [l[3:-1].rstrip() for l in out if l[1:3] == " |"]


def clear_first(out):
    """The commands that type what the loader asked for"""
    return ["type clear " + out[0].split("CLEAR ")[1].replace(" ", ""), "key exe", "run 500", "key cls", "run 100"]


def whole_path(m):
    """The failures of a program loaded and run as a user does."""
    d = os.path.join(machine.BUILD, "tests", (m.vx_model or m.target) + "-path")
    os.makedirs(d, exist_ok=True)
    src, bas, bad = (os.path.join(d, n) for n in ("hello.fs", "hello.bas", "bad.bas"))
    fails = []
    small = m.target == "vx4" and not m.vx_model       # 8 KB

    def compile(text, *options):
        with open(src, "w") as f:
            f.write(text)
        return subprocess.run([machine.PKFORTH, *m.options, src, "-o", bas, *options], capture_output=True, text=True)

    def check(what, got, want):
        if got != want:
            fails.append("%s: got %r, want %r" % (what, got, want))

    def load(name):
        with open(name, "rb") as f:
            n = len(f.read())
        return ["serial " + name, 'type load"com0:6"', "key exe", "run %d" % (n * 5 + 2000), "key cls", "run 100"]

    run = ["type run", "key exe", "run 8000", "text"]
    program = PROGRAM
    if small:
        compile(PROGRAM)
        check("a small program needs no CLEAR", rows(m.vxsim(load(bas) + run))[0], "HELLO 42")
        program = "CREATE T 160 ALLOT " + PROGRAM.replace("MAIN", "MAIN 7 T C!")
    r = compile(program)
    if r.returncode:
        return ["compile failed: " + r.stderr]
    check("the .bas is text", re.fullmatch(rb"(\d+ [\x20-\x7e]*\r\n)+\x1a", open(bas, "rb").read()) is not None, True)
    out = rows(m.vxsim(load(bas) + run))
    first = []
    if small:                       # BASIC's own space there is small: CLEAR first
        check("too small an area", (out[0].startswith("FIRST TYPE CLEAR 256, "), out[1]), (True, "THEN RUN"))
        first = clear_first(out)
    clear = ["key cls", "run 100"]
    out = rows(m.vxsim(load(bas) + first + run + clear + run + clear + ["type mode110(7376)", "key exe", "run 1000", "text"]
                       + clear + ["type print 1+2", "key exe", "run 1000", "text"]))
    check("the program's display", out[0], "HELLO 42")
    check("a second RUN", out[4], "HELLO 42")
    check("MODE110", out[8].rstrip("? "), "HELLO 42")
    check("BASIC after it", out[13], " 3")
    with open(bas, "rb") as f, open(bad, "wb") as g:
        text = f.read()
        i = text.index(b"\r\n301 DATA ") + 12
        g.write(text[:i] + (b"1" if text[i:i + 1] != b"1" else b"2") + text[i + 1:])
    out = rows(m.vxsim(load(bad) + first + run))
    check("a byte changed on the way", out[0], "ERROR IN THE DATA")
    r = compile(PROGRAM, "--org", "0")
    if m.target == "fx870p":                    # the RAM that the system does not use
        check("--org 0", rows(m.vxsim(load(bas) + run))[0], "HELLO 42")
    size = 60 if small else 8000 if m.vx_model else 4000
    r = compile("CREATE T %d ALLOT T %d 7 FILL : MAIN PAGE 0 %d 0 DO T I + C@ + LOOP U. ;" % ((size,) * 3))
    run_long = ["type run", "key exe", "run %d" % (size * 8 + 28000), "text"]
    out = rows(m.vxsim(load(bas) + run_long))
    if out[0].startswith("FIRST"):
        out = rows(m.vxsim(load(bas) + clear_first(out) + run_long))
    check("a larger program", out[0], str(size * 7 & 0xFFFF))
    vxload, pbf = os.path.join(os.path.dirname(HERE), "tools", "vxload.bas"), os.path.join(d, "hello.pbf")
    size = 1300 if small else 30000 if m.vx_model else 12000     # 30000: beyond 8000h
    with open(vxload, "rb") as f:
        check("tools/vxload.bas is made from vxload.asm", f.read() == mkvxload.text(), True)
    compile("CREATE T %d ALLOT T %d 7 FILL : MAIN PAGE 0 %d 0 DO T I + C@ + LOOP U. ;" % ((size,) * 3), "-o", pbf)
    receive = ["type run", "key exe", "run 15000", "serial " + pbf, "run %d" % (size * 6 + 10000), "text"]
    out = rows(m.vxsim(load(vxload) + receive))
    check("vxload.bas, too small an area", (out[0].startswith("FIRST TYPE CLEAR 256, "), out[1]), (True, "THEN RUN"))
    first = clear_first(out)
    check("vxload.bas", rows(m.vxsim(load(vxload) + first + receive))[0], str(size * 7 & 0xFFFF))
    with open(pbf, "rb") as f, open(bad, "wb") as g:
        g.write(f.read().replace(b"0707", b"0717", 1))
    receive = [c.replace(pbf, bad) for c in receive]
    check("vxload.bas, a byte changed on the way", any("ERROR IN THE DATA" in l for l in rows(m.vxsim(load(vxload) + first + receive))), True)
    out = rows(m.vxsim(load(vxload) + ["type run", "key exe", "run 15000", "text", "key brk", "run 1000", "text",
                                       "key cls", "run 100", "type print 1+2", "key exe", "run 500", "text"]))
    check("vxload.bas, BRK", (out[0], out[5], out[9]), ("SEND THE FILE", "Break P0-70", " 3"))
    r = compile("CREATE T 24000 ALLOT : MAIN T C@ . ;")
    check("too large a program is refused", (r.returncode != 0, "does not fit" in r.stderr), (True, True))
    r = subprocess.run([machine.PKFORTH, src, "-o", bas], capture_output=True, text=True)
    check("a .bas for another target is refused", (r.returncode != 0, "--target fx870p or vx4" in r.stderr), (True, True))
    return fails


def main():
    args = [a for a in sys.argv[1:] if not a.startswith("-")]
    ok = True
    sys.argv = sys.argv[:1] + (["-v"] if "-v" in sys.argv else [])
    for t in args or ["fx870p", "vx4", "vx4-40k"]:
        cls = machine.MACHINES[t]
        if not cls.available():
            print("skip  --target %s: no ROM images in %s" % (t, cls.rom_path()))
            continue
        m = cls()
        m.screen = True
        ok &= run_tests.main(m, [os.path.join(HERE, "vx")], os.path.join(machine.BUILD, "tests", t + "-screen"))
        fails = whole_path(m)
        print(("FAIL" if fails else "ok  ") + "  LOAD, RUN, MODE110, BASIC after it (%s)" % t)
        for f in fails:
            print("      " + f)
        ok &= not fails
    return ok


if __name__ == "__main__":
    sys.exit(0 if main() else 1)
