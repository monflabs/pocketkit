#!/usr/bin/env python3
"""pkforth's BASIC numbers and strings against BASIC itself, on rt850: random expressions,
written once in Forth with the float words of --float bcd and the string words and once as BASIC text.

Numbers: operators, functions and comparisons. pkforth's program computes each expression and
stores it in a variable A-Z with B! (rounded to 10 digits as BASIC stores it); BASIC's EVAL
computes the text (rounded the same way). The 8 bytes must be the same.
Strings: LEFT$ RIGHT$ MID$ CHR$ STR$ HEX$ DMS$ and + (S+), with LEN and ASC in their arguments. pkforth
copies each result (its length, then its characters) to a slot of 80 bytes from 6000h, in the
USER area; BASIC's EVAL computes the text. The characters must be the same.
In both, an expression that fails in BASIC must THROW pkforth's code for that error.

    python3 Sharp-PC-G850VS/forth/bfuzz.py [rounds] [seed] [depth]

Each round is 26 number expressions (the variables A-Z), then 26 string expressions.
Left out, as known differences (docs/pkforth/platforms/g850-words.md): a zero written with an
exponent (BASIC's evaluator keeps the exponent: COS 0E30 is an error), and more than one STR$
in a string expression (BASIC's STR$ keeps the exponent form of the one before); DMS$ inside a
string expression (BASIC's DMS$ does not keep its text in the string buffer); DMS, whose
flag (bit 2 of byte 1) can spread through a sum in BASIC depending on the order of the ROM's
internal calls. RND is left out too (random).
"""
import os, random, re, subprocess, sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import rt850machine as rm  # noqa: E402
import runex  # noqa: E402

OUT = os.path.join(rm.OUT, "bfuzz")
# BASIC's functions and their names under --float bcd
FWORD = {"SQR": "FSQRT", "SIN": "FSIN", "COS": "FCOS", "TAN": "FTAN", "ASN": "FASIN", "ACS": "FACOS",
         "ATN": "FATAN", "LN": "FLN", "LOG": "FLOG", "EXP": "FEXP", "TEN": "FALOG", "CUR": "FCUR",
         "SQU": "FSQU", "CUB": "FCUB", "RCP": "FRCP", "FACT": "FFACT", "ABS": "FABS", "SGN": "FSGN",
         "INT": "FLOOR", "HSN": "FSINH", "HCS": "FCOSH", "HTN": "FTANH", "AHS": "FASINH", "AHC": "FACOSH",
         "AHT": "FATANH", "DEG": "FDEG"}
FN1 = ["SQR", "SIN", "COS", "TAN", "ASN", "ACS", "ATN", "LN", "LOG", "EXP", "TEN", "CUR", "SQU", "CUB",
       "RCP", "FACT", "ABS", "SGN", "INT", "HSN", "HCS", "HTN", "AHS", "AHC", "AHT", "DEG"]
OPS = [("+", "F+"), ("-", "F-"), ("*", "F*"), ("/", "F/"), ("^", "F**"), (" MOD ", "FMOD")]
CMP = [("=", "F="), ("<>", "F<>"), ("<", "F<"), (">", "F>"), ("<=", "F<="), (">=", "F>=")]
ERR = {0x20: -43, 0x21: -42, 0x22: -46, 0x33: -11}      # bcd.asm, rt_b_err
SLEN = 80                                               # a string result: length, characters
SARR = 0x6000                                           # pkforth's string results
SOUT = 0x3000                                           # BASIC's results: error, length, text
ERRS = 0x7C00                                           # the THROW codes, one cell each


def literal(r):
    d = "".join(r.choice("0123456789") for _ in range(r.choice([1, 1, 2, 3, 10, 12])))
    if r.random() < .6:
        p = r.randint(0, len(d))
        d = d[:p] + "." + d[p:]
    if r.random() < .2 and any(c in "123456789" for c in d):
        d += "E" + str(r.randint(-30, 30))  # not on a zero: BASIC keeps its exponent (COS 0E30)
    return d


def flit(d):
    """BASIC's literal as a float literal of --float bcd (an exponent is needed: 12E, 1.5E3)"""
    return d if "E" in d.upper() else d + "E"


def expression(r, depth):
    """(BASIC text, Forth code)"""
    t = r.random()
    if depth == 0 or t < .25:
        d = literal(r)
        return ("(-%s)" % d, "-%s" % flit(d)) if r.random() < .3 else (d, flit(d))
    if t < .5:
        f = r.choice(FN1)
        b, fo = expression(r, depth - 1)
        return "%s (%s)" % (f, b), "%s %s" % (fo, FWORD[f])
    if t < .55:
        b, fo = expression(r, depth - 1)
        return "-(%s)" % b, fo + " FNEGATE"
    o, w = r.choice(CMP if t < .6 else OPS)
    a, fa = expression(r, depth - 1)
    b, fb = expression(r, depth - 1)
    return "((%s)%s(%s))" % (a, o, b), "%s %s %s%s" % (fa, fb, w, " S>F" if t < .6 else "")


