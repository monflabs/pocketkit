#!/usr/bin/env python3
"""Check pkforth's soft float (src/fmath.c) against the host's IEEE 754 single precision, and
its double precision (f64_add()..., the 68000's --float f64) against the host's doubles.

    python3 pkforth/tests/fmath/fmath_check.py [N] [SEED]

fmath.c computes floats for the compiler: the literals, the constants it folds, and the
evaluator (pkforth --run), whose results the float runtimes of every processor must give
too (tests/ffuzz.py). fmath_check.c gives it N random operands of every kind (default
300000) for every operation and compares the bits with the host's own floats.
A host without single-precision arithmetic or subnormal numbers skips the check.
Then fscale_check.c gives f32_scale10() (F.SCALE, REPRESENT's primitive) N / 10 operands, whose
results are compared with Python's exact fractions (fscale() of tests/fops.py, which checks the
runtimes against the same).
"""
import os, random, subprocess, sys

HERE = os.path.dirname(os.path.abspath(__file__))
FORTH = os.path.dirname(os.path.dirname(HERE))
sys.path.insert(0, FORTH)
import build  # noqa: E402   pkforth/build.py: the C compiler
sys.path.insert(0, os.path.dirname(HERE))
import fops  # noqa: E402


def fscale_check(out, n, seed):
    srcs = [os.path.join(HERE, "fscale_check.c"), os.path.join(FORTH, "src", "fmath.c")]
    exe = build.exe(os.path.join(out, "fscale_check"))
    if build.stale(exe, srcs + [os.path.join(FORTH, "src", "fmath.h")]):
        build.compile(os.path.join(out, "fscale_check"), srcs, includes=[os.path.join(FORTH, "src")], libs=["-lm"])
    rnd = random.Random(seed)
    cases = []
    for _ in range(n):
        a = fops.any_float(rnd)
        e10 = round(((a >> 23 & 255) - 127) * 0.30103)
        k = rnd.random()
        cases.append((a, 8 - e10 + rnd.randint(-2, 2) if k < 0.7 else rnd.randint(-70, 70) if k < 0.97 else
                      rnd.choice([-1000, 1000, -65, 65, -64, 64])))
    r = subprocess.run([exe], input="".join("%x %d\n" % c for c in cases), capture_output=True, text=True)
    bad = 0
    for (a, k), line in zip(cases, r.stdout.splitlines()):
        want = "%d %d" % fops.fscale(a, k)
        if line != want:
            bad += 1
            if bad <= 10:
                print("f32_scale10(%08X, %d): %s, want %s" % (a, k, line, want))
    bad += abs(len(r.stdout.splitlines()) - n)
    print("%s %d f32_scale10() operands: %d differ from Python's exact fractions" % ("ok   " if not bad else "FAIL ", n, bad))
    return 1 if bad else 0


def main():
    args = sys.argv[1:]
    out = os.path.join(FORTH, "build", "fmath")
    os.makedirs(out, exist_ok=True)
    srcs = [os.path.join(HERE, "fmath_check.c"), os.path.join(FORTH, "src", "fmath.c")]
    exe = build.exe(os.path.join(out, "fmath_check"))
    if build.stale(exe, srcs + [os.path.join(FORTH, "src", "fmath.h")]):
        build.compile(os.path.join(out, "fmath_check"), srcs, includes=[os.path.join(FORTH, "src")], libs=["-lm"])
    r = subprocess.run([exe] + (args or ["300000"]), capture_output=True, text=True)
    if r.returncode == 3:
        print("skip  " + (r.stdout + r.stderr).strip())
        status = 0
    else:
        sys.stdout.write(r.stdout + r.stderr)
        status = r.returncode
    n = int(args[0]) if args else 300000
    return fscale_check(out, max(n // 10, 100), int(args[1]) if len(args) > 1 else 1) or status


if __name__ == "__main__":
    sys.exit(main())
