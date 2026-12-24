#!/usr/bin/env python3
"""Check pkforth's soft float (src/fmath.c) against the host's IEEE 754 single precision.

    python3 pkforth/tests/fmath/fmath_check.py [N] [SEED]

fmath.c computes floats for the compiler: the literals, the constants it folds, and the
evaluator (pkforth --run), whose results the float runtimes of every processor must give
too (tests/ffuzz.py). fmath_check.c gives it N random operands of every kind (default
300000) for every operation and compares the bits with the host's own floats.
A host without single-precision arithmetic or subnormal numbers skips the check.
"""
import os, subprocess, sys

HERE = os.path.dirname(os.path.abspath(__file__))
FORTH = os.path.dirname(os.path.dirname(HERE))
sys.path.insert(0, FORTH)
import build  # noqa: E402   pkforth/build.py: the C compiler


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
        return 0
    sys.stdout.write(r.stdout + r.stderr)
    return r.returncode


if __name__ == "__main__":
    sys.exit(main())
