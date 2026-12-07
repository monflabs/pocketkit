#!/usr/bin/env python3
"""Differential fuzzing: random straight-line and branching Forth words are run in the
compiler's own evaluator (pkforth --run) and as compiled Z80 code on rt850; the results,
stored at PAD (7B00h), must be identical.

    python3 pkforth/tests/fuzz.py [count] [seed] [--f850]

With --f850, each program also runs in the real Forth850 on rt850 (tests/f850.py, with
tests/f850compat.fs for the few words Forth850 lacks), and all three results must agree.
"""
import os, random, subprocess, sys

HERE = os.path.dirname(os.path.abspath(__file__))
FORTH = os.path.dirname(HERE)
ROOT = os.path.dirname(FORTH)
OUT = os.path.join(ROOT, "build", "pkforth", "fuzz")
sys.path.insert(0, os.path.join(ROOT, "tools"))
import runex  # noqa: E402

NRES = 48          # result cells at PAD

BIN = ["+", "-", "*", "AND", "OR", "XOR", "=", "<>", "<", ">", "U<", "U>", "MAX", "MIN"]
UN = ["1+", "1-", "2*", "2/", "NEGATE", "INVERT", "ABS", "0=", "0<", "0<>", "CELLS", "2+", "2-"]
CONSTS = [0, 1, 2, 3, 4, 5, 7, 8, 9, 10, 15, 16, 100, 255, 256, 1000, -1, -2, -3, -100, 32767, -32768, 12345]


TEMPLATES1 = [  # net stack effect 0, need depth >= 1
    "DUP >R 3 * R> +", ">R 5 R@ + R> XOR", "2 0 DO 3 0 DO J I * + LOOP LOOP", "10 0 DO I + 3 +LOOP",
    "0 10 DO I - -3 +LOOP", "7 /", "-3 MOD", "3 LSHIFT", "2 RSHIFT", "3 7 */", "15 AND RSUM",
    "DUP 0< IF NEGATE THEN", "BEGIN DUP 100 > WHILE 2/ REPEAT", "5 0 DO DUP I = IF LEAVE THEN 1+ LOOP",
    "4 0 DO 3 + LOOP", "DUP 7 AND 0 ?DO 1+ LOOP", "3 1 DO 2* 1+ LOOP", "-2 -5 ?DO DUP XOR 5 + LOOP",
    "DUP 300 AND 0 ?DO 1- LOOP", "0 0 ?DO 1+ LOOP", "9 0 DO 1+ DUP 5 > IF LEAVE THEN LOOP",
    "DUP 3 AND DUP ?DO 1+ LOOP", "DUP 5 AND 2 SWAP ?DO 7 XOR LOOP", "VC C@ 3 AND 0 ?DO VA @ + LOOP",
    ">R 7 R@ * R> -", "DUP >R 3 0 DO R@ + LOOP R> -", "4 0 DO DUP >R 1+ R> XOR LOOP",
    "DUP >R 0< IF 1 ELSE 2 THEN R> +", "DUP >R 0< IF R> 1+ ELSE R> 1- THEN",
    "7 >R DUP IF R> XOR ELSE R@ 3 + R> - + THEN", "DUP >R 5 > IF R> 2* ELSE R> 1- THEN", "DUP >R R@ R@ + R> - +", "DUP >R VA @ + R> XOR",
    "5 RSUM +", "300 -7 PMIX XOR", "9 PSUM -", "-100 7 PDIV +", "40 PSUM 3 PMIX +", "DUP PSUM DROP", "32767 0 PDIV +",
    "VC C@ 5 = +", "VC C@ 200 > -", "VC C@ 0= XOR", "VC C@ IF 1+ THEN", "VC C@ 255 > +", "VC C@ 0 U< +",
    "VC 1+ C@ 3 < +", "VC C@ 199 U> XOR", "VC C@ 200 <> +", "VC C@ 0<> -", "VC C@ 254 > IF 9 + ELSE 3 - THEN",
    "DUP VC C! VC C@ 7 < +", "VC C@ 0 > +", "VC C@ 255 = XOR", "VA C@ 210 = +",
    "DUP 0= OVER 5 > OR IF 1+ THEN", "DUP 3 < OVER 0< AND IF 2* THEN", "DUP 7 AND OVER 12 AND OR IF 1- THEN",
    "DUP 300 U< OVER -5 > AND IF NEGATE THEN", "DUP -32768 = OVER 32767 > OR IF 3 + THEN", "DUP 255 U> IF 2/ THEN",
    "S>D D2* DROP", "DUP M* DROP", "S>D -1 M+ DROP", "1 5 WITHIN", "S>D D>S", "VA @ OVER VA ! VA !",
]


