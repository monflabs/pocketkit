#!/usr/bin/env python3
"""Verify ROM BCD math entry points on the rt850 emulator against Python Decimal.

Usage: mathtest.py [N_RANDOM]      (needs build/booted.ram, see tools/rt850/README.md)
"""
import os, sys, random, subprocess, re
from decimal import Decimal, getcontext
import decimal
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from bcd import encode, decode

HERE = os.path.dirname(os.path.abspath(__file__))
RT = os.path.join(HERE, "..", "..", "tools", "rt850", "rt850") + (".exe" if os.name == "nt" else "")
SNAP = os.path.join(HERE, "..", "..", "build", "booted.ram")
ROMS = os.path.join(HERE, "..", "..", "roms")
getcontext().prec = 40


def run_batch(cases):
    """cases: list of (entry, x_bytes, y_bytes, extra_cmds). Returns list of dicts."""
    script = []
    for entry, x, y, extra in cases:
        # "unpacked" convention: magnitudes in X/Y, signs in 7F31 (bit0 X, bit1 Y)
        sgn = (1 if x[1] & 8 else 0) | (2 if y[1] & 8 else 0)
        xm, ym = bytes([x[0], x[1] & 0xF0]) + x[2:], bytes([y[0], y[1] & 0xF0]) + y[2:]
        script += [f"load {SNAP}", f"w 7F10 {xm.hex()}", f"w 7F18 {ym.hex()}", f"w 7F31 {sgn:02x}"] + extra
        script += [f"call {entry} 2000000", "r 7F10 8", "r 7F18 8", "r 7F34 1", "r 7F31 1"]
    out = subprocess.run([RT, ROMS], input="\n".join(script) + "\n", capture_output=True, text=True).stdout
    lines = out.splitlines()
    res = []
    for i in range(len(cases)):
        call, x, y, err, sg = lines[5 * i: 5 * i + 5]
        res.append(dict(
            returned="returned" in call,
            cy=int(re.search(r"Cy=(\d)", call).group(1)),
            hl=int(re.search(r"HL=([0-9A-F]{4})", call).group(1), 16),
            x=bytes.fromhex(x.split(":")[1].replace(" ", "")),
            y=bytes.fromhex(y.split(":")[1].replace(" ", "")),
            err=int(err.split(":")[1], 16),
            sign=int(sg.split(":")[1], 16)))
    return res


def rnd(r):
    m = Decimal(r.randint(1, 10**10 - 1)).scaleb(-r.randint(0, 9))
    m = m.scaleb(r.randint(-20, 20))
    return -m if r.random() < 0.3 else m


def close(got, want, rel=Decimal(os.environ.get("REL", "1e-9"))):
    if want == 0:
        return abs(got) < Decimal("1e-90")
    return abs((got - want) / want) <= rel


def txt(s):
    return s.encode("ascii").hex()


