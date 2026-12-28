#!/usr/bin/env python3
"""Check the prelude's float words, the decimal conversions REPRESENT and >FLOAT and the
comparisons, against Python's exact conversions and IEEE comparisons.

    python3 pkforth/tests/fconv.py [count] [seed] [--target T]

The prelude computes >FLOAT with big integers (lib/prelude.fs), REPRESENT with the primitive
F.SCALE (src/fmath.c, rt/CPU/fscale.asm), so their digits must be exact:
REPRESENT gives |r| rounded to d = min(u, 9) significant digits, ties to even, as Python's
'%.*e' of the same binary32 value; >FLOAT gives the float nearest to the number made of the
first 9 significant digits, ties to even, as Python's float32 rounding of that exact decimal.
F= F< F0= F0< FMAX FMIN follow IEEE 754 (a NaN is unordered, -0 equals 0), on special values
and random ones. The program runs in the compiler's evaluator (pkforth --run), or with --target
on that target's emulator.
"""
import os, random, struct, subprocess, sys
from fractions import Fraction

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import machine  # noqa: E402

OUT = os.path.join(os.path.dirname(HERE), "build", "fconv")


def f32(bits):
    return struct.unpack("<f", struct.pack("<I", bits))[0]


def rand_bits(rnd):
    k = rnd.random()
    if k < 0.1:
        return rnd.randint(1, 0x7FFFFF)                     # subnormal
    if k < 0.2:
        return rnd.choice([1, 0x7FFFFF, 0x800000, 0x7F7FFFFF, 0x3F800000, 0x4B7FFFFF, 0x4B800000, 0x3DCCCCCD])
    if k < 0.6:
        return rnd.randint(100, 156) << 23 | rnd.randint(0, 0x7FFFFF)     # 1E-8 .. 1E9
    return rnd.randint(1, 254) << 23 | rnd.randint(0, 0x7FFFFF)


def represent(bits, u):
    """REPRESENT's digits (u of them), n."""
    d = min(u, 9)
    s = "%.*e" % (d - 1, f32(bits))
    mant, ex = s.split("e")
    return (mant.replace(".", "") + "0" * (u - d)), int(ex) + 1


def nearest_f32(x):
    """The binary32 nearest to the exact rational x >= 0, ties to even; None if infinite."""
    if x == 0:
        return 0
    e = x.numerator.bit_length() - x.denominator.bit_length()
    e = max(e - 24, -149 - 1)
    while True:                                             # x / 2^e in [2^23, 2^24), or subnormal
        q = x / Fraction(2) ** e
        if q >= 2 ** 24:
            e += 1
        elif q < 2 ** 23 and e > -149:
            e -= 1
        else:
            break
    if e < -149:
        e = -149
    q = x / Fraction(2) ** e
    n = q.numerator // q.denominator
    rest = q - n
    if rest > Fraction(1, 2) or (rest == Fraction(1, 2) and n & 1):
        n += 1
    v = Fraction(n) * Fraction(2) ** e
    if v >= Fraction(2) ** 128:
        return None
    return struct.unpack("<I", struct.pack("<f", float(v)))[0] if v else 0


def tofloat(text):
    """>FLOAT of a string made by rand_string: the bits, or None (refused or infinite)."""
    neg = text.startswith("-")
    t = text.lstrip("+-").lower().replace("d", "e")
    mant, _, ex = t.partition("e")
    ip, _, fp = mant.partition(".")
    digits = (ip + fp).lstrip("0")
    point = len(ip) - (len(ip + fp) - len(digits))         # where the point is in digits
    kept = digits[:9]
    n = int(kept) if kept else 0
    e10 = point - len(kept) + max(-999, min(999, int(ex) if ex not in ("", "+", "-") else 0))
    if n and e10 > 38:
        return None
    b = nearest_f32(Fraction(n) * Fraction(10) ** e10) if n and e10 >= -54 else 0
    if b is None:
        return None
    return b | (0x80000000 if neg else 0)


def rand_string(rnd):
    nd = rnd.randint(1, 14)
    digits = "".join(rnd.choice("0123456789") for _ in range(nd))
    dot = rnd.randint(0, nd)
    m = digits[:dot] + "." + digits[dot:] if rnd.random() < 0.6 else digits
    e = rnd.randint(-60, 50) if rnd.random() < 0.8 else rnd.randint(-1200, 1200)
    return (rnd.choice(["", "-", "+"]) + m + rnd.choice(["E", "e", "D", "d"]) +
            (str(e) if rnd.random() < 0.95 else ""))


