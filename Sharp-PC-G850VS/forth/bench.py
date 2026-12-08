#!/usr/bin/env python3
"""pkforth's benchmarks on the PC-G850VS, against the real Forth850, both on rt850.

    python3 Sharp-PC-G850VS/forth/bench.py                 # all of pkforth/tests/bench/*.fs
    python3 Sharp-PC-G850VS/forth/bench.py nqueens fib     # some of them
    python3 Sharp-PC-G850VS/forth/bench.py --no-f850       # pkforth only

pkforth compiles with --target g850 (with its BREAK checks) and runs from build/bench.ram
(USER area 0100-75FF). Forth850 runs the same source (f850.py); its time for one BENCH is
the difference between a run that calls BENCH and one that does not, as for pkforth.
"""
import os, re, sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import rt850machine as rm  # noqa: E402


def states(log):
    return sum(int(m) for line in log for m in re.findall(r"states=(\d+)", line))


def forth850(name, src):
    import f850
    lines = src.split("\n")
    want = re.search(r"\\ expect (-?\d+)", src).group(1)
    r = f850.run(lines + ["BENCH ."], name="bench")
    if r.caught or not any((" %s " % want) in " %s " % l for l in r.screen):
        print("  Forth850 did not print %s: %s %s" % (want, r.caught, [l for l in r.screen if l.strip()]))
    a = states(f850.run(lines, name="bench").log)
    b = states(f850.run(lines + ["BENCH DROP"], name="bench").log)
    return b - a


def main():
    bench = rm.pkforth_module("bench")
    use = "--no-f850" not in sys.argv
    return bench.main(rm.RT850(big=True), baseline=forth850 if use else None,
                      baseline_name="Forth850" if use else "", out=os.path.join(rm.OUT, "bench"))


if __name__ == "__main__":
    sys.exit(0 if main() else 1)
