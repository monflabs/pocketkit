#!/usr/bin/env python3
"""--target pc1500 under the PC-1500's own ROM, versions A01, A03 and A04 (lh5801sim --rom).

    python3 pkforth/tests/pc1500.py [a01|a03|a04] [rounds] [seed] [depth] [-v]

First tests/pc1500rom/*.fs: BASIC's numbers (--float bcd) and variables. Then random expressions,
written once in Forth with the float words and once in BASIC: pkforth's program computes each and
stores it in a variable A-Z with B!, and BASIC runs A=... at its prompt. The 8 bytes must be the
same, and an expression that fails in BASIC must THROW in Forth. Words on the data stack are put
between the float words: they must give what they give without them. Each round is
26 expressions, on each version (or the one named). Last, the functions that this
ROM does not have, against Python's. The ROM images are not in the repository (tests/machine.py,
PC1500ROMSim): a missing one is skipped.
"""
import math, os, random, subprocess, sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import machine, run_tests  # noqa: E402

# BASIC's functions and their names under --float bcd
FN = {"SQR": "FSQRT", "SIN": "FSIN", "COS": "FCOS", "TAN": "FTAN", "ASN": "FASIN", "ACS": "FACOS", "ATN": "FATAN",
      "LN": "FLN", "LOG": "FLOG", "EXP": "FEXP", "ABS": "FABS", "SGN": "FSGN", "INT": "FLOOR", "DEG": "FDEG", "DMS": "FDMS"}
OPS = [("+", "F+"), ("-", "F-"), ("*", "F*"), ("/", "F/"), ("^", "F**")]
CMP = [("=", "F="), ("<>", "F<>"), ("<", "F<"), (">", "F>"), ("<=", "F<="), (">=", "F>=")]


def literal(r):
    d = "".join(r.choice("0123456789") for _ in range(r.choice([1, 1, 2, 3, 10, 12])))
    if r.random() < .6:
        p = r.randint(0, len(d))
        d = d[:p] + "." + d[p:]
    if r.random() < .2:
        d += "E" + str(r.randint(-30, 30))
    return d


def expression(r, depth):
    """(BASIC text, Forth code)"""
    t = r.random()
    if depth == 0 or t < .25:
        d = literal(r)
        f = d if "E" in d else d + "E"
        return ("(-%s)" % d, "-" + f) if r.random() < .3 else (d, f)
    if t < .5:
        f = r.choice(list(FN))
        b, fo = expression(r, depth - 1)
        return "%s (%s)" % (f, b), "%s %s" % (fo, FN[f])
    if t < .55:
        b, fo = expression(r, depth - 1)
        return "-(%s)" % b, fo + " FNEGATE"
    o, w = r.choice(CMP if t < .6 else OPS)
    a, fa = expression(r, depth - 1)
    b, fb = expression(r, depth - 1)
    # a comparison is 1 when it is true in this BASIC
    return "((%s)%s(%s))" % (a, o, b), "%s %s %s%s" % (fa, fb, w, " NEGATE S>F" if t < .6 else "")


# words on two cells of the data stack ( a b ), which the float words must leave alone, and what they do
CELLS = [("1+", lambda a, b: (a, b + 1)), ("SWAP", lambda a, b: (b, a)), ("OVER +", lambda a, b: (a, b + a)),
         ("DUP ROT +", lambda a, b: (b, b + a)), ("V @ +", lambda a, b: (a, b + 1234)), ("T 1+ C@ XOR", lambda a, b: (a, b ^ 7)),
         ("2DUP < IF SWAP THEN", lambda a, b: (b, a) if (a ^ 0x8000) < (b ^ 0x8000) else (a, b)), (">R 3 + R>", lambda a, b: (a + 3, b)),
         ("2E 1E F> IF 5 + THEN", lambda a, b: (a, b + 5)), ("2 0 DO I + LOOP", lambda a, b: (a, b + 1))]


def with_cells(r, code):
    """The Forth code with such words between its float words, on two cells: (the code, what they become)"""
    a, b, out = 100, 200, ["100 200"]
    for w in code.replace(" NEGATE S>F", "_NEGATE_S>F").split():
        out.append(w.replace("_", " "))
        if r.random() < .3:
            word, f = r.choice(CELLS)
            out.append(word)
            a, b = (x & 0xFFFF for x in f(a, b))
    return " ".join(out), (a, b)


def number(b):
    """a variable's 8 bytes, an integer that BASIC left there as a number"""
    if b[4] != 0xB2:
        return b
    n = int.from_bytes(b[5:7], "big", signed=True)
    d = str(abs(n)).ljust(12, "0")
    return bytes([len(str(abs(n))) - 1, 0x80 if n < 0 else 0]) + bytes.fromhex(d) if n else bytes(8)


def forth(m, codes, out, unit):
    """the 26 variables, the THROW codes, and what each expression left on the data stack"""
    os.makedirs(out, exist_ok=True)
    fs = os.path.join(out, "fuzz.fs")
    with open(fs, "w") as f:
        f.write("VARIABLE V 1234 V !  CREATE T 9 C, 7 C,\n")
        f.write("\n".join(": E%d  %s B! %s ;" % (i, fo, chr(65 + i)) for i, fo in enumerate(codes)))
        f.write("\n: MAIN %s\n" % unit + "\n".join("  0 0 ['] E%d CATCH . U. U. CR 2DROP" % i for i in range(len(codes))) + " ;\n")
    asm = fs[:-3] + ".asm"
    r = subprocess.run([machine.PKFORTH, *m.options, "--float", "bcd", *run_tests.with_env([]), fs, "-o", asm], capture_output=True, text=True)
    if r.returncode:
        raise RuntimeError(r.stderr)
    res = m.run(asm, dumps=[(0x7900, 208)])
    if res.status != "returned":
        raise RuntimeError(res.log)
    vals = [res.dumps[0x7900][8 * i:8 * i + 8] for i in range(len(codes))]
    shown = [[int(w) for w in l.split()] for l in res.lines[:len(codes)]]
    return vals, [l[0] for l in shown], [(l[2], l[1]) for l in shown]


