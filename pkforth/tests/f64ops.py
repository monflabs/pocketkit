#!/usr/bin/env python3
"""--float f64 (IEEE 754 binary64, lib/float/f64*.fs; on the 68000 rt/m68k/f64.asm's F+ F- F* F/
and comparisons), word by word: random operands, many of
them special (zeros, subnormal numbers, infinities, NaN, the edges of the ranges), run through
F+ F- F* F/ FTRUNC FLOOR FROUND F>D D>F F< F= compiled for a machine, and their results
compared, to the bit, with Python's own binary64; REPRESENT with Python's exact formatting
('%.*e', ties to even), and >FLOAT and the compiler's literals (src/fmath.c's fmath_atod())
with Python's exact fractions (the first 19 significant digits, ties to even).

    python3 pkforth/tests/f64ops.py [count] [seed] [--target T | --cpu eval24|eval32] [--stack]

With --stack, the same with --float f64-stack: the operands and the results on the float
stack (lib/float/float-stack-f64.fs).

The operands are cells in a table (four for a float, the highest first, as F! stores it), so
every bit pattern can be one, NaN with any payload included; a NaN result must be 7FF8 0 0 0.
The program prints each result's cells in hex, the highest first.
"""
import math, os, random, struct, subprocess, sys
from fractions import Fraction

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import machine  # noqa: E402

OUT = os.path.join(os.path.dirname(HERE), "build", "f64ops")
SIGN, INF, NAN = 1 << 63, 0x7FF0 << 48, 0x7FF8 << 48
BIN = ["F+", "F-", "F*", "F/"]
UN = ["FTRUNC", "FLOOR", "FROUND", "F>D"]
CMP = ["F<", "F="]


def d(b):
    return struct.unpack(">d", struct.pack(">Q", b))[0]


def bits(x):
    return NAN if math.isnan(x) else struct.unpack(">Q", struct.pack(">d", x))[0]


def any_double(rnd):
    s = rnd.getrandbits(1) << 63
    k = rnd.random()
    if k < 0.1:
        return s | rnd.choice([0, INF, NAN, INF | 1, (1 << 63) - 1, 1, (1 << 52) - 1, 1 << 52, 0x7FEFFFFFFFFFFFFF,
                               bits(1.0), bits(0.5), bits(1.5), bits(2.5), bits(2.0 ** 52), bits(2.0 ** 52 - 1),
                               bits(0.1), bits(1e300)])
    if k < 0.2:
        return s | rnd.getrandbits(52)                                  # subnormal
    if k < 0.45:
        return s | rnd.randint(1000, 1090) << 52 | rnd.getrandbits(52)  # near the integers
    if k < 0.55:
        return s | rnd.choice([1, 2, 2045, 2046]) << 52 | rnd.getrandbits(52)
    if k < 0.65:                                                        # few significant bits
        return s | rnd.randint(1, 2046) << 52 | rnd.getrandbits(8) << 44
    return rnd.getrandbits(64)


def binop(op, a, b):
    x, y = d(a), d(b)
    try:
        if op == "F/":
            if y == 0:
                if x == 0 or math.isnan(x):
                    return NAN
                return INF | ((a ^ b) & SIGN)
            return bits(x / y)
        return bits(x + y if op == "F+" else x - y if op == "F-" else x * y)
    except OverflowError:
        return INF | ((a ^ b) & SIGN if op in ("F*", "F/") else 0)


def integral(op, a):
    x = d(a)
    if math.isnan(x):
        return NAN
    if math.isinf(x) or x == 0:
        return a
    n = math.trunc(x) if op == "FTRUNC" else math.floor(x) if op == "FLOOR" else round(x)
    return bits(math.copysign(0.0, x)) if n == 0 else bits(float(n))


def dtof(n):
    """an integer rounded to the nearest double (Python's int to float rounds so)"""
    return bits(float(n))


def ftod(a, dbits):
    x = d(a)
    if math.isnan(x) or math.isinf(x):
        return None
    n = math.trunc(x)
    return n if -(1 << (dbits - 1)) <= n < 1 << (dbits - 1) else None