def gen_word(rnd, name, depth_target=3, callees=()):
    out, depth = [], 0

    def lit():
        return str(rnd.choice(CONSTS))

    def step(allow_ctrl):
        nonlocal depth
        r = rnd.random()
        if depth < 2 or r < 0.25:
            choice = rnd.random()
            if choice < 0.6:
                out.append(lit())
            elif choice < 0.8:
                out.append(rnd.choice(["VA @", "VB @", "VC C@"]))
            else:
                out.append("K")
            depth += 1
            return
        if r < 0.45:
            op = rnd.choice(BIN)
            out.append(op)
            depth -= 1
            return
        if r < 0.6:
            out.append(rnd.choice(UN))
            return
        if r < 0.78:
            ops = [("DUP", 1, 1), ("DROP", 1, -1), ("SWAP", 2, 0), ("OVER", 2, 1), ("NIP", 2, -1),
                   ("TUCK", 2, 1), ("ROT", 3, 0), ("-ROT", 3, 0), ("2DUP", 2, 2), ("2DROP", 2, -2)]
            ops = [o for o in ops if depth >= o[1]]
            op = rnd.choice(ops)
            out.append(op[0])
            depth += op[2]
            return
        if r < 0.84:
            out.append(rnd.choice(["VA !", "VB !", "VC C!", "VA +!"]))
            depth -= 1
            return
        if allow_ctrl and r < 0.94:
            # IF/ELSE/THEN with a balanced effect: consumes the flag, both branches +0
            out.append(rnd.choice(["0<", "0=", "", "5 >", "3 <"]))
            out.append("IF")
            out.append(f"{lit()} +")
            if rnd.random() < 0.5:
                out.append("ELSE")
                out.append(f"{lit()} XOR")
            out.append("THEN")
            depth -= 1
            return
        if r < 0.97 and depth >= 1:
            t = rnd.choice(TEMPLATES1)
            while STANDARD_ONLY and t in NONSTANDARD:
                t = rnd.choice(TEMPLATES1)
            out.append(t)
            return
        if callees and rnd.random() < 0.5:
            cname, cd = rnd.choice(callees)
            if rnd.random() < 0.4:                  # literal arguments: exercises pure-call folding
                lits = [str(rnd.choice([0, 1, 2, 3, 5, 7, 100, -1, -7, 300, 32767, -32768])) for _ in range(rnd.randint(1, 3))]
                out.append(" ".join(lits) + " " + cname)
                depth += len(lits) + cd
            else:
                out.append(rnd.choice([cname, f"['] {cname} EXECUTE", f"['] {cname} CATCH DROP"]))
                depth += cd
            return
        if depth >= 4 and rnd.random() < 0.5:
            out.append(rnd.choice(["2SWAP", "2OVER 2DROP", "3 PICK +", "2OVER NIP +"]))
            return
        if allow_ctrl and depth >= 1:
            n = rnd.randint(0, 4)
            out.append(f"{n} 0 ?DO I + LOOP" if rnd.random() < 0.5 else f"{n} 0 ?DO DUP I + VA +! LOOP")
            return
        out.append(lit())
        depth += 1

    for _ in range(rnd.randint(3, 18)):
        step(True)
        if depth < 1:
            out.append(lit())
            depth += 1
    while depth > depth_target:
        out.append(rnd.choice(["+", "XOR", "-", "NIP", "DROP"]))
        depth -= 1
    while depth < 1:
        out.append(lit())
        depth += 1
    return f": {name} " + " ".join(o for o in out if o) + " ;", depth

