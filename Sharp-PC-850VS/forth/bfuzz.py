#!/usr/bin/env python3
"""pkforth's BASIC numbers against BASIC itself, on rt850: random expressions of numbers,
operators, functions and comparisons, written once in Forth with the B-words and once as BASIC
text. pkforth's program computes each one and stores it in a variable A-Z with B! (rounded to 10
digits as BASIC stores it); BASIC's EVAL computes the text (rounded the same way). The 8 bytes
must be the same, and an expression that fails in BASIC must THROW pkforth's code for that error.

    python3 Sharp-PC-850VS/forth/bfuzz.py [rounds] [seed] [depth]

Each round is 26 expressions (the variables A-Z). RND is left out (random), and so is DMS: its
flag (bit 2 of byte 1) can spread through a sum in BASIC depending on the order of the ROM's
internal calls (pkforth/docs/05.1-g850-words.md, BASIC's numbers).
"""
import os, random, re, subprocess, sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import rt850machine as rm  # noqa: E402
import runex  # noqa: E402

OUT = os.path.join(rm.OUT, "bfuzz")
FN1 = ["SQR", "SIN", "COS", "TAN", "ASN", "ACS", "ATN", "LN", "LOG", "EXP", "TEN", "CUR", "SQU", "CUB",
       "RCP", "FACT", "ABS", "SGN", "INT", "HSN", "HCS", "HTN", "AHS", "AHC", "AHT", "DEG"]
OPS = [("+", "B+"), ("-", "B-"), ("*", "B*"), ("/", "B/"), ("^", "B^"), (" MOD ", "BMOD")]
CMP = [("=", "B="), ("<>", "B<>"), ("<", "B<"), (">", "B>"), ("<=", "B<="), (">=", "B>=")]
ERR = {0x20: -43, 0x21: -42, 0x22: -46, 0x33: -11}      # bcd.asm, rt_b_err
ERRS = 0x7C00                                           # the THROW codes, one cell each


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
        return ("(-%s)" % d, "B# -%s" % d) if r.random() < .3 else (d, "B# " + d)
    if t < .5:
        f = r.choice(FN1)
        b, fo = expression(r, depth - 1)
        return "%s (%s)" % (f, b), "%s B%s" % (fo, f)
    if t < .55:
        b, fo = expression(r, depth - 1)
        return "-(%s)" % b, fo + " BNEGATE"
    o, w = r.choice(CMP if t < .6 else OPS)
    a, fa = expression(r, depth - 1)
    b, fb = expression(r, depth - 1)
    return "((%s)%s(%s))" % (a, o, b), "%s %s %s%s" % (fa, fb, w, " S>B" if t < .6 else "")


def run_forth(m, exprs):
    src = [": E%d  %s B! %s ;" % (i, fo, chr(65 + i)) for i, (_, fo) in enumerate(exprs)]
    src.append(": MAIN")
    src += ["  ['] E%d CATCH %d !" % (i, ERRS + 2 * i) for i in range(len(exprs))]
    src.append(";")
    fs = os.path.join(OUT, "bfuzz.fs")
    open(fs, "w").write("\n".join(src) + "\n")
    p = subprocess.run([rm.machine.build.PKFORTH, "--target", "g850", fs, "-o", fs[:-3] + ".asm"],
                       capture_output=True, text=True)
    if p.returncode:
        raise RuntimeError(p.stderr)
    r = m.run(fs[:-3] + ".asm", dumps=[(0x7800, 0xD0), (ERRS, 2 * len(exprs))])
    vals = [r.dumps[0x7800][0xC8 - 8 * i:0xD0 - 8 * i] for i in range(len(exprs))]
    errs = [int.from_bytes(r.dumps[ERRS][2 * i:2 * i + 2], "little", signed=True) for i in range(len(exprs))]
    return vals, errs


BASIC = """
        include "g850.inc"
        org     0100h
        push    ix
        ld      hl, texts
        ld      de, 7B00h           ; per expression: the error code (0, or FFh if none was set), X
        ld      b, {n}
loop:   push    bc
        push    de
        push    hl
        pop     ix
        dec     ix
        ld      iy, 7D00h - 1
        call    TOKENIZE
        push    ix                  ; the end of the text
        jr      c, err
        ld      ix, 7D00h - 1
        call    EVAL
        jr      c, err
        xor     a
        jr      store
err:    ld      a, (ERRCODE)
        or      a
        jr      nz, store
        dec     a
store:  pop     hl
        pop     de
        ld      (de), a
        inc     de
        push    hl
        ld      hl, REG_X
        ld      bc, 8
        ldir
        pop     hl
skip:   ld      a, (hl)             ; past the 0Dh
        inc     hl
        cp      0Dh
        jr      nz, skip
        pop     bc
        djnz    loop
        pop     ix
        ret
texts:
{texts}
"""


def run_basic(exprs):
    asm = os.path.join(OUT, "bfuzz_basic.asm")
    open(asm, "w").write(BASIC.format(n=len(exprs), texts="\n".join(
        '        defm    "%s"\n        defb    0Dh' % b for b, _ in exprs)))
    binf = runex.assemble(asm)
    out = rm.rt850(["load " + rm.big_snapshot(), "loadbin 0100 " + binf, "call 0100 40000000",
                    "r 7B00 %X" % (9 * len(exprs))])
    mem = b"".join(bytes.fromhex(h.replace(" ", ""))
                   for h in re.findall(r"^[0-9A-F]{4}: ([0-9A-F ]+)$", out, re.M))
    return [(mem[9 * i], mem[9 * i + 1:9 * i + 9]) for i in range(len(exprs))]


def main(rounds=10, seed=1, depth=3):
    os.makedirs(OUT, exist_ok=True)
    rm.machine.build.ensure_pkforth()
    m = rm.RT850(big=True)
    r = random.Random(seed)
    n = bad = 0
    for _ in range(rounds):
        exprs = [expression(r, depth) for _ in range(26)]
        fv, fe = run_forth(m, exprs)
        for i, (e, v) in enumerate(run_basic(exprs)):
            n += 1
            want = 0 if e == 0 else ERR.get(e, -(1000 + e))
            if fe[i] != want or (not want and fv[i] != v):
                bad += 1
                if bad <= 10:
                    print("DIFF  %s\n      %s\n      pkforth %s THROW %d\n      BASIC   %s error %02Xh"
                          % (exprs[i][0], exprs[i][1], fv[i].hex(" "), fe[i], v.hex(" "), e))
    print(("ok    " if not bad else "FAIL  ") + "%d expressions, pkforth's B-words against BASIC's EVAL (seed %d, depth %d)%s"
          % (n, seed, depth, "" if not bad else ": %d differ" % bad))
    return not bad


if __name__ == "__main__":
    a = [int(x) for x in sys.argv[1:]]
    sys.exit(0 if main(*a) else 1)