def represent(a, u):
    """REPRESENT's string, n, flag1, flag2 for u digits"""
    x = d(a)
    neg = a >> 63 == 1
    if math.isnan(x) or math.isinf(x):
        t = ("nan" if math.isnan(x) else "inf")[:u]
        return t + " " * (u - len(t)), 0, neg, False
    if x == 0:
        return "0" * u, 1, neg, True
    k = min(u, 17)
    s = "%.*e" % (k - 1, abs(x))
    mant, ex = s.split("e")
    digits = mant.replace(".", "")
    return digits + "0" * (u - k), int(ex) + 1, neg, True


def tofloat(s):
    """>FLOAT of a string: the bits, or None for false"""
    i, neg, n, nd, sc, pt, dg = 0, False, 0, 0, 0, False, False
    if i < len(s) and s[i] in "+-":
        neg = s[i] == "-"
        i += 1
    while i < len(s):
        c = s[i]
        if c == "." and not pt:
            pt = True
        elif c.isdigit():
            dg = True
            if nd < 19:
                n = n * 10 + int(c)
                if n:
                    nd += 1
                if pt:
                    sc -= 1
            elif not pt:
                sc += 1
        else:
            break
        i += 1
    if not dg:
        return None
    ex, eneg = 0, False
    if i < len(s) and s[i] in "EeDd":
        i += 1
        if i < len(s) and s[i] in "+-":
            eneg = s[i] == "-"
            i += 1
        while i < len(s) and s[i].isdigit():
            ex = min(ex * 10 + int(s[i]), 999)
            i += 1
    if i != len(s):
        return None
    e = sc + (-ex if eneg else ex)
    v = Fraction(n) * Fraction(10) ** e
    try:
        x = v.numerator / v.denominator
    except OverflowError:
        return None
    if math.isinf(x):
        return None
    return bits(-x if neg else x)


def rand_decimal(rnd):
    k = rnd.random()
    if k < 0.5:                                 # what REPRESENT would give back
        x = d(any_double(rnd))
        if math.isnan(x) or math.isinf(x):
            x = 1.5
        return "%.*e" % (rnd.randint(0, 20), x)
    digits = "".join(rnd.choice("0123456789") for _ in range(rnd.randint(1, 25)))
    p = rnd.randint(0, len(digits))
    s = rnd.choice(["", "-", "+"]) + digits[:p] + ("." if rnd.random() < 0.6 else "") + digits[p:]
    if rnd.random() < 0.8:
        s += rnd.choice("EeDd") + rnd.choice(["", "-", "+"]) + str(rnd.choice([rnd.randint(0, 30), rnd.randint(0, 400)]))
    return s


def cells(v, cell_bits):
    """a double as F@ reads it: the highest cell first, sign-extended"""
    cmask = (1 << cell_bits) - 1
    c = [v >> 48 & 0xFFFF, v >> 32 & 0xFFFF, v >> 16 & 0xFFFF, v & 0xFFFF]
    if c[0] & 0x8000:
        c[0] = (c[0] - 0x10000) & cmask
    return c


def show(v):
    return "%X %X %X %X" % (v >> 48 & 0xFFFF, v >> 32 & 0xFFFF, v >> 16 & 0xFFFF, v & 0xFFFF)


