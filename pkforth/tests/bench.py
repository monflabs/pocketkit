#!/usr/bin/env python3
"""Benchmarks: pkforth against the real Forth850, both timed on rt850 in T-states.

    python3 pkforth/tests/bench.py                 # all of tests/bench/*.fs
    python3 pkforth/tests/bench.py nqueens fib     # some of them
    python3 pkforth/tests/bench.py --no-f850       # pkforth only (no Forth850 binary needed)
    PKFORTH_OPTS="--no-break" python3 pkforth/tests/bench.py

Each benchmark defines BENCH ( -- n ) and has an "\\ expect n" line; both systems must
print that n. The time of one BENCH is measured as the difference between a run that calls
it and a run that does not, so loading, typing and start-up are not counted. 8 MHz is the
PC-G850VS clock (Forth850's n-queens takes 0.865 s here, the time its README gives for the real machine).
"""
import os, re, subprocess, sys

HERE = os.path.dirname(os.path.abspath(__file__))
FORTH = os.path.dirname(HERE)
ROOT = os.path.dirname(FORTH)
BENCH = os.path.join(HERE, "bench")
OUT = os.path.join(ROOT, "build", "pkforth", "bench")
RT = os.path.join(ROOT, "tools", "rt850", "rt850")
SNAP = os.path.join(ROOT, "build", "bench.ram")     # booted, USER75FF: 0100-75FF for the program
sys.path.insert(0, os.path.join(ROOT, "tools"))
sys.path.insert(0, HERE)
import runex  # noqa: E402
import f850   # noqa: E402

CLOCK = 8e6


def rt(cmds):
    return subprocess.run([RT, os.path.join(ROOT, "roms")], input="\n".join(cmds) + "\n",
                          capture_output=True, text=True, cwd=os.path.dirname(RT)).stdout


def snapshot():
    if not os.path.exists(SNAP) or os.path.getmtime(SNAP) < os.path.getmtime(f850.BOOTED):
        rt(["load " + f850.BOOTED, "bank 3", "reg hl 7600", "reg de 0100", "call EFDC", "bank 1",
            "save " + SNAP])


def pkforth(name, src, main, opts):
    os.makedirs(OUT, exist_ok=True)
    fs = os.path.join(OUT, name + ".fs")
    asm = os.path.join(OUT, name + ".asm")
    open(fs, "w").write(src + "\n: MAIN %s ;\n" % main)
    r = subprocess.run([os.path.join(FORTH, "pkforth"), *opts, fs, "-o", asm], capture_output=True, text=True)
    if r.returncode:
        sys.exit(r.stderr)
    b = runex.assemble(asm)
    out = rt(["load " + SNAP, "loadbin 0100 " + os.path.abspath(b), "call 0100 7FFFFFFF", "screen"])
    m = re.search(r"call 0100: (\w+) states=(\d+)", out)
    if m.group(1) != "returned":
        sys.exit("%s: the program did not return (%s)" % (name, m.group(1)))
    screen = [l.strip("|").strip() for l in out.split("\n") if l.startswith("|")]
    return int(m.group(2)), os.path.getsize(b), screen


def states(log):
    return sum(int(m) for l in log for m in re.findall(r"states=(\d+)", l))


def main():
    args = sys.argv[1:]
    names = [a for a in args if not a.startswith("-")] or \
        sorted(f[:-3] for f in os.listdir(BENCH) if f.endswith(".fs"))
    use_f850 = "--no-f850" not in args
    opts = os.environ.get("PKFORTH_OPTS", "").split()
    subprocess.run(["make", "-s", "-C", FORTH, "pkforth"], check=True)
    snapshot()
    print("%-10s %12s %12s %8s %8s %6s" % ("", "Forth850", "pkforth", "", "", "pkforth"))
    print("%-10s %12s %12s %8s %8s %6s" % ("benchmark", "T-states", "T-states", "seconds", "speed", "bytes"))
    bad = 0
    for nm in names:
        src = open(os.path.join(BENCH, nm + ".fs")).read()
        want = re.search(r"\\ expect (-?\d+)", src).group(1)
        t0, _, _ = pkforth(nm, src, "", opts)
        t1, size, screen = pkforth(nm, src, "BENCH DROP", opts)
        _, _, screen = pkforth(nm, src, "BENCH .", opts)
        ok = bool(screen) and screen[0].split() == [want]
        tc = t1 - t0
        tf = None
        if use_f850:
            lines = src.split("\n")
            r = f850.run(lines + ["BENCH ."], name="bench")
            ok850 = any(l.split()[-3:-2] == [want] or (" %s " % want) in l for l in r.screen) and not r.caught
            a = states(f850.run(lines, name="bench").log)
            b = states(f850.run(lines + ["BENCH DROP"], name="bench").log)
            tf = b - a
            if not ok850:
                print("  Forth850 did not print %s: %s %s" % (want, r.caught, [l for l in r.screen if l.strip()]))
                bad += 1
        if not ok:
            print("  pkforth printed %s, expected %s" % (screen[:1], want))
            bad += 1
        print("%-10s %12s %12d %8.3f %8s %6d" % (nm, tf if tf else "-", tc, tc / CLOCK,
                                                 "%.1fx" % (tf / tc) if tf else "-", size))
    sys.exit(1 if bad else 0)


if __name__ == "__main__":
    main()
