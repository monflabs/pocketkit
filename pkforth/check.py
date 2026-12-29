#!/usr/bin/env python3
"""Run pkforth's tests, on its own emulators (z80sim for --target z80, ez80sim for --target
ez80 and ti84ce, m68ksim for --target m68k and ti92p, lh5801sim for --target lh5801 and
pc1500, m6502sim for --target 6502 and c64, m6809sim for --target 6809, i86sim for --target 8086
and dos, hd61700sim for --target hd61700, z1sim for --target fx890p and z1gr and vxsim for fx870p and vx4, where the ROM images are), and in its compile-time evaluator with
other cell sizes (--cpu eval24, eval32).

    python3 pkforth/check.py            # every test: test files, fuzzer, Forth 2012 suite
                                        # with and without the optimiser, benchmarks,
                                        # the same output with char signed and unsigned,
                                        # ez80sim against CEmu's eZ80 core (downloaded),
                                        # and the quick tests again on a build with
                                        # AddressSanitizer and UndefinedBehaviorSanitizer
    python3 pkforth/check.py --quick    # the test files and the documentation's examples only

Works the same on macOS, Linux and Windows: pkforth and the emulators are built first with any
C compiler (build.py; lh5801sim is C++, built by the same compiler). Needs Python 3 and a C
compiler: pkforth assembles its programs itself. z88dk, when installed, is the reference
that tests/asm_check.py compares the Z80 and eZ80 bytes with.
"""
import os, subprocess, sys, time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import build  # noqa: E402
sys.path.insert(1, os.path.join(HERE, "tests"))
import machine  # noqa: E402

NEED_ROM = ("pc1500-a01", "pc1500-a03", "pc1500-a04", "fx890p", "z1gr", "fx870p", "vx4", "vx4-40k")       # the targets tested under their machine's ROM, where there is one (tests/machine.py)

# the test files also run on the eZ80, the 68000, the LH5801, the 6502, the 6809, the 8086 family
# (both levels, both memory models: tests/machine.py) and in the evaluator with 24- and 32-bit cells
# (--cpu), and so does the Forth 2012 suite in the full run
QUICK = [["tests/run_tests.py"], ["tests/run_tests.py", "--target", "ez80"], ["tests/run_tests.py", "--target", "ti84ce"],
         ["tests/run_tests.py", "--target", "m68k"], ["tests/run_tests.py", "--target", "ti92p"],
         ["tests/run_tests.py", "--target", "lh5801"], ["tests/run_tests.py", "--target", "pc1500"],
         ["tests/pc1500.py", "a01", "4"], ["tests/pc1500.py", "a03", "4"], ["tests/pc1500.py", "a04", "4"],
         ["tests/run_tests.py", "--target", "pc1500-a04", "--float", "bcd", "float"], ["tests/run_tests.py", "--target", "pc1500-a04"],
         ["tests/run_tests.py", "--target", "6502"], ["tests/run_tests.py", "--target", "c64"],
         ["tests/run_tests.py", "--target", "6809"],
         ["tests/run_tests.py", "--target", "8086"], ["tests/run_tests.py", "--target", "8086-small"],
         ["tests/run_tests.py", "--target", "80186"], ["tests/run_tests.py", "--target", "80186-small"],
         ["tests/run_tests.py", "--target", "dos"], ["tests/z1.py"],
         ["tests/run_tests.py", "--target", "fx890p"], ["tests/run_tests.py", "--target", "z1gr"],
         ["tests/run_tests.py", "--target", "hd61700"], ["tests/vx.py"],
         ["tests/run_tests.py", "--target", "fx870p"], ["tests/run_tests.py", "--target", "vx4"], ["tests/run_tests.py", "--target", "vx4-40k"],
         ["tests/run_tests.py", "--cpu", "eval24"], ["tests/run_tests.py", "--cpu", "eval32"],
         ["tests/run_tests.py", "--float", "f32-stack"], ["tests/run_tests.py", "--float", "f32-stack", "--target", "m68k"],
         ["tests/run_tests.py", "--float", "f64"], ["tests/run_tests.py", "--float", "f64-stack", "--target", "lh5801"],
         ["tests/run_tests.py", "--float", "f64", "--target", "6502"], ["tests/run_tests.py", "--float", "f64", "--target", "6809"],
         ["tests/run_tests.py", "--float", "f64", "--target", "8086-small"],
         ["tests/run_tests.py", "--float", "f32-stack", "--target", "80186"],
         ["tests/run_tests.py", "--float", "f64", "--cpu", "eval24", "float"],
         ["tests/linking.py"], ["tests/include.py"], ["tests/playground_keys.py"], ["tests/io_reads.py"], ["tests/comments.py"], ["tests/asm_check.py"], ["tests/long_text.py"], ["tests/doc_examples.py"], ["tests/fmath/fmath_check.py"], ["tests/fconv.py"],
         ["tests/fops.py", "200"], ["tests/fops.py", "200", "1", "--target", "m68k"],
         ["tests/fops.py", "200", "1", "--target", "ez80"], ["tests/fops.py", "100", "1", "--target", "lh5801"],
         ["tests/fops.py", "100", "1", "--target", "6502"], ["tests/f64ops.py", "100", "1", "--target", "6502"],
         ["tests/fops.py", "100", "1", "--target", "6809"], ["tests/f64ops.py", "100", "1", "--target", "6809"],
         ["tests/f64ops.py", "100", "1"], ["tests/f64ops.py", "100", "1", "--target", "m68k"],
         ["tests/f64ops.py", "100", "1", "--cpu", "eval24"],
         ["tests/fops.py", "100", "1", "--stack"], ["tests/fops.py", "100", "1", "--target", "lh5801", "--stack"],
         ["tests/fops.py", "200", "1", "--target", "8086"], ["tests/f64ops.py", "100", "1", "--target", "80186-small"],
         ["tests/run_tests.py", "--float", "f64", "--target", "hd61700"],
         ["tests/run_tests.py", "--float", "f32-stack", "--target", "hd61700"],
         ["tests/fops.py", "200", "1", "--target", "hd61700"]]