def main():
    argv = sys.argv[1:]
    target = None
    if "--target" in argv:
        i = argv.index("--target")
        target = argv[i + 1]
        del argv[i:i + 2]
    args = [a for a in argv if not a.startswith("--")]
    n = int(args[0]) if args else 300
    seed = int(args[1]) if len(args) > 1 else 1
    rnd = random.Random(seed)
    machine.build.ensure_pkforth()
    os.makedirs(OUT, exist_ok=True)
    cases = [(rand_bits(rnd) | (0x80000000 if rnd.random() < 0.3 else 0), rnd.randint(1, 12)) for _ in range(n)]
    strings = [rand_string(rnd) for _ in range(n)]
    lines = ["CREATE BUF 12 ALLOT",
             ": .R ( r u -- ) >R BUF R@ REPRESENT ROT . SWAP . . BUF R> TYPE CR ;",
             ": .F ( c-addr u -- ) >FLOAT IF . . ELSE .\" no\" THEN CR ;", ": MAIN"]
    for bits, u in cases:
        lines.append("  %d %d %d .R" % (bits & 0xFFFF, (bits >> 16) - (0x10000 if bits >> 31 else 0), u))
    for t in strings:
        lines.append('  S" %s" .F' % t)
    vals = [0, 0x80000000, 0x7F800000, 0xFF800000, 0x7FC00000, 0xFFC00001, 1, 0x80000001, 0x3F800000,
            0xBF800000, 0x7F7FFFFF, 0x00800000] + [rand_bits(rnd) | (rnd.random() < 0.5) << 31 for _ in range(12)]
    pairs = [(a, b) for a in vals for b in vals]
    lit = lambda b: "%d %d" % (b & 0xFFFF, (b >> 16) - (0x10000 if b >> 31 else 0))
    for a, b in pairs:
        lines.append("  %s %s .C" % (lit(a), lit(b)))
    lines.append(";")
    lines.insert(3, ": .C ( r1 r2 -- ) 2OVER 2OVER F= . 2OVER 2OVER F< . 2OVER F0= . 2OVER F0< . "
                    "2OVER 2OVER FMAX . . FMIN . . CR ;")
    src = os.path.join(OUT, "fconv%s-%d.fs" % ("-" + target if target else "", seed))      # (steps can run at once)
    open(src, "w").write("\n".join(lines) + "\n")
    where, cell_bits = "the evaluator", 16
    if target:
        m = machine.for_target(target)
        where, cell_bits = m.name, m.cell_bits
        asm = src[:-3] + ".asm"
        r = subprocess.run([machine.PKFORTH, *m.options, "--no-break", "-o", asm, src],
                           capture_output=True, text=True)
        if r.returncode:
            print("FAIL  fconv: " + r.stderr.strip())
            return 1
        res = m.run(asm)
        if res.status == "too-large":
            print("FAIL  fconv: the program is too large for %s (its 576 comparisons)" % m.name)
            return 1
        out, failed = [ln.strip() for ln in res.lines], res.status != "returned"
    else:
        r = subprocess.run([machine.PKFORTH, "--run", src], capture_output=True, text=True)
        out, failed = r.stdout.splitlines(), r.returncode
    if failed or len(out) < 2 * n + len(pairs):
        print("FAIL  fconv: the program failed on %s\n" % where + "\n".join(out)[-2000:] + (r.stderr if not target else ""))
        return 1
    def signed(b):          # a float's cells as . prints them: the high one, then the low one
        lo = b & 0xFFFF
        return "%d %d" % ((b >> 16) - (0x10000 if b >> 31 else 0), lo - (0x10000 if lo & 0x8000 and cell_bits == 16 else 0))
    bad = 0
    for (bits, u), line in zip(cases, out):
        digits, ex = represent(bits & 0x7FFFFFFF, u)
        want = "%d %d -1 %s" % (ex, -1 if bits >> 31 else 0, digits)
        if line.strip() != want and bad < 20:
            print("REPRESENT %08X %d: %r, want %r" % (bits, u, line.strip(), want))
        bad += line.strip() != want
    for t, line in zip(strings, out[n:]):
        b = tofloat(t)
        want = "no" if b is None else signed(b)
        if line.strip() != want and bad < 20:
            print(">FLOAT %s: %r, want %r" % (t, line.strip(), want))
        bad += line.strip() != want
    for (a, b), line in zip(pairs, out[2 * n:]):
        x, y = f32(a), f32(b)
        lt = x < y
        want = "%d %d %d %d %s %s" % (-(x == y), -lt, -(x == 0), -(x < 0), signed(b if lt else a), signed(a if lt else b))
        if line.strip() != want and bad < 20:
            print("compare %08X %08X: %r, want %r" % (a, b, line.strip(), want))
        bad += line.strip() != want
    print("%s %d REPRESENT, %d >FLOAT, %d comparisons on %s: %d differ from Python's" %
          ("ok   " if not bad else "FAIL ", n, n, len(pairs), where, bad))
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
