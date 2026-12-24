#!/usr/bin/env python3
"""Differential fuzzing of the floating-point words: random float operations are run in the
compiler's evaluator (pkforth --run) and as compiled code on a machine (z80sim by default),
and their results, stored at PAD, must be identical.

    python3 pkforth/tests/ffuzz.py [count] [seed] [--target ez80]

Each operation is compiled twice: with literal operands ("1.5E 2E F+"), which the optimiser
computes at compile time, and with its operands in variables ("V3 2@ V4 2@ F+"), computed by
the program. Every result is stored by REC: the exception code (CATCH), then the result as
two cells. The compiler computes with src/fmath.c (checked against the host's IEEE arithmetic
by tests/fmath/fmath_check.py) and the machine with its float runtime (rt/CPU/fmath*.asm): both
are IEEE 754 binary32, so they must agree to the bit, infinities, NaN and -0 included.
>FLOAT and REPRESENT are the prelude's, on both (tests/fconv.py checks their digits). As a
module, main(machine, check) runs the same programs on another machine, and check can
compare them with a third engine.
"""
import os, random, sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import machine  # noqa: E402
import fuzz  # noqa: E402   run_case: evaluator, then check, then the machine

OUT = os.path.join(os.path.dirname(HERE), "build", "ffuzz")
NRES = 120          # result cells at PAD

SPECIAL = ["0E", "1E", "-1E", "0.5E", "2.5E", "-2.5E", "3.5E", "1E10", "65535E", "32767.5E", "-32768E",
           "-32768.5E", "2147483647E", "-2147483648E", "2147483648E", "3.4E38", "-3.4E38", "1.17549435E-38",
           "1.2E-38", "9.999999E-1", "0.1E", "1E-1", "123456789E", "8388607E", "8388608.5E", "16777217E",
           "1E38", "1E-38", "4.9999999E-1", "5E-1", "-0.5E", "1E7", "9999999E", "9999999.5E",
           "1E 0E F/", "-1E 0E F/", "0E 0E F/", "0E FNEGATE", "1.4E-45", "-1E-40", "1.1754942E-38", "3.4028235E38",
           "1E-44 1E10 F*", "8.5E 0E F/ FNEGATE", "2.5E-45", "-1.5E-45"]
BIN = ["F+", "F-", "F*", "F/"]
UN = ["FTRUNC", "FLOOR", "FROUND", "FNEGATE", "FABS", "F>D", "F>S S>D", "F0= S>D", "F0< S>D"]
CMP = ["F< S>D", "F= S>D", "FMAX", "FMIN"]
STRINGS = ["1.5", "1E", "1e5", "-2.5e-3", "+1E+2", "E5", ".5E1", "1.E3", "abc", "", "-", "1E-", "1E+", "1.5E3x",
           " 1E", "1E ", "12345678901234567890E-10", "0.000001E", "1E39", "1E-46", "-0E", "00001.50000E0", "1.5D3",
           "3.4028235E38", "3.4028236E38", "1.1754942E-38", "7", "-7.25", "E", ".", "1..5E", "1E1E1",
           "inf", "nan", "-0", "7E-46", "7.1E-46", "1E-45", "1.17549435E-38", "123456789123456789", "0.1",
           "9.99999999E-1", "16777217", "33554435"]


def flit(rnd):
    """A float literal that both atof's accept without overflow."""
    if rnd.random() < 0.25:
        return rnd.choice(SPECIAL)
    nd = rnd.randint(1, 10)
    digits = str(rnd.randint(1, 9)) + "".join(rnd.choice("0123456789") for _ in range(nd - 1))
    dot = rnd.randint(0, nd)
    frac = nd - dot
    if dot < nd and rnd.random() < 0.6:
        m = digits[:dot] + "." + digits[dot:]
    else:
        m, frac = digits, 0
    mag = (dot if frac else nd) - 1                         # log10 of the mantissa
    e = rnd.randint(-36 - mag, 36 - mag) if rnd.random() < 0.9 else rnd.randint(-44 - mag, -37 - mag)
    es = "E" if rnd.random() < 0.8 else "e"
    ex = ("+" + str(e) if e >= 0 and rnd.random() < 0.2 else str(e)) if rnd.random() < 0.9 or e else ""
    return ("-" if rnd.random() < 0.4 else "") + m + es + ex


def dlit(rnd):
    return "%d." % rnd.choice([0, 1, -1, rnd.randint(-2 ** 31, 2 ** 31 - 1), rnd.randint(-99999, 99999),
                               2 ** 24 + 1, -(2 ** 24) - 3, 2 ** 31 - 1, -2 ** 31])