def string_literal(r):
    return "".join(r.choice("ABCDEFGHIJ0123456789") for _ in range(r.choice([0, 1, 2, 3, 5, 8])))


def argument(r, depth):
    """a number argument of a string function: (BASIC text, Forth code)"""
    t = r.random()
    if depth > 0 and t < .15:
        b, fo = string_expression(r, depth - 1)
        return ("LEN (%s)" % b, fo + " LEN") if t < .1 else ("ASC (%s)" % b, fo + " ASC")
    n = r.choice([0, 1, 1, 2, 2, 3, 3, 4, 5, 7, 9, 12]) if r.random() < .95 else r.choice([-1, 255, 256])
    return ("(%d)" % n if n < 0 else str(n)), str(n)


STR_USED = [False]


def string_expression(r, depth, top=False):
    """(BASIC text, Forth code). At most one STR$ per expression: BASIC's STR$ keeps the
    exponent form of the one before in the same statement (platforms/g850-words.md). DMS$ only as
    the whole expression: BASIC's DMS$ does not keep its text, the next string overwrites it."""
    t = r.random()
    if depth == 0 or t < .25:
        s = string_literal(r)
        return '"%s"' % s, 'S" %s"' % s
    if t < .4:
        a, fa = string_expression(r, depth - 1)
        b, fb = string_expression(r, depth - 1)
        return "%s+%s" % (a, b), "%s %s S+" % (fa, fb)
    if t < .5:
        n, fn = argument(r, depth - 1) if r.random() < .9 else (str(r.randint(32, 126)), None)
        return "CHR$ %s" % n, "%s CHR$" % (fn or n)
    if t < .55 and not STR_USED[0]:
        STR_USED[0] = True
        d = literal(r)
        return "STR$ %s" % d, "%s STR$" % flit(d)
    if t < .6:
        d = literal(r)
        d = ("-" + d) if r.random() < .3 else d
        f = r.choice(["HEX$", "DMS$"]) if top else "HEX$"
        return "%s (%s)" % (f, d), "%s %s" % (flit(d), f)
    a, fa = string_expression(r, depth - 1)
    n, fn = argument(r, depth - 1)
    if t < .7:
        return "LEFT$ (%s,%s)" % (a, n), "%s %s LEFT$" % (fa, fn)
    if t < .85:
        return "RIGHT$ (%s,%s)" % (a, n), "%s %s RIGHT$" % (fa, fn)
    m, fm = argument(r, depth - 1)
    return "MID$ (%s,%s,%s)" % (a, n, m), "%s %s %s MID$" % (fa, fn, fm)


def run_forth(m, exprs):
    src = [": E%d  %s B! %s ;" % (i, fo, chr(65 + i)) for i, (_, fo) in enumerate(exprs)]
    src.append(": MAIN")
    src += ["  ['] E%d CATCH %d !" % (i, ERRS + 2 * i) for i in range(len(exprs))]
    src.append(";")
    fs = os.path.join(OUT, "bfuzz.fs")
    open(fs, "w").write("\n".join(src) + "\n")
    p = subprocess.run([rm.machine.build.PKFORTH, "--target", "g850", "--float", "bcd", fs, "-o", fs[:-3] + ".asm"],
                       capture_output=True, text=True)
    if p.returncode:
        raise RuntimeError(p.stderr)
    r = m.run(fs[:-3] + ".asm", dumps=[(0x7800, 0xD0), (ERRS, 2 * len(exprs))])
    vals = [r.dumps[0x7800][0xC8 - 8 * i:0xD0 - 8 * i] for i in range(len(exprs))]
    errs = [int.from_bytes(r.dumps[ERRS][2 * i:2 * i + 2], "little", signed=True) for i in range(len(exprs))]
    return vals, errs