# (description, setup commands, entry, address to check, expected bytes)  — all values packed
# unless noted. IX-based parsers need IX = text - 1.
FIXED = [
    ("I2F 12345 (input 7F18)",  ["w 7F18 3930"], "BBB0", "7F10", "0040123450000000"),
    ("I2F -12345",              ["w 7F18 C7CF"], "BBB0", "7F10", "0048123450000000"),
    ("INT -2.5 = -3",           ["w 7F10 0008250000000000"], "BEC5", "7F10", "0008300000000000"),
    ("INT 2.7 = 2",             ["w 7F10 0000270000000000"], "BEC5", "7F10", "0000200000000000"),
    ("COS 5 deg (BBAA)",        ["w 7F10 0000500000000000"], "BBAA", "7F10", "9990996194698095"),
    ("packed X+Y 5+3 (BE7A)",   ["w 7F10 0000500000000000", "w 7F18 0000300000000000"], "BE7A", "7F10", "0000800000000000"),
    ("FTOUINT 12345 -> 7F18",   ["w 7F10 0040123450000000"], "BF37", "7F18", "3930"),
    ("FTOBYTE 255 -> 7F18",     ["w 7F10 0020255000000000"], "BEFB", "7F18", "FF00"),
    ("FTOBYTE 256 -> err 33",   ["w 7F10 0020256000000000"], "BEFB", "7F34", "33"),
    ("FTOBYTENZ 0 -> err 33",   ["w 7F10 0000000000000000"], "BF55", "7F34", "33"),
    ("STR2NUM ' 123.45E2'",     [f"w 7C00 {txt(' 123.45E2')}0D", "reg ix 7C00"], "BF91", "7F10", "0040123450000000"),
    ("STR2NUM '.5E-3'",         [f"w 7C00 {txt('.5E-3')}0D", "reg ix 7BFF"], "BF91", "7F10", "9960500000000000"),
    ("HEXVAL 'FFFF'",           [f"w 7C00 {txt('FFFF')}0D", "reg ix 7BFF"], "BD42", "7F10", "0040655350000000"),
    ("HEXVAL 'FFFFFFFFFF' = -1",[f"w 7C00 {txt('FFFFFFFFFF')}0D", "reg ix 7BFF"], "BD42", "7F10", "0008100000000000"),
    ("PRTVAL -31.4159265359",   ["w 7F10 0018314159265359"], "BF85", "7A88", txt("-31.41592653")),
    ("FDIV by 0 -> err 21",     ["w 7F10 0000000000000000", "w 7F18 0000100000000000"], "BECB", "7F34", "21"),
    ("FMUL overflow -> err 20", ["w 7F10 0990900000000000", "w 7F18 0990900000000000"], "BED1", "7F34", "20"),
    ("SQRT(-4) -> err 22",      ["w 7F10 0000400000000000", "w 7F31 01"], "BEBF", "7F34", "22"),
    ("818A unpack X=-7",        ["w 7F10 0008700000000000"], "818A", "7F10", "0000700000000000"),
    ("81AC pack X=7,sign1",     ["w 7F10 0000700000000000", "w 7F31 01"], "81AC", "7F10", "0008700000000000"),
    ("13:FF8E log10(0.5)",      ["bank 13", "w 7F10 9990500000000000"], "FF8E", "7F10", "9998301029995664"),
    ("13:FF91 ln(0.5)",         ["bank 13", "w 7F10 9990500000000000"], "FF91", "7F10", "9998693147180560"),
    ("13:FF6D 5! = 120",        ["bank 13", "w 7F10 0000500000000000"], "FF6D", "7F10", "0020120000000000"),
    ("13:FF6A sinh(.5) tok 8A", ["bank 13", "w 7F0A 8A", "w 7F10 9990500000000000"], "FF6A", "7F10", "9990521095305470"),
    ("13:FF6A tanh(.5) tok 8C", ["bank 13", "w 7F0A 8C", "w 7F10 9990500000000000"], "FF6A", "7F10", "9990462117157245"),
    ("13:FF6A atanh(.5) tok 8F",["bank 13", "w 7F0A 8F", "w 7F10 9990500000000000"], "FF6A", "7F10", "9990549306144327"),
    ("13:FF6A acosh(.5) err 22",["bank 13", "w 7F0A 8E", "w 7F10 9990500000000000"], "FF6A", "7F34", "22"),
    ("13:FF9A stack 5 * X 3",   ["bank 13", "w 79F5 18", "w 7A10 0000500000000000", "w 7F10 0000300000000000"], "FF9A", "7F10", "0010150000000000"),
    ("13:FF94 stack 5 ^ X 3",   ["bank 13", "w 79F5 18", "w 7A10 0000500000000000", "w 7F10 0000300000000000"], "FF94", "7F10", "0020125000000000"),
    ("13:FF97 stack 5 / X 3",   ["bank 13", "w 79F5 18", "w 7A10 0000500000000000", "w 7F10 0000300000000000"], "FF97", "7F10", "0000166666666666"),
    ("13:FFA3 op '-' Y-X",      ["bank 13", "w 796D 2D", "w 7F10 0000500000000000", "w 7F18 0000300000000000"], "FFA3", "7F10", "0008200000000000"),
    ("13:FF85 MDF pi .###",     ["bank 13", "w 79F8 00030400", "w 7F10 0000314159265359"], "FF85", "7F10", "0000314200000000"),
    ("13:FF52 parse 12°30'",    ["bank 13", "w 7C00 3132DF3330270D", "reg ix 7BFF"], "FF52", "7F10", "0014125000000000"),
    ("13:FF43 9999.99999862 Cy",["bank 13", "w 7F10 0030999999999862"], "FF43", "7F34", "00"),
    ("13:FF52 parse 1°30'36″ (F8)", ["bank 13", "w 7C00 31DF3330273336F80D", "reg ix 7BFF"], "FF52", "7F10", "0004151000000000"),
    ("13:FF55 no DMS: stops at °", ["bank 13", "w 7C00 31DF3330273336F80D", "reg ix 7BFF"], "FF55", "7F10", "0000100000000000"),
    ("13:FF5B line# mode 123.5->123", ["bank 13", "w 7F33 02", "w 7C00 3132332E350D", "reg ix 7BFF"], "FF5B", "7F10", "0020123000000000"),
    ("13:FF7F sin(.5) RAD",     ["bank 13", "w 7903 10", "w 7F10 9990500000000000"], "FF7F", "7F10", "9990479425538612"),
    ("13:FF73 acos(.5) RAD",    ["bank 13", "w 7903 10", "w 7F10 9990500000000000"], "FF73", "7F10", "0000104719755118"),
    ("13:FF76 asin(.5) GRAD",   ["bank 13", "w 7903 30", "w 7F10 9990500000000000"], "FF76", "7F10", "0010333333333337"),
    ("02:CAF1 ABS -2.5",        ["bank 2", "w 7F10 0008250000000000"], "CAF1", "7F10", "0000250000000000"),
    ("02:D674 SGN -2.5",        ["bank 2", "w 7F10 0008250000000000"], "D674", "7F10", "0008100000000000"),
    ("02:C0F9 DEG 30.5230",     ["bank 2", "w 7F10 0010305230000000"], "C0F9", "7F10", "0010308750000000"),
    ("02:C11B DMS sets flag 4", ["bank 2", "w 7F10 0020124805500000"], "C11B", "7F10", "0024124805500000"),
    ("02:D5FE NOT 5 = -6",      ["bank 2", "w 7F10 0000500000000000"], "D5FE", "7F10", "0008600000000000"),
    ("02:C197 POL(8,6) Z=theta",["bank 2", "w 79F2 02", "w 79F5 18", "w 7A10 0000800000000000", "w 7F10 0000600000000000"], "C197", "7800", "0010368698976500"),
    ("02:C17E REC(12,30) Y=x",  ["bank 2", "w 79F2 02", "w 79F5 18", "w 7A10 0010120000000000", "w 7F10 0010300000000000"], "C17E", "7808", "0010103923048500"),
    ("02:FBD7 17 \\ 5 = 3",   ["bank 2", "w 79F5 18", "w 7A10 0010170000000000", "w 7F10 0000500000000000"], "FBD7", "7F10", "0000300000000000"),
    ("02:FC16 -17 MOD 5 = -2",  ["bank 2", "w 79F5 18", "w 7A10 0018170000000000", "w 7F10 0000500000000000"], "FC16", "7F10", "0008200000000000"),
    ("02:D61D 12 AND 10 = 8",   ["bank 2", "w 79F5 18", "w 7A10 0010120000000000", "w 7F10 0010100000000000"], "D61D", "7F10", "0000800000000000"),
    ("02:D614 12 OR 10 = 14",   ["bank 2", "w 79F5 18", "w 7A10 0010120000000000", "w 7F10 0010100000000000"], "D614", "7F10", "0010140000000000"),
    ("02:D66B 12 XOR 10 = 6",   ["bank 2", "w 79F5 18", "w 7A10 0010120000000000", "w 7F10 0010100000000000"], "D66B", "7F10", "0000600000000000"),
]


