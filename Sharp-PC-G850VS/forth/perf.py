#!/usr/bin/env python3
"""Time and memory of pkforth's benchmarks on the PC-G850VS (rt850), against Forth850, with
pkforth's default options, --size and --no-opt. Prints the Markdown tables of
docs/pkforth/platforms/g850-performance.md.

    python3 Sharp-PC-G850VS/forth/perf.py                 # all of pkforth/tests/bench/*.fs
    python3 Sharp-PC-G850VS/forth/perf.py nqueens fib     # some of them

Time: T-states of one BENCH (a run that calls it minus a run that does not), at 8 MHz.
Memory:
  Forth850   its system image (ext/forth850/forth850-full.bin), plus the dictionary space the
             source takes (HERE after loading it, minus HERE with an empty source)
  pkforth    the program file (code, data, the runtime routines it uses), and the USER area
             it needs: the file plus --dstack (256) and, if it has a memory return stack
             (rt_rp), --rstack (128), and if it uses BASIC's numbers (rt_bp), --bstack (16 x 8)
"""
import os, re, sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import rt850machine as rm  # noqa: E402
import f850  # noqa: E402

CONFIGS = [("default", []), ("--size", ["--size"]), ("--no-opt", ["--no-opt"])]
DSTACK, RSTACK, BSTACK = 256, 128, 16 * 8
F850_IMAGE = os.path.getsize(os.path.join(HERE, "ext", "forth850", "forth850-full.bin"))


def states(log):
    return sum(int(m) for line in log for m in re.findall(r"states=(\d+)", line))


def forth850(src):
    lines = src.split("\n")
    a = f850.run(lines, name="perf")
    b = f850.run(lines + ["BENCH DROP"], name="perf")
    empty = f850.run([], name="perf")
    return states(b.log) - states(a.log), a.here - empty.here


def pkforth(bench, m, nm, src, opts, out):
    t0 = bench.compile_run(m, nm, src, "", opts, out).states
    r = bench.compile_run(m, nm, src, "BENCH DROP", opts, out)
    asm = open(os.path.join(out, nm + ".asm")).read()
    user = r.size + DSTACK + (RSTACK if re.search(r"^rt_rp:", asm, re.M) else 0) \
        + (BSTACK if re.search(r"^rt_bp:", asm, re.M) else 0)
    return r.states - t0, r.size, user


def main():
    bench = rm.pkforth_module("bench")
    rm.machine.build.ensure_pkforth()
    m = rm.RT850(big=True)
    out = os.path.join(rm.OUT, "perf")
    names = [a for a in sys.argv[1:] if not a.startswith("-")] or \
        sorted(f[:-3] for f in os.listdir(bench.BENCH) if f.endswith(".fs"))
    rows = []
    for nm in names:
        src = open(os.path.join(bench.BENCH, nm + ".fs")).read()
        f_t, f_dict = forth850(src)
        pk = {c: pkforth(bench, m, nm, src, o, out) for c, o in CONFIGS}
        rows.append((nm, f_t, f_dict, pk))

    print("Time (T-states of one BENCH; seconds at 8 MHz; speed-up over Forth850):\n")
    print("| Benchmark | Forth850 | " + " | ".join("pkforth %s" % c for c, _ in CONFIGS) + " |")
    print("|---|---|" + "---|" * len(CONFIGS))
    for nm, f_t, _, pk in rows:
        cells = ["%d (%.3f s, %.1f×)" % (pk[c][0], pk[c][0] / 8e6, f_t / pk[c][0]) for c, _ in CONFIGS]
        print("| `%s` | %d (%.3f s) | %s |" % (nm, f_t, f_t / 8e6, " | ".join(cells)))

    print("\nMemory (bytes):\n")
    print("| Benchmark | Forth850 dictionary | Forth850 with its system | "
          + " | ".join("pkforth %s file / USER area" % c for c, _ in CONFIGS) + " |")
    print("|---|---|---|" + "---|" * len(CONFIGS))
    for nm, _, f_dict, pk in rows:
        cells = ["%d / %d" % (pk[c][1], pk[c][2]) for c, _ in CONFIGS]
        print("| `%s` | %d | %d | %s |" % (nm, f_dict, F850_IMAGE + f_dict, " | ".join(cells)))
    print("\nForth850's system image: %d bytes." % F850_IMAGE)
    return True


if __name__ == "__main__":
    sys.exit(0 if main() else 1)