def run_forth_strings(m, exprs):
    src = [": E%d  %s DUP %d C! %d SWAP MOVE ;" % (i, fo, SARR + SLEN * i, SARR + SLEN * i + 1)
           for i, (_, fo) in enumerate(exprs)]
    src.append(": MAIN")
    src += ["  ['] E%d CATCH %d !" % (i, ERRS + 2 * i) for i in range(len(exprs))]
    src.append(";")
    fs = os.path.join(OUT, "sfuzz.fs")
    open(fs, "w").write("\n".join(src) + "\n")
    p = subprocess.run([rm.machine.build.PKFORTH, "--target", "g850", "--float", "bcd", fs, "-o", fs[:-3] + ".asm"],
                       capture_output=True, text=True)
    if p.returncode:
        raise RuntimeError(p.stderr)
    r = m.run(fs[:-3] + ".asm", dumps=[(SARR, SLEN * len(exprs)), (ERRS, 2 * len(exprs))])
    d = r.dumps[SARR]
    vals = [d[SLEN * i + 1:SLEN * i + 1 + d[SLEN * i]] for i in range(len(exprs))]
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


SBASIC = """
        include "g850.inc"
        org     0100h
        push    ix
        ld      hl, texts
        ld      de, {out}           ; per expression: the error code (0, or FFh if none was set),
        ld      b, {n}              ; the length, the characters ({slen} + 2 bytes)
loop:   push    bc
        push    de
        push    hl
        pop     ix
        dec     ix
        ld      iy, 7D00h - 1
        call    TOKENIZE
        push    ix                  ; the end of the text
        jr      c, err
        ld      a, (79DFh)          ; STR$'s exponent form is sticky (bit 0): clear it, as
        and     0FCh                ; pkforth's STR$ does
        ld      (79DFh), a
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
        push    de
        ld      (de), a
        inc     de
        or      a
        jr      nz, next
        ld      a, (REG_X + 7)      ; X = a string: D0h at +4, address at +5, length at +7
        ld      (de), a
        inc     de
        or      a
        jr      z, next
        push    hl
        ld      c, a
        ld      b, 0
        ld      hl, (REG_X + 5)
        ldir
        pop     hl
next:   ex      (sp), hl
        ld      de, {slen} + 2
        add     hl, de
        ex      de, hl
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


def run_basic_strings(exprs):
    asm = os.path.join(OUT, "sfuzz_basic.asm")
    lines = []
    for b, _ in exprs:                  # the quotes as 22h
        parts = b.split('"')
        out = []
        for i, p in enumerate(parts):
            if i:
                out.append("22h")
            if p:
                out.append('"%s"' % p)
        lines.append("        defm    %s\n        defb    0Dh" % ", ".join(out))
    open(asm, "w").write(SBASIC.format(n=len(exprs), out=SOUT, slen=SLEN, texts="\n".join(lines)))
    binf = runex.assemble(asm)
    size = (SLEN + 2) * len(exprs)
    chunks = range(SOUT, SOUT + size, 256)
    out = rm.rt850(["load " + rm.big_snapshot()]
                   + ["w %04X %s" % (a, "00" * min(256, SOUT + size - a)) for a in chunks]
                   + ["loadbin 0100 " + binf, "call 0100 40000000"]
                   + ["r %04X %X" % (a, min(256, SOUT + size - a)) for a in chunks])
    mem = b"".join(bytes.fromhex(h.replace(" ", ""))
                   for h in re.findall(r"^[0-9A-F]{4}: ([0-9A-F ]+)$", out, re.M))
    res = []
    for i in range(len(exprs)):
        e = mem[(SLEN + 2) * i]
        n = mem[(SLEN + 2) * i + 1]
        res.append((e, mem[(SLEN + 2) * i + 2:(SLEN + 2) * i + 2 + n] if not e else b""))
    return res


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
    print(("ok    " if not bad else "FAIL  ") + "%d expressions, pkforth's float words (--float bcd) against BASIC's EVAL (seed %d, depth %d)%s"
          % (n, seed, depth, "" if not bad else ": %d differ" % bad))
    sn = sbad = 0
    for _ in range(rounds):
        exprs = []
        for _ in range(26):
            STR_USED[0] = False
            exprs.append(string_expression(r, depth - 1, top=True))
        fv, fe = run_forth_strings(m, exprs)
        for i, (e, v) in enumerate(run_basic_strings(exprs)):
            sn += 1
            want = 0 if e == 0 else ERR.get(e, -(1000 + e))
            if fe[i] != want or (not want and fv[i] != v):
                sbad += 1
                if sbad <= 10:
                    print("DIFF  %s\n      %s\n      pkforth %r THROW %d\n      BASIC   %r error %02Xh"
                          % (exprs[i][0], exprs[i][1], fv[i], fe[i], v, e))
    print(("ok    " if not sbad else "FAIL  ") + "%d string expressions, pkforth's string words against BASIC's EVAL (seed %d, depth %d)%s"
          % (sn, seed, depth - 1, "" if not sbad else ": %d differ" % sbad))
    return not bad and not sbad


if __name__ == "__main__":
    a = [int(x) for x in sys.argv[1:]]
    sys.exit(0 if main(*a) else 1)