def basic(m, exprs, unit):
    """the 26 variables, and BASIC's error of each expression, 0 if it has none"""
    lines = [unit]
    for i, (b, _) in enumerate(exprs):
        lines.append("%s=%s" % (chr(65 + i), b))
    d = m.basic(lines, [(0x7900, 208)])
    return [number(d[0x7900][8 * i:8 * i + 8]) for i in range(len(exprs))]


def fuzz(m, rounds, seed, depth):
    r = random.Random(seed)
    out = os.path.join(machine.BUILD, "tests", m.key + "-fuzz-%d" % seed)
    n = bad = failed = 0
    for k in range(rounds):
        exprs = []
        while len(exprs) < 26:
            e = expression(r, depth)
            if len(e[0]) < 70:                              # BASIC's line has 80 characters
                exprs.append(e)
        unit = ("DEGREE", "RADIAN", "GRAD")[k % 3]
        cells = [with_cells(r, fo) for _, fo in exprs]
        fv, fe, fc = forth(m, [c for c, _ in cells], out, unit)
        for i, v in enumerate(basic(m, exprs, unit)):
            n += 1
            failed += fe[i] != 0
            # after an error the variable is still 0, and the data stack as it was
            if fv[i] != v or (fe[i] and v != bytes(8)) or fc[i] != (cells[i][1] if not fe[i] else (0, 0)):
                bad += 1
                if bad <= 10:
                    print("DIFF  %s\n      %s\n      pkforth %s THROW %d, cells %s\n      BASIC   %s, cells %s (%s)"
                          % (exprs[i][0], cells[i][0], fv[i].hex(" "), fe[i], fc[i], v.hex(" "), cells[i][1], unit))
    print(("FAIL  " if bad else "ok    ") + "%d expressions, %d of them errors, the float words of --float bcd against BASIC (%s, seed %d)%s"
          % (n, failed, m.version.upper(), seed, ": %d differ" % bad if bad else ""))
    return not bad


# the functions of the PC-G850VS that this ROM does not have, computed by lib/targets/pc1500/bcd.fs
MADE = {"FSINH": (math.sinh, -20, 20), "FCOSH": (math.cosh, -20, 20), "FTANH": (math.tanh, -20, 20),
        "FASINH": (math.asinh, -1000, 1000), "FACOSH": (math.acosh, 1, 1000), "FATANH": (math.atanh, -.99, .99),
        "FCUR": (math.cbrt if hasattr(math, "cbrt") else lambda x: math.copysign(abs(x) ** (1 / 3), x), -1000, 1000)}


def decimal(b):
    """the number of a variable's 8 bytes"""
    e = b[0] - 256 if b[0] > 127 else b[0]
    return (-1 if b[1] else 1) * int(b[2:8].hex()) * 10.0 ** (e - 11)


def made(m, seed):
    """MADE's functions against Python's, on 24 arguments each: right to 9 digits"""
    r = random.Random(seed)
    out = os.path.join(machine.BUILD, "tests", m.key + "-made-%d" % seed)
    worst, bad = 0, 0
    for w, (f, lo, hi) in MADE.items():
        xs = [r.uniform(lo, hi) if i % 2 or lo == 1 else r.choice([-1, 1]) * 10 ** r.uniform(-6, min(0, math.log10(hi))) for i in range(24)]
        xs = [float("%.9e" % x) for x in xs]
        fv, fe, _ = forth(m, ["%.9e %s" % (x, w) for x in xs], out, "")
        for x, v, e in zip(xs, fv, fe):
            err = abs(decimal(v) / f(x) - 1)
            worst = max(worst, err)
            if e or err > 1e-8:
                bad += 1
                print("DIFF  %s %r: %r THROW %d, want %r" % (w, x, decimal(v), e, f(x)))
    print("%s %d results of %s: the largest relative error is %.1e" % ("FAIL " if bad else "ok   ", 24 * len(MADE), " ".join(MADE), worst))
    return not bad


def main():
    nums = [int(a) for a in sys.argv[1:] if a.lstrip("-").isdigit()]
    rounds, seed, depth = (nums + [6, 1, 3][len(nums):])
    versions = [a for a in sys.argv[1:] if a in ("a01", "a03", "a04")] or ["a01", "a03", "a04"]
    sys.argv = sys.argv[:1] + (["-v"] if "-v" in sys.argv else [])
    run_tests.build_pkforth()
    ok = True
    for t in ("pc1500-" + v for v in versions):
        cls = machine.MACHINES[t]
        if not cls.available():
            print("skip  the PC-1500's ROM %s: no image at %s" % (cls.version.upper(), cls.rom_path()))
            continue
        m = cls()
        ok &= run_tests.main(m, [os.path.join(HERE, "pc1500rom")], os.path.join(machine.BUILD, "tests", t + "-rom-%d" % seed))
        ok &= fuzz(m, rounds, seed, depth)
        ok &= made(m, seed)
    return ok


if __name__ == "__main__":
    sys.exit(0 if main() else 1)
