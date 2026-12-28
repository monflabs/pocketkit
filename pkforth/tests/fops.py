#!/usr/bin/env python3
"""The float runtime of a machine, operation by operation: random operands, many of them
special (zeros, subnormal numbers, infinities, NaN, the edges of the ranges), run through
F+ F- F* F/ FTRUNC FLOOR FROUND D>F F>D, the comparisons and FMAX FMIN compiled for the machine, and their results compared,
to the bit, with IEEE 754 binary32 as Python computes it (in binary64, then rounded to
binary32: exact for these operations); and F.SCALE, REPRESENT's primitive, with Python's
exact fractions.

    python3 pkforth/tests/fops.py [count] [seed] [--target m68k] [--stack]

With --stack, the same with --float f32-stack: each operand pushed on the float stack, the
word run there (in place, rt/CPU/fstack.asm), the result taken off (F.SCALE is not a float
stack word: it is left out).

The program prints each result's cells in hex. The operands are cells in a table, so every
bit pattern can be one, NaN with any payload included; a NaN result must be 7FC00000.
"""
import math, os, random, struct, subprocess, sys
from fractions import Fraction

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import machine  # noqa: E402

OUT = os.path.join(os.path.dirname(HERE), "build", "fops")
NAN, INF, SIGN = 0x7FC00000, 0x7F800000, 0x80000000
BIN = ["F+", "F-", "F*", "F/"]
UN = ["FTRUNC", "FLOOR", "FROUND", "F>D"]
CMP = ["F<", "F>", "F=", "F<>", "F<=", "F>="]
CMP1 = ["F0<", "F0="]
MM = ["FMAX", "FMIN"]


def any_float(rnd):
    s = rnd.getrandbits(1) << 31
    k = rnd.random()
    if k < 0.1:
        return s | rnd.choice([0, INF, NAN, 0x7F800001, 0x7FFFFFFF, 1, 0x7FFFFF, 0x800000, 0x7F7FFFFF,
                               0x3F800000, 0x3F000000, 0x3FC00000, 0x40200000, 0x4B000000, 0x4AFFFFFF])
    if k < 0.2:
        return s | rnd.getrandbits(23)                                  # subnormal
    if k < 0.4:
        return s | rnd.randint(120, 160) << 23 | rnd.getrandbits(23)   # near the integers
    if k < 0.5:
        return s | rnd.choice([1, 2, 253, 254]) << 23 | rnd.getrandbits(23)
    return rnd.getrandbits(32)


def f(bits):
    return struct.unpack(">f", struct.pack(">I", bits))[0]


def bits(x):
    if math.isnan(x):
        return NAN
    try:
        return struct.unpack(">I", struct.pack(">f", x))[0]
    except OverflowError:                       # rounds to an infinity
        return INF | (SIGN if x < 0 else 0)


def binop(op, a, b):
    x, y = f(a), f(b)
    if op == "F/":
        if y == 0:
            if x == 0 or math.isnan(x):
                return NAN
            return INF | ((a ^ b) & SIGN)
        return bits(x / y)
    return bits(x + y if op == "F+" else x - y if op == "F-" else x * y)


def integral(op, a):
    x = f(a)
    if math.isnan(x):
        return NAN
    if math.isinf(x) or x == 0:
        return a
    n = math.trunc(x) if op == "FTRUNC" else math.floor(x) if op == "FLOOR" else round(x)
    return bits(math.copysign(float(n), x)) if n == 0 else bits(float(n))


def dtof(d):
    """d, an integer, rounded to the nearest float (ties to even)"""
    if d == 0:
        return 0
    s, m = (SIGN, -d) if d < 0 else (0, d)
    sh = max(m.bit_length() - 24, 0)
    q, r = m >> sh, m & ((1 << sh) - 1)
    half = 1 << sh >> 1
    if sh and (r > half or (r == half and q & 1)):
        q += 1
    return bits(math.ldexp(q, sh)) | s


def ftod(a, dbits):
    """F>D: an integer, or None for THROW -11"""
    x = f(a)
    if math.isnan(x) or math.isinf(x):
        return None
    n = math.trunc(x)
    return n if -(1 << (dbits - 1)) <= n < 1 << (dbits - 1) else None


