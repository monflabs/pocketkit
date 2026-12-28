#!/usr/bin/env python3
"""Benchmarks: the programs in tests/bench/, timed on one of pkforth's machines (z80sim by default).

    python3 pkforth/tests/bench.py                 # all of tests/bench/*.fs
    python3 pkforth/tests/bench.py nqueens fib     # some of them
    python3 pkforth/tests/bench.py --target m68k   # on another of pkforth's machines
    PKFORTH_OPTS="--size" python3 pkforth/tests/bench.py

Each benchmark defines BENCH ( -- n ) and has an "\\ expect n" line; the program must
print that n. A wider cell may give another n: "\\ expect cells=24,32 n" (run_tests.py's
qualifiers) is then the n for those cells. The time of one BENCH is the difference between a run that calls it and a
run that does not, so start-up and output are not counted. Each machine counts time in its
own processor's units (T-states, bus cycles or clock cycles: tools/*sim), so only numbers of
one machine compare. Seconds are for 8 million of them a second (the PC-G850VS's Z80 clock).

As a module: main(machine, baseline) times on another machine and adds a column for
another system: baseline(name, source) returns its T-states (Sharp-PC-G850VS/forth/bench.py compares
with Forth850 on rt850 this way).
"""
import os, re, subprocess, sys

HERE = os.path.dirname(os.path.abspath(__file__))
FORTH = os.path.dirname(HERE)
BENCH = os.path.join(HERE, "bench")
OUT = os.path.join(FORTH, "build", "bench")
sys.path.insert(0, HERE)
import machine  # noqa: E402
import run_tests  # noqa: E402

CLOCK = 8e6


def compile_run(m, name, src, main, opts, out):
    os.makedirs(out, exist_ok=True)
    fs = os.path.join(out, name + ".fs")
    asm = os.path.join(out, name + ".asm")
    open(fs, "w").write(src + "\n: MAIN %s ;\n" % main)
    r = subprocess.run([machine.PKFORTH, *m.options, *opts, fs, "-o", asm],
                       capture_output=True, text=True)
    if r.returncode:
        sys.exit(r.stderr)
    res = m.run(asm, max_states=2000000000)
    if res.status != "returned":
        sys.exit("%s: the program did not return (%s)" % (name, res.status))
    return res


def expected(src, m):
    """The n the benchmark src must print on machine m: its expect line for m's cells."""
    plain = want = None
    for v in re.findall(r"^\\ expect (.*?)\s*$", src, re.M):
        applies, qual, n = run_tests.qualified(v, m)
        if not qual:
            plain = n
        elif applies:
            want = n
    return want if want is not None else plain


def main(m=None, baseline=None, baseline_name="", out=None):
    args = sys.argv[1:]
    if "--target" in args:
        k = args.index("--target")
        m = m or machine.for_target(args[k + 1])
        del args[k:k + 2]
    m = m or machine.Z80Sim()
    names = [a for a in args if not a.startswith("-")] or \
        sorted(f[:-3] for f in os.listdir(BENCH) if f.endswith(".fs"))
    opts = os.environ.get("PKFORTH_OPTS", "").split()
    machine.build.ensure_pkforth()
    out = out or os.path.join(OUT, m.target)
    print("pkforth --target %s on %s%s" % (m.target, m.name, ", against " + baseline_name if baseline else ""))
    print("%-10s %12s %12s %8s %8s %6s" % ("", baseline_name[:12], "pkforth", "", "", "pkforth"))
    print("%-10s %12s %12s %8s %8s %6s" % ("benchmark", "T-states" if baseline else "", "time", "seconds",
                                           "speed" if baseline else "", "bytes"))
    bad = 0
    for nm in names:
        src = open(os.path.join(BENCH, nm + ".fs")).read()
        want = expected(src, m)
        t0 = compile_run(m, nm, src, "", opts, out).states
        r1 = compile_run(m, nm, src, "BENCH DROP", opts, out)
        r2 = compile_run(m, nm, src, "BENCH .", opts, out)
        got = " ".join(r2.lines).split()
        if got[:1] != [want]:
            print("  pkforth printed %s, expected %s" % (got[:1], want))
            bad += 1
        tc = r1.states - t0
        tb = baseline(nm, src) if baseline else None
        print("%-10s %12s %12d %8.3f %8s %6d" % (nm, tb if tb else "", tc, tc / CLOCK,
                                                 "%.1fx" % (tb / tc) if tb else "", r1.size))
    return bad == 0


if __name__ == "__main__":
    sys.exit(0 if main() else 1)