def gen_program(rnd, cb=2):
    """Source with MAIN storing records at PAD (each: code, then 2 cells, then digits, of cells of
    cb bytes: every record starts on a cell)."""
    nbytes, rec = NRES * cb, 3 * cb
    head = [": REC ( xt off -- ) PAD + >R CATCH DUP R@ ! IF 0. THEN R> CELL+ 2! ;"]
    init, defs, calls = [], [], []
    state = {"off": 0, "nv": 0, "nt": 0}

    def var(value, cell=False):
        v = "V%d" % state["nv"]
        state["nv"] += 1
        init.append(("VARIABLE %s %s %s !" if cell else "2VARIABLE %s %s %s 2!") % (v, value, v))
        return v + (" @" if cell else " 2@")

    def op(lit_body, var_body, size=0):
        size = rec + -(-size // cb) * cb
        for body in (lit_body, var_body) if var_body else (lit_body,):
            if state["off"] + size > nbytes:
                return False
            t = "T%d" % state["nt"]
            state["nt"] += 1
            defs.append(": %s %s ;" % (t, body.replace("@OFF@", str(state["off"] + rec))))
            calls.append("['] %s %d REC" % (t, state["off"]))
            state["off"] += size
        return True

    while True:
        k = rnd.random()
        if k < 0.35:
            a, b, f = flit(rnd), flit(rnd), rnd.choice(BIN)
            ok = op("%s %s %s" % (a, b, f), "%s %s %s" % (var(a), var(b), f))
        elif k < 0.55:
            a, f = flit(rnd), rnd.choice(UN)
            ok = op("%s %s" % (a, f), "%s %s" % (var(a), f))
        elif k < 0.67:
            a, b, f = flit(rnd), flit(rnd), rnd.choice(CMP)
            if rnd.random() < 0.3:
                b = a
            ok = op("%s %s %s" % (a, b, f), "%s %s %s" % (var(a), var(b), f))
        elif k < 0.74:
            d = dlit(rnd)
            ok = op("%s D>F" % d, "%s D>F" % var(d))
        elif k < 0.79:
            n = str(rnd.randint(-32768, 32767))
            ok = op("%s S>F" % n, "%s S>F" % var(n, cell=True))
        elif k < 0.86:
            s = rnd.choice(STRINGS) if rnd.random() < 0.6 else flit(rnd)
            ok = op('S" %s" >FLOAT 0= IF 1. THEN' % s, None)
        elif k < 0.94:
            a, u = flit(rnd), rnd.randint(1, 12)
            ok = op("%s PAD @OFF@ + %d REPRESENT DROP" % (a, u),
                    "%s PAD @OFF@ + %d REPRESENT DROP" % (var(a), u), size=u)
        else:
            a, b, c = flit(rnd), flit(rnd), flit(rnd)
            f, g = rnd.choice(BIN), rnd.choice(BIN)
            ok = op("%s %s %s %s %s" % (a, b, f, c, g), "%s %s %s %s %s" % (var(a), var(b), f, var(c), g))
        if not ok:
            break
    return "\n".join(head + init + defs + [": MAIN"] + ["  " + c for c in calls] + [";"]) + "\n"


def main(m=None, check=None, out=OUT):
    argv = sys.argv[1:]
    if "--target" in argv:              # on another of pkforth's machines
        i = argv.index("--target")
        m = machine.for_target(argv[i + 1])
        del argv[i:i + 2]
        out = os.path.join(out, m.target)
    m = m or machine.Z80Sim()
    args = [a for a in argv if not a.startswith("--")]
    n = int(args[0]) if len(args) > 0 else 20
    seed = int(args[1]) if len(args) > 1 else 1
    machine.build.ensure_pkforth()
    fuzz.NRES = NRES
    bad = 0
    for i in range(n):
        rnd = random.Random(seed * 100003 + i)
        src = gen_program(rnd, m.cell_bits // 8)
        err = fuzz.run_case(src, i, m, check, out)
        if err:
            bad += 1
            print("case %d: %s\n  source: %s" % (i, err, os.path.join(out, "f%d.fs" % i)))
    print("%d/%d float programs agree (evaluator and %s%s)" % (n - bad, n, m.name,
                                                               check and ", " + getattr(check, "label", "check") or ""))
    return bad == 0


if __name__ == "__main__":
    sys.exit(0 if main() else 1)