def fscale(a, n):
    """F.SCALE ( r n -- ud flag ): |r| * 10^n rounded to the nearest, ties to even, and whether
    it was rounded up; 2^32 or more gives 2^32-1 and false. The exponent field 255 (an infinity,
    a NaN) is read as the others: what src/fmath.c and the runtimes do"""
    e, m = a >> 23 & 255, a & 0x7FFFFF
    if e:
        m |= 0x800000
    else:
        e = 1
    v = Fraction(m) * Fraction(2) ** (e - 150) * Fraction(10) ** max(-64, min(64, n))
    fl = v.numerator // v.denominator
    fr = v - fl
    q = fl + (fr > Fraction(1, 2) or (fr == Fraction(1, 2) and fl & 1))
    return (2 ** 32 - 1, 0) if q >= 2 ** 32 else (q, int(q > fl))


def gen(rnd, n, cell_bits, ops, stack=False):
    """the program for the operations ops, n of each, and the expected lines"""
    cmask = (1 << cell_bits) - 1
    table, lines, want = [], [], []

    def fcells(v):                              # a float as 2@ wants it: the high cell first
        hi = v >> 16
        return [(hi - 0x10000 if hi & 0x8000 else hi) & cmask, v & 0xFFFF]

    def show(v):
        return "%X %X" % tuple(fcells(v)[::-1])      # the low cell, then the high one

    words = []
    for op in ops:
        start = len(table) // 4
        for _ in range(n):
            if op == "D>F":
                d = rnd.choice([rnd.getrandbits(2 * cell_bits), rnd.getrandbits(rnd.randint(1, 2 * cell_bits)),
                                rnd.randint(-99999, 99999)])
                d = d - (1 << 2 * cell_bits) if d >> (2 * cell_bits - 1) & 1 else d
                if rnd.random() < 0.5:
                    d = -abs(d) if rnd.random() < 0.5 else abs(d)
                d = max(min(d, (1 << 2 * cell_bits - 1) - 1), -(1 << 2 * cell_bits - 1))
                du = d & ((1 << 2 * cell_bits) - 1)
                table += [du >> cell_bits, du & cmask]
                table += [0, 0]
                want.append(show(dtof(d)))
                continue
            a, b = any_float(rnd), any_float(rnd)
            if op in BIN + CMP + MM and rnd.random() < 0.2:
                b = a ^ rnd.choice([0, SIGN, 1, SIGN | 1])
            if op == "F.SCALE":                       # b: n, mostly where REPRESENT takes it
                k = rnd.random()
                e10 = round(((a >> 23 & 255) - 127) * 0.30103)
                nn = (8 - e10 + rnd.randint(-2, 2) if k < 0.7 else rnd.randint(-70, 70) if k < 0.95 else
                      rnd.choice([-1000, 1000, -(1 << cell_bits - 1), (1 << cell_bits - 1) - 1, -65, 65, -64, 64]))
                if rnd.random() < 0.1:                # a half, exactly: ties
                    a = rnd.randint(1, 2 ** 24 - 1) | 1
                    a = bits(float(a) / 2)
                    nn = 0
                table += fcells(a) + [nn & cmask, 0]
                q, up = fscale(a, nn)
                want.append("%X %X %X" % (q & cmask, q >> cell_bits, (-up) & cmask))
                continue
            if op == "F>D" and rnd.random() < 0.5:   # near the double's range
                a = (rnd.getrandbits(1) << 31) | rnd.randint(150, 127 + 2 * cell_bits + 1) << 23 | rnd.getrandbits(23)
            table += fcells(a) + fcells(b)
            if op in CMP + CMP1:
                x, y = f(a), f(b)
                t = {"F<": x < y, "F>": x > y, "F=": x == y, "F<>": not x == y, "F<=": x <= y, "F>=": x >= y,
                     "F0<": x < 0, "F0=": x == 0}[op]
                want.append("%X" % (-t & cmask))
            elif op in MM:
                lt = f(a) < f(b)
                want.append(show(b if lt == (op == "FMAX") else a))
            elif op in BIN:
                want.append(show(binop(op, a, b)))
            elif op == "F>D":
                r = ftod(a, 2 * cell_bits)
                if r is None:
                    want.append("-B")
                else:
                    ru = r & ((1 << 2 * cell_bits) - 1)
                    want.append("%X %X" % (ru & cmask, ru >> cell_bits))
            else:
                want.append(show(integral(op, a)))
        body = {"F>D": "R@ 2@ ['] F>D CATCH ?DUP IF NIP NIP . ELSE SWAP U. U. THEN",
                "F.SCALE": "R@ 2@ R@ 2 CELLS + @ F.SCALE >R SWAP U. U. R> U.",
                "D>F": "R@ 2@ D>F P"}.get(op, "R@ 2@ R@ 2 CELLS + 2@ %s %s" % (op, "U." if op in CMP else "P")
                                          if op in BIN + CMP + MM else "R@ 2@ %s %s" % (op, "U." if op in CMP1 else "P"))
        if stack:                                   # each float through the float stack
            body = {"F>D": "R@ 2@ (>F) ['] F>D CATCH ?DUP IF . ELSE SWAP U. U. THEN",
                    "D>F": "R@ 2@ D>F (F>) P"}.get(op, "R@ 2@ (>F) R@ 2 CELLS + 2@ (>F) %s %s" % (op, "U." if op in CMP else "(F>) P")
                                                   if op in BIN + CMP + MM else
                                                   "R@ 2@ (>F) %s %s" % (op, "U." if op in CMP1 else "(F>) P"))
        words.append(": T%d %X %X DO I 4 * CELLS TAB + >R %s CR R> DROP LOOP ;" % (len(words), start + n, start, body))
    rows = [" ".join("%X ," % c for c in table[i:i + 16]) for i in range(0, len(table), 16)]
    src = ["HEX", "CREATE TAB"] + rows + [": P ( r -- ) SWAP U. U. ;"] + words
    src.append(": MAIN HEX " + " ".join("T%d" % i for i in range(len(words))) + " ;")
    return "\n".join(src) + "\n", want