def gen(rnd, n, cell_bits, op, stack=False):
    """the program for n of op, and the expected lines"""
    cmask = (1 << cell_bits) - 1
    table, want, strs = [], [], []
    for _ in range(n):
        if op == "D>F":
            db = 2 * cell_bits
            v = rnd.choice([rnd.getrandbits(db), rnd.getrandbits(rnd.randint(1, db)), rnd.randint(-99999, 99999)])
            v = v - (1 << db) if v >> (db - 1) & 1 else v
            if rnd.random() < 0.5:
                v = -abs(v) if rnd.random() < 0.5 else abs(v)
            v = max(min(v, (1 << db - 1) - 1), -(1 << db - 1))
            vu = v & ((1 << db) - 1)
            table += [vu >> cell_bits, vu & cmask, 0, 0, 0, 0, 0, 0]
            want.append(show(dtof(v)))
            continue
        if op == "(B.DIV)":                     # the long division, on limbs that reach its rare paths
            while True:
                nv = rnd.randint(1, 4)
                lim = lambda: rnd.choice([0, 1, 0x7FFF, 0x8000, 0xFFFE, 0xFFFF, rnd.getrandbits(16)])
                v = sum(lim() << 16 * i for i in range(nv))
                u = sum(lim() << 16 * i for i in range(nv + 4))
                if v and u < v << 64:
                    break
            q = u // v
            table += [u >> 16 * i & 0xFFFF for i in range(8)] + [v >> 16 * i & 0xFFFF for i in range(8)]
            want.append("%X %X %X %X %X" % (q >> 48, q >> 32 & 0xFFFF, q >> 16 & 0xFFFF, q & 0xFFFF, -(u % v != 0) & cmask))
            continue
        if op == "literal":                     # the compiler's: src/fmath.c's fmath_atod()
            while True:
                s = rand_decimal(rnd)
                if s[-1:] in "EeDd" or any(c in s for c in "EeDd"):
                    if tofloat(s) is not None and s.strip("+-")[:1] != ".":
                        break
            strs.append(s)
            want.append(show(tofloat(s)))
            continue
        if op == ">FLOAT":
            s = rand_decimal(rnd)
            strs.append(s)
            r = tofloat(s)
            want.append("0" if r is None else show(r) + " " + "%X" % cmask)
            continue
        a, b = any_double(rnd), any_double(rnd)
        if op in BIN + CMP and rnd.random() < 0.2:
            b = a ^ rnd.choice([0, SIGN, 1, SIGN | 1])
        if op == "F>D" and rnd.random() < 0.5:     # near the double's range
            a = rnd.getrandbits(1) << 63 | rnd.randint(1023, 1023 + 2 * cell_bits + 1) << 52 | rnd.getrandbits(52)
        if op == "REPRESENT":
            u = rnd.choice([1, 2, 7, 16, 17, 20, rnd.randint(1, 20)])
            table += cells(a, cell_bits) + [u, 0, 0, 0]
            t, nn, f1, f2 = represent(a, u)
            # two lines: with 32-bit cells one would pass the TI-92 Plus's 40 columns, and wrap
            want.append("%s\n%X %X %X" % (t, nn & cmask, -f1 & cmask, -f2 & cmask))
            continue
        table += cells(a, cell_bits) + cells(b, cell_bits)
        if op in BIN:
            want.append(show(binop(op, a, b)))
        elif op in CMP:
            x, y = d(a), d(b)
            want.append("%X" % (-(x < y if op == "F<" else x == y) & cmask))
        elif op == "F>D":
            r = ftod(a, 2 * cell_bits)
            if r is None:
                want.append("-B")
            else:
                ru = r & ((1 << 2 * cell_bits) - 1)
                want.append("%X %X" % (ru & cmask, ru >> cell_bits))
        else:
            want.append(show(integral(op, a)))
    if op == "literal":
        lines = ["DECIMAL CREATE TAB"] + ["%s F," % s for s in strs] + ["HEX"]
        loop = ": T0 %X 0 DO I FLOATS TAB + F@ P CR LOOP ;" % n
    elif op == ">FLOAT":
        body = "R@ 2@ >FLOAT IF P -1 U. ELSE 0 U. THEN"
        lines = ["CREATE TAB"] + ['S" %s" , ,' % s for s in strs]
        loop = ": T0 %X 0 DO I 2 * CELLS TAB + >R %s CR R> DROP LOOP ;" % (n, body)
    else:
        body = {"(B.DIV)": "(BA) (B0) (BB) (B0) 0C (BL) ! R@ (BA) 8 CELLS MOVE R@ 8 CELLS + (BB) 8 CELLS MOVE"
                           " (B.DIV) (BQ) 3 CELLS + @ U. (BQ) 2 CELLS + @ U. (BQ) CELL+ @ U. (BQ) @ U."
                           " (BA) (B.BITS) 0<> U.",
                "F>D": "R@ F@ ['] F>D CATCH ?DUP IF %s. ELSE SWAP U. U. THEN" % ("" if stack else ">R FDROP R> "),
                "D>F": "R@ 2@ D>F P",
                "REPRESENT": "R@ FLOAT+ @ U ! R@ F@ BUF U @ REPRESENT >R >R >R BUF U @ TYPE CR"
                             " R> U. R> U. R> U.",
                }.get(op, "R@ F@ R@ FLOAT+ F@ %s %s" % (op, "U." if op in CMP else "P") if op in BIN + CMP
                      else "R@ F@ %s P" % op)
        lines = ["CREATE TAB"] + [" ".join("%X ," % c for c in table[i:i + 16]) for i in range(0, len(table), 16)]
        loop = ": T0 %X 0 DO I %X * CELLS TAB + >R %s CR R> DROP LOOP ;" % (n, len(table) // n, body)
    p = ": P ( F: r -- ) (F>) FFFF AND U. U. U. U. ;" if stack else ": P ( r -- ) FFFF AND U. U. U. U. ;"
    src = ["HEX"] + lines + ["CREATE BUF 20 ALLOT", "VARIABLE U", p, loop, ": MAIN HEX T0 ;"]
    return "\n".join(src) + "\n", want


def main():
    argv = sys.argv[1:]
    m = machine.for_target("z80")
    if "--target" in argv:
        i = argv.index("--target")
        m = machine.for_target(argv[i + 1])
        del argv[i:i + 2]
    if "--cpu" in argv:
        i = argv.index("--cpu")
        m = machine.Evaluator(argv[i + 1])
        del argv[i:i + 2]
    stack = "--stack" in argv
    argv = [a for a in argv if a != "--stack"]
    fl = "f64-stack" if stack else "f64"
    n = int(argv[0]) if argv else 50
    seed = int(argv[1]) if len(argv) > 1 else 1
    machine.build.ensure_pkforth()
    rnd = random.Random(seed)
    os.makedirs(OUT, exist_ok=True)
    bad = total = 0
    for op in BIN + UN + CMP + ["D>F", "REPRESENT", ">FLOAT", "literal", "(B.DIV)"]:
        src, want = gen(rnd, n, m.cell_bits, op, stack)
        total += len(want)
        name = "%s-%s" % (getattr(m, "cpu", m.target) + "-stack" * stack, {"F+": "fplus", "F-": "fminus", "F*": "fstar", "F/": "fslash",
                                                       "F>D": "ftod", "D>F": "dtof", "F<": "flt", "F=": "feq",
                                                       ">FLOAT": "tofloat", "(B.DIV)": "bdiv"}.get(op, op.lower()))
        fs = os.path.join(OUT, "%s-%d%s" % (name, seed, ".fs"))
        with open(fs, "w") as fp:
            fp.write(src)
        if getattr(m, "evaluates", False):
            res = m.run_source(fs, ["--float", fl])
        else:
            asm = os.path.join(OUT, "%s-%d%s" % (name, seed, ".asm"))
            r = subprocess.run([machine.PKFORTH, *m.options, "--float", fl, "--no-break", "-o", asm, fs],
                               capture_output=True, text=True)
            if r.returncode:
                print("%s: compile: %s" % (op, r.stderr.strip()))
                bad += 1
                continue
            res = m.run(asm, max_states=4 * 10 ** 9)
        got = [ln.strip() for ln in res.lines]
        at = 0                                  # a result may take more than one line
        for i, w in enumerate(want):
            k = w.count("\n") + 1
            g = " / ".join(got[at:at + k]) if at < len(got) else "(nothing)"
            w = " / ".join(x.strip() for x in w.split("\n"))
            at += k
            if g != w:
                bad += 1
                if bad <= 20:
                    print("%s #%d: got %r, want %r" % (op, i, g, w))
        if res.status != "returned":
            print("%s: the program did not return (%s)" % (op, res.status))
            bad += 1
    print("%s    %d operations on %s%s: %d differ from IEEE 754" % ("ok" if not bad else "FAIL", total, m.name,
                                                                 " (float stack)" if stack else "", bad))
    return bad == 0


if __name__ == "__main__":
    sys.exit(0 if main() else 1)