def run_fixed():
    script = []
    for d, setup, entry, addr, exp in FIXED:
        script += [f"load {SNAP}"] + setup + [f"call {entry} 3000000", f"r {addr} {len(exp)//2:x}"]
    out = subprocess.run([RT, ROMS], input="\n".join(script) + "\n", capture_output=True, text=True).stdout.splitlines()
    fails = 0
    for i, (d, setup, entry, addr, exp) in enumerate(FIXED):
        got = out[2 * i + 1].split(":", 1)[1].replace(" ", "")
        ok = got.upper() == exp.upper() and "returned" in out[2 * i]
        fails += not ok
        print(f"  {'ok  ' if ok else 'FAIL'} {entry} {d}" + ("" if ok else f"   expected {exp} got {got}"))
    return fails


def main():
    n = int(sys.argv[1]) if len(sys.argv) > 1 else 200
    r = random.Random(850)
    ops = {
        "BEDD FADD   X=X+Y": ("BEDD", lambda x, y: x + y),
        "BED7 FSUB   X=Y-X": ("BED7", lambda x, y: y - x),
        "BED1 BCDMUL X=X*Y": ("BED1", lambda x, y: x * y),
        "BECB BCDDIV X=Y/X": ("BECB", lambda x, y: y / x),
        "BEB9 BCDSQR X=X*X": ("BEB9", lambda x, y: x * x),
        "BEBF BCDSQRT X=sqrt X": ("BEBF", lambda x, y: x.sqrt() if x >= 0 else None),
    }
    total_fail = 0
    for label, (entry, f) in ops.items():
        cases, want = [], []
        fixed = [(Decimal("1.5"), Decimal("2.25")), (Decimal(2), Decimal(3)), (Decimal("-7"), Decimal("0.5")),
                 (Decimal("1e-50"), Decimal("1e50")), (Decimal("9.999999999"), Decimal("9.999999999"))]
        pairs = fixed + [(rnd(r), rnd(r)) for _ in range(n)]
        for x, y in pairs:
            xb, yb = encode(x, 10), encode(y, 10)
            xv, yv = decode(xb), decode(yb)
            try:
                w = f(xv, yv)
            except (decimal.InvalidOperation, decimal.DivisionByZero):
                w = None
            cases.append((entry, xb, yb, []))
            want.append((xv, yv, w))
        res = run_batch(cases)
        ok = fail = 0
        for (xv, yv, w), g in zip(want, res):
            if w is None or abs(w) >= Decimal("1e100") or (w != 0 and abs(w) < Decimal("1e-99")):
                continue                    # error/overflow cases checked separately
            got = decode(g["x"]) * (-1 if g["sign"] & 1 else 1)
            if g["returned"] and not g["cy"] and close(got, w):
                ok += 1
            else:
                fail += 1
                if fail <= 3:
                    print(f"   FAIL {label}: X={xv} Y={yv} want {w:.12E} got {got:.12E} Cy={g['cy']} err={g['err']:02X}")
        total_fail += fail
        print(f"{label:<24} {ok:4d} ok  {fail:3d} fail")
    print("fixed regression cases:")
    total_fail += run_fixed()
    sys.exit(1 if total_fail else 0)


if __name__ == "__main__":
    main()