def main():
    argv = sys.argv[1:]
    target = "z80"
    stack = "--stack" in argv
    argv = [a for a in argv if a != "--stack"]
    if "--target" in argv:
        i = argv.index("--target")
        target = argv[i + 1]
        del argv[i:i + 2]
    m = machine.for_target(target)
    n = int(argv[0]) if argv else 100
    seed = int(argv[1]) if len(argv) > 1 else 1
    machine.build.ensure_pkforth()
    rnd = random.Random(seed)
    os.makedirs(OUT, exist_ok=True)
    bad = total = 0
    for op in BIN + UN + CMP + CMP1 + MM + ["D>F"] + ([] if stack else ["F.SCALE"]):  # a program for each: the table fits any data space
        src, want = gen(rnd, n, m.cell_bits, [op], stack)
        total += len(want)
        name = "%s-%s" % (target + "-stack" * stack, {"F+": "fplus", "F-": "fminus", "F*": "fstar", "F/": "fslash", "F>D": "ftod",
                                   "D>F": "dtof", "F.SCALE": "fscale", "F<": "flt", "F>": "fgt",
                                   "F=": "feq", "F<>": "fne", "F<=": "fle", "F>=": "fge", "F0<": "fzlt", "F0=": "fzeq"}.get(op, op.lower()))
        fs = os.path.join(OUT, "%s-%d%s" % (name, seed, ".fs"))
        with open(fs, "w") as fp:
            fp.write(src)
        asm = os.path.join(OUT, "%s-%d%s" % (name, seed, ".asm"))
        r = subprocess.run([machine.PKFORTH, *m.options, "--no-break", "-o", asm, fs] +
                           (["--float", "f32-stack"] if stack else []),
                           capture_output=True, text=True)
        if r.returncode:
            print("%s: compile: %s" % (op, r.stderr.strip()))
            bad += 1
            continue
        res = m.run(asm)
        got = [ln.strip() for ln in res.lines]
        for i, w in enumerate(want):
            g = got[i] if i < len(got) else "(nothing)"
            if g != w:
                bad += 1
                if bad <= 20:
                    print("%s #%d: got %s, want %s" % (op, i, g, w))
        if res.status != "returned":
            print("%s: the program did not return (%s)" % (op, res.status))
            bad += 1
    print("%s    %d operations on %s%s: %d differ from IEEE 754" % ("ok" if not bad else "FAIL", total, m.name,
                                                                 " (float stack)" if stack else "", bad))
    return bad == 0


if __name__ == "__main__":
    sys.exit(0 if main() else 1)