# templates outside Forth 2012: R@ inside DO ... LOOP reading a value pushed with >R before
# the loop. pkforth keeps the loop control elsewhere, so R@ sees that value; Forth850 keeps
# the index and limit on the return stack, so R@ gets loop data. Left out with --f850.
NONSTANDARD = {"DUP >R 3 0 DO R@ + LOOP R> -"}
STANDARD_ONLY = False


def gen_program(rnd, nwords=8):
    lines = ["VARIABLE VA  VARIABLE VB  VARIABLE VC  1234 VA !  -77 VB !  200 VC !", "42 CONSTANT K",
             "VARIABLE RP", ": R, ( x -- ) RP @ ! 2 RP +! ;",
             ": RSUM ( n -- n ) DUP 0> IF DUP 1- RECURSE + THEN ;",
             ": PMIX ( a b -- c ) 2DUP > IF - ELSE + THEN 3 * >R R@ 7 / R> XOR 2DUP 2DROP DUP 2/ + 5 MOD ;",
             ": PSUM ( n -- s ) 0 SWAP 0 ?DO I + I 3 AND IF 1+ THEN LOOP 1000 MIN ;",
             ": PDIV ( a b -- q ) DUP 0= IF DROP 1 THEN / ;"]
    calls, callees = [], []
    for i in range(nwords):
        w, d = gen_word(rnd, f"W{i}", 3, callees)
        if d <= 2:
            callees.append((f"W{i}", d))
        lines.append(w)
        calls.append(f"W{i} " + "R, " * d)
    lines.append(": MAIN PAD RP ! " + " ".join(calls) + " VA @ R, VB @ R, VC C@ R, ;")
    return "\n".join(lines) + "\n"


def run_f850(src, want):
    import f850
    pre = open(os.path.join(HERE, "f850compat.fs")).read().split("\n")
    r = f850.run(pre + src.split("\n") + ["MAIN"], dump=[(0x7B00, NRES * 2)], name="fuzz")
    if r.caught:
        return "Forth850: exception %d on line %d" % (r.caught[0][1], r.caught[0][0] - len(pre))
    got = r.dumps[0x7B00].hex().upper()
    return None if got == want else "Forth850 differs:\n    pkforth   %s\n    Forth850 %s" % (want, got)


def run_case(src, idx, keep=False, f850=False):
    os.makedirs(OUT, exist_ok=True)
    fs = os.path.join(OUT, f"f{idx}.fs")
    open(fs, "w").write(src)
    r = subprocess.run([os.path.join(FORTH, "pkforth"), "--run", "--dump", "7B00h", str(NRES * 2), fs],
                       capture_output=True, text=True)
    if r.returncode:
        return "host: " + r.stderr.strip()
    want = r.stdout.strip().splitlines()[-1]
    if f850:
        err = run_f850(src, want)
        if err:
            return err
    asm = os.path.join(OUT, f"f{idx}.asm")
    r = subprocess.run([os.path.join(FORTH, "pkforth"), "--no-break", *os.environ.get("PKFORTH_OPTS", "").split(), fs, "-o", asm], capture_output=True, text=True)
    if r.returncode:
        return "compile: " + r.stderr.strip()
    body = open(asm).read()
    open(asm, "w").write(f"; @setup w 7B00 {'00' * (NRES * 2)}\n; @expect mem 7B00 {want}\n" + body)
    try:
        fails, _, _ = runex.run(asm)
    except RuntimeError as e:
        return str(e)
    return "; ".join(fails) if fails else None


def main():
    args = [a for a in sys.argv[1:] if not a.startswith("--")]
    f850 = "--f850" in sys.argv
    global STANDARD_ONLY
    STANDARD_ONLY = f850
    n = int(args[0]) if len(args) > 0 else 50
    seed = int(args[1]) if len(args) > 1 else 1
    subprocess.run(["make", "-s", "-C", FORTH, "pkforth"], check=True)
    bad = 0
    for i in range(n):
        rnd = random.Random(seed * 100003 + i)
        src = gen_program(rnd)
        err = run_case(src, i, f850=f850)
        if err:
            bad += 1
            print(f"case {i}: {err}\n  source: {os.path.join(OUT, f'f{i}.fs')}")
    print(f"{n - bad}/{n} agree")
    sys.exit(1 if bad else 0)


if __name__ == "__main__":
    main()