FULL = QUICK + [["tests/fuzz.py", "300", "1"], ["tests/fuzz.py", "300", "1", "--target", "ez80"],
                ["tests/fuzz.py", "300", "1", "--target", "m68k"], ["tests/fuzz.py", "300", "1", "--target", "lh5801"],
                ["tests/fuzz.py", "300", "1", "--target", "6502"], ["tests/fuzz.py", "100", "2", "--target", "c64"],
                ["tests/fuzz.py", "300", "1", "--target", "6809"], ["tests/fuzz.py", "300", "2", "--target", "6809", "--size"],
                ["tests/fuzz.py", "300", "1", "--target", "8086"], ["tests/fuzz.py", "300", "2", "--target", "80186-small"],
                ["tests/ffuzz.py", "100", "1", "--target", "8086-small"], ["tests/ffuzz.py", "100", "2", "--target", "80186"],
                ["tests/fops.py", "400", "2", "--target", "80186-small"], ["tests/fops.py", "300", "2", "--target", "8086-small", "--stack"],
                ["tests/fconv.py", "300", "2", "--target", "8086"], ["tests/fconv.py", "300", "3", "--target", "80186-small"],
                ["tests/f64ops.py", "400", "2", "--target", "8086"], ["tests/f64ops.py", "100", "2", "--target", "80186", "--stack"],
                ["tests/suite.py", "--target", "8086"], ["tests/suite.py", "--target", "8086-small"],
                ["tests/suite.py", "--target", "80186"], ["tests/suite.py", "--target", "80186-small"],
                ["tests/run_tests.py", "--float", "f64", "--target", "80186"],
                ["tests/run_tests.py", "--float", "f64-stack", "--target", "8086"],
                ["tests/run_tests.py", "--float", "f32-stack", "--target", "8086-small"],
                ["tests/ffuzz.py", "100", "1"], ["tests/ffuzz.py", "100", "1", "--target", "m68k"],
                ["tests/ffuzz.py", "100", "1", "--target", "ez80"], ["tests/ffuzz.py", "30", "1", "--target", "ti84ce"],
                ["tests/ffuzz.py", "100", "1", "--target", "lh5801"], ["tests/ffuzz.py", "100", "1", "--target", "6502"],
                ["tests/ffuzz.py", "100", "1", "--target", "6809"], ["tests/ffuzz.py", "100", "2", "--target", "6809", "--size"],
                ["tests/fops.py", "400", "2"], ["tests/fops.py", "400", "2", "--target", "m68k"],
                ["tests/fops.py", "400", "2", "--target", "ez80"], ["tests/fops.py", "400", "2", "--target", "lh5801"],
                ["tests/fops.py", "400", "2", "--target", "6502"], ["tests/fops.py", "300", "2", "--target", "6502", "--stack"],
                ["tests/fops.py", "400", "2", "--target", "6809"], ["tests/fops.py", "300", "2", "--target", "6809", "--stack"],
                ["tests/fconv.py", "300", "2", "--target", "z80"], ["tests/fconv.py", "300", "2", "--target", "m68k"],
                ["tests/fconv.py", "300", "2", "--target", "ez80"], ["tests/fconv.py", "300", "2", "--target", "lh5801"],
                ["tests/fconv.py", "150", "2", "--target", "6502"], ["tests/fconv.py", "150", "3", "--target", "6502"],
                ["tests/fconv.py", "300", "2", "--target", "6809"],
                ["tests/suite.py"], ["tests/suite.py", "--no-opt"], ["tests/suite.py", "--target", "ez80"],
                ["tests/suite.py", "--target", "m68k"], ["tests/suite.py", "--target", "ti92p"],
                ["tests/suite.py", "--target", "lh5801"], ["tests/suite.py", "--target", "pc1500"],
                ["tests/suite.py", "--target", "6502"], ["tests/suite.py", "--target", "c64"],
                ["tests/suite.py", "--target", "6809"], ["tests/suite.py", "--target", "6809", "--no-opt"],
                ["tests/suite.py", "--cpu", "eval24"], ["tests/suite.py", "--cpu", "eval32"],
                ["tests/run_tests.py", "--float", "f32-stack", "--target", "ez80"],
                ["tests/run_tests.py", "--float", "f32-stack", "--target", "lh5801"],
                ["tests/run_tests.py", "--float", "f32-stack", "--cpu", "eval32"],
                ["tests/run_tests.py", "--float", "f64-stack"], ["tests/run_tests.py", "--float", "f64", "--target", "ez80"],
                ["tests/run_tests.py", "--float", "f64", "--target", "m68k"],
                ["tests/run_tests.py", "--float", "f64", "--target", "lh5801"],
                ["tests/run_tests.py", "--float", "f32-stack", "--target", "6502"],
                ["tests/run_tests.py", "--float", "f64-stack", "--target", "6502"],
                ["tests/run_tests.py", "--float", "f32-stack", "--target", "6809"], ["tests/run_tests.py", "--float", "f64-stack", "--target", "6809"],
                ["tests/run_tests.py", "--float", "f64", "--target", "c64"],
                ["tests/run_tests.py", "--float", "f64-stack", "--target", "ez80"],
                ["tests/run_tests.py", "--float", "f64-stack", "--target", "m68k"],
                ["tests/run_tests.py", "--float", "f64", "--cpu", "eval32"],
                ["tests/f64ops.py", "1000", "2"], ["tests/f64ops.py", "400", "2", "--target", "ez80"],
                ["tests/f64ops.py", "400", "2", "--target", "m68k"], ["tests/f64ops.py", "400", "2", "--target", "lh5801"],
                ["tests/f64ops.py", "400", "2", "--target", "6502"], ["tests/f64ops.py", "100", "2", "--target", "6502", "--stack"],
                ["tests/f64ops.py", "400", "2", "--target", "6809"], ["tests/f64ops.py", "100", "2", "--target", "6809", "--stack"],
                ["tests/f64ops.py", "300", "3", "--cpu", "eval32"], ["tests/f64ops.py", "300", "12", "--target", "ti92p"],
                ["tests/fops.py", "300", "2", "--target", "ez80", "--stack"],
                ["tests/fops.py", "300", "2", "--target", "m68k", "--stack"],
                ["tests/f64ops.py", "100", "2", "--stack"], ["tests/f64ops.py", "100", "2", "--target", "m68k", "--stack"],
                ["tests/bench.py"], ["tests/bench.py", "--target", "6502"], ["tests/bench.py", "--target", "6809"], ["tests/bench.py", "--target", "8086"],
                ["tests/suite.py", "--target", "dos"], ["tests/suite.py", "--target", "fx890p"], ["tests/suite.py", "--target", "z1gr"],
                ["tests/run_tests.py", "--float", "f64-stack", "--target", "fx890p"],
                ["tests/fops.py", "300", "2", "--target", "fx890p"], ["tests/fconv.py", "300", "2", "--target", "fx890p"],
                ["tests/fuzz.py", "600", "1", "--target", "hd61700"], ["tests/ffuzz.py", "200", "1", "--target", "hd61700"],
                ["tests/fops.py", "400", "2", "--target", "hd61700"], ["tests/fops.py", "300", "2", "--target", "hd61700", "--stack"],
                ["tests/fconv.py", "300", "2", "--target", "hd61700"], ["tests/f64ops.py", "300", "2", "--target", "hd61700"],
                ["tests/suite.py", "--target", "hd61700"], ["tests/run_tests.py", "--float", "f64-stack", "--target", "hd61700"],
                ["tests/bench.py", "--target", "hd61700"], ["tests/suite.py", "--target", "fx870p"],
                ["tests/run_tests.py", "--float", "f64-stack", "--target", "fx870p"],
                ["tests/fops.py", "300", "2", "--target", "fx870p"], ["tests/fuzz.py", "100", "2", "--target", "fx870p"],
                ["tests/portable.py"], ["tests/sanitize.py"], ["tests/ez80check/ez80check.py"],
                ["tests/i86check/i86check.py"], ["tests/m6809check/m6809check.py"]]


def run_steps(base, steps):
    """Run each step (a Python script and its arguments, relative to base); True if all pass."""
    failed = []
    for step in steps:
        if any(w in NEED_ROM and not machine.MACHINES[w].available() for w in step):
            print("\n==== skipped, no ROM image: " + " ".join(step), flush=True)
            continue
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
    build.ensure_lh5801sim()
    build.ensure_m6502sim()
    build.ensure_m6809sim()
    build.ensure_i86sim()
    build.ensure_z1sim()
    build.ensure_hd61700sim()
    build.ensure_vxsim()
    return run_steps(HERE, QUICK if quick else FULL)


if __name__ == "__main__":
    failed = main("--quick" in sys.argv)
    print("\npkforth: " + ("all passed" if not failed else "FAILED: " + "; ".join(failed)))
    sys.exit(1 if failed else 0)
