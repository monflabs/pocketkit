#!/usr/bin/env python3
"""Run pkforth's tests, on its own emulators (z80sim for --target z80, ez80sim for --target
ez80 and ti84ce, m68ksim for --target m68k and ti92p), and in its compile-time evaluator with
other cell sizes (--cpu eval24, eval32).

    python3 pkforth/check.py            # every test: test files, fuzzer, Forth 2012 suite
                                        # with and without the optimiser, benchmarks,
                                        # the same output with char signed and unsigned
    python3 pkforth/check.py --quick    # the test files and the documentation's examples only

Works the same on macOS, Linux and Windows: pkforth and the emulators are built first with any
C compiler (build.py). Needs Python 3, a C compiler and z88dk (the 68000's assembler is
pkforth's own, tools/asm68k.py).
"""
import os, subprocess, sys, time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import build  # noqa: E402

# the test files also run on the eZ80, the 68000 and in the evaluator with 24- and 32-bit cells
# (--cpu), and so does the Forth 2012 suite in the full run
QUICK = [["tests/run_tests.py"], ["tests/run_tests.py", "--target", "ez80"], ["tests/run_tests.py", "--target", "ti84ce"],
         ["tests/run_tests.py", "--target", "m68k"], ["tests/run_tests.py", "--target", "ti92p"],
         ["tests/run_tests.py", "--cpu", "eval24"], ["tests/run_tests.py", "--cpu", "eval32"],
         ["tests/linking.py"], ["tests/doc_examples.py"], ["tools/fmath.py", "--check"]]
FULL = QUICK + [["tests/fuzz.py", "300", "1"], ["tests/fuzz.py", "300", "1", "--target", "ez80"],
                ["tests/fuzz.py", "300", "1", "--target", "m68k"], ["tests/ffuzz.py", "100", "1"],
                ["tests/suite.py"], ["tests/suite.py", "--no-opt"], ["tests/suite.py", "--target", "ez80"],
                ["tests/suite.py", "--target", "m68k"], ["tests/suite.py", "--target", "ti92p"],
                ["tests/suite.py", "--cpu", "eval24"], ["tests/suite.py", "--cpu", "eval32"],
                ["tests/bench.py"], ["tests/portable.py"]]


def run_steps(base, steps):
    """Run each step (a Python script and its arguments, relative to base); True if all pass."""
    failed = []
    for step in steps:
        print("\n==== " + " ".join(step), flush=True)
        t = time.time()
        r = subprocess.run([sys.executable, os.path.join(base, step[0])] + step[1:])
        print("==== %s (%.0f s)" % ("ok" if r.returncode == 0 else "FAILED", time.time() - t), flush=True)
        if r.returncode:
            failed.append(" ".join(step))
    return failed


def main(quick=False):
    build.ensure_pkforth()
    build.ensure_z80sim()
    build.ensure_ez80sim()
    build.ensure_m68ksim()
    return run_steps(HERE, QUICK if quick else FULL)


if __name__ == "__main__":
    failed = main("--quick" in sys.argv)
    print("\npkforth: " + ("all passed" if not failed else "FAILED: " + "; ".join(failed)))
    sys.exit(1 if failed else 0)
