#!/usr/bin/env python3
"""Differential fuzzing: random straight-line and branching Forth words are run in the
compiler's own evaluator (pkforth --run) and as compiled Z80 code on a machine (z80sim by
default); the results, stored at PAD, must be identical.

    python3 pkforth/tests/fuzz.py [count] [seed] [--target ez80]

As a module: main(machine, check) runs the same programs on another machine, and check
(source, result hex) can compare them with a third engine; Sharp-PC-G850VS/forth/fuzz.py uses this
for rt850 and the real Forth850.
"""
import os, random, subprocess, sys

HERE = os.path.dirname(os.path.abspath(__file__))
FORTH = os.path.dirname(HERE)
BUILD = os.path.join(FORTH, "build")
OUT = os.path.join(BUILD, "fuzz")
sys.path.insert(0, HERE)
import machine  # noqa: E402

NRES = 48          # result cells at PAD

BIN = ["+", "-", "*", "AND", "OR", "XOR", "=", "<>", "<", ">", "U<", "U>", "MAX", "MIN"]
UN = ["1+", "1-", "2*", "2/", "NEGATE", "INVERT", "ABS", "0=", "0<", "0<>", "CELLS", "2+", "2-"]
CONSTS = [0, 1, 2, 3, 4, 5, 7, 8, 9, 10, 15, 16, 100, 255, 256, 1000, -1, -2, -3, -100, 32767, -32768, 12345]


TEMPLATES1 = [  # net stack effect 0, need depth >= 1
    "DUP >R 3 * R> +", ">R 5 R@ + R> XOR", "2 0 DO 3 0 DO J I * + LOOP LOOP", "10 0 DO I + 3 +LOOP",
    "0 10 DO I - -3 +LOOP", "7 /", "-3 MOD", "3 LSHIFT", "2 RSHIFT", "3 7 */", "15 AND RSUM", "15 AND 7 SWAP PTRIM + 6 9 PTRIM NIP -",
    "DUP 0< IF NEGATE THEN", "BEGIN DUP 100 > WHILE 2/ REPEAT", "5 0 DO DUP I = IF LEAVE THEN 1+ LOOP",
    "7 >R 3 BEGIN SWAP R> 1+ DUP >R XOR SWAP 1- DUP 0= UNTIL DROP R> +",      # a value round a loop
    "DUP >R 4 BEGIN R> 3 + >R 1- DUP 0= UNTIL DROP R> XOR",
    "5 >R 3 BEGIN R@ VA +! R> 2* DUP >R VC C! 1- DUP 0= UNTIL R> + +",
    "DUP >R 3 BEGIN DUP 1 = IF R> 1+ >R ELSE R> 2* >R THEN 1- DUP 0= UNTIL DROP R> -",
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
    # / MOD /MOD by a power of two, alone and with the dividend still on the stack
    "2 /", "8 /", "128 /", "256 /", "1024 /", "4 MOD", "16 MOD", "256 MOD", "DUP 4 /MOD + XOR", "DUP 16 / +",
    "DUP 32 MOD -", "DUP DUP 256 /MOD XOR + +", "DUP >R 64 / R> 64 MOD +", "VA @ 8 MOD +", "VB @ 2 /MOD + -",
    # loops with the test at the top, nested or left early, and values found by ?DUP
    "15 AND 0 SWAP BEGIN DUP 0> WHILE TUCK + SWAP 1- REPEAT DROP", "?DUP IF 3 + ELSE 9 THEN", "7 AND ?DUP 0= IF 5 THEN",
    "BEGIN DUP 40 > WHILE 3 - 2 / REPEAT", "0 SWAP BEGIN 2DUP < WHILE 3 / SWAP 2 + SWAP REPEAT -",
    "7 AND BEGIN DUP WHILE 1- DUP 3 = IF 1- THEN REPEAT 5 +", "DUP 0= IF 1+ THEN 12 SWAP BEGIN ?DUP WHILE TUCK MOD REPEAT",
    "S>D 2DUP D0= IF 1+ THEN +", "S>D DABS +", "S>D 2DUP D0= XOR XOR",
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
            while STANDARD_ONLY and t in NONSTANDARD or WIDE and t in WRAPS:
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
        if allow_ctrl and depth >= 1 and rnd.random() < 0.3:
            t = rnd.choice(TABLES)
            while STANDARD_ONLY and t in NONSTANDARD:
                t = rnd.choice(TABLES)
            out.append(t)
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
# the index and limit on the return stack, so R@ gets loop data. Left out when standard_only is set (a comparison with Forth850).
NONSTANDARD = {"DUP >R 3 0 DO R@ + LOOP R> -", ">R 0 6 0 DO TB I CELLS + @ R@ XOR + LOOP R> +"}
# loops over the table TB (16 cells, cleared at compile time) whose I is only an address in it,
# which a back end may run on the address (strength reduction): cells and bytes, constant and
# variable counts, DO and ?DO, the base before or after I, a nested loop, >R across one.
# Net stack effect 0, need depth >= 1.
TABLES = [
    "DUP 8 0 DO DUP TB I CELLS + ! 1+ LOOP DROP", "0 8 0 DO TB I CELLS + @ + LOOP +",
    "DUP 7 AND 0 ?DO DUP TB I CELLS + +! LOOP", "DUP 15 AND 0 ?DO I TB + C@ + LOOP",
    "0 16 4 DO TB I + C@ XOR LOOP +", "DUP 3 AND 1+ 0 DO TB I 2* + @ + LOOP",
    "0 4 0 DO 4 0 DO TB I CELLS + @ J + + LOOP LOOP +", ">R 0 6 0 DO TB I CELLS + @ R@ XOR + LOOP R> +",
    "DUP 5 AND 0 ?DO DUP TB I + C! LOOP", "VC C@ 7 AND 8 + 2 ?DO I CELLS TB + @ XOR LOOP",
    "0 9 0 DO TB I CELLS + @ OVER > IF 1+ THEN LOOP +", "3 9 2 DO TB I CELLS + DUP @ ROT + DUP ROT ! LOOP +",
    "0 15 0 DO TB I CELLS + DUP @ SWAP CELL+ @ < IF I + THEN LOOP +", "0 12 0 DO I CELLS TB + @ I XOR + LOOP +",
    "DUP 7 AND 1+ 0 DO TB I CELLS + @ 5 > IF LEAVE THEN 1+ LOOP", "0 8 0 DO TB I CELLS + @ TB I CELLS + ! 1+ LOOP +",
    "5 0 DO 1+ LOOP", "0 3 0 DO 5 0 DO 1+ TB I CELLS + @ + LOOP LOOP +", "6 0 DO DUP VA +! LOOP",
]
STANDARD_ONLY = False
WIDE = False            # cells wider than 16 bits: no template in WRAPS
# loops that can wrap around: 65534 turns with 16-bit cells, 2^24 - 2 with 24 and 2^32 - 2 with
# 32, too long to run (PSUM counts up to its argument, which may be -2)
WRAPS = {"DUP 5 AND 2 SWAP ?DO 7 XOR LOOP", "DUP PSUM DROP"}


def gen_program(rnd, nwords=8):
    lines = ["VARIABLE VA  VARIABLE VB  VARIABLE VC  1234 VA !  -77 VB !  200 VC !", "42 CONSTANT K",
             "VARIABLE RP", ": R, ( x -- ) RP @ ! 1 CELLS RP +! ;",
             "CREATE TB 16 CELLS ALLOT  TB 16 CELLS 0 FILL",
             ": RSUM ( n -- n ) DUP 0> IF DUP 1- RECURSE + THEN ;",
             ": PMIX ( a b -- c ) 2DUP > IF - ELSE + THEN 3 * >R R@ 7 / R> XOR 2DUP 2DROP DUP 2/ + 5 MOD ;",
             ": PSUM ( n -- s ) 0 SWAP 0 ?DO I + I 3 AND IF 1+ THEN LOOP 1000 MIN ;",
             ": PTRIM ( a n -- a n ) BEGIN DUP 0> WHILE 2DUP + 1- 3 AND WHILE 1- REPEAT THEN ;",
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


def run_case(src, idx, m, check=None, out=OUT):
    """None if the evaluator and the machine (and check, if given) agree, else a message."""
    os.makedirs(out, exist_ok=True)
    fs = os.path.join(out, "f%d.fs" % idx)
    open(fs, "w").write(src)
    r = subprocess.run([machine.PKFORTH, *m.options, "--run",
                        "--dump", "%Xh" % m.pad, str(NRES * m.cell_bits // 8), fs], capture_output=True, text=True)
    if r.returncode:
        return "host: " + r.stderr.strip()
    want = r.stdout.strip().splitlines()[-1]
    if check:
        err = check(src, want)
        if err:
            return err
    asm = os.path.join(out, "f%d.asm" % idx)
    r = subprocess.run([machine.PKFORTH, *m.options, "--no-break",
                        *os.environ.get("PKFORTH_OPTS", "").split(), fs, "-o", asm], capture_output=True, text=True)
    if r.returncode:
        return "compile: " + r.stderr.strip()
    try:
        res = m.run(asm, dumps=[(m.pad, NRES * m.cell_bits // 8)])
    except (RuntimeError, ValueError) as e:
        return str(e)
    if res.status != "returned":
        return "the program did not return (%s)" % res.status
    got = res.dumps[m.pad].hex().upper()
    return None if got == want else "%s differs:\n    evaluator %s\n    %-9s %s" % (m.name, want, m.name, got)


def main(m=None, check=None, standard_only=False, out=OUT):
    """count and seed from the command line; standard_only leaves out the templates that
    need pkforth's extensions (for a comparison with Forth850)."""
    global STANDARD_ONLY, WIDE
    STANDARD_ONLY = standard_only
    argv = sys.argv[1:]
    if "--target" in argv:              # on another of pkforth's machines
        i = argv.index("--target")
        m = machine.for_target(argv[i + 1])
        if m.pad is None:
            sys.exit("fuzz: %s has no fixed PAD for the results" % m.name)
        out = os.path.join(out, m.key)
        del argv[i:i + 2]
    m = m or machine.Z80Sim()
    WIDE = m.cell_bits > 16
    args = [a for a in argv if not a.startswith("--")]
    n = int(args[0]) if len(args) > 0 else 50
    seed = int(args[1]) if len(args) > 1 else 1
    machine.build.ensure_pkforth()
    bad = 0
    for i in range(n):
        rnd = random.Random(seed * 100003 + i)
        src = gen_program(rnd)
        err = run_case(src, i, m, check, out)
        if err:
            bad += 1
            print("case %d: %s\n  source: %s" % (i, err, os.path.join(out, "f%d.fs" % i)))
    print("%d/%d agree (evaluator and %s%s)" % (n - bad, n, m.name, check and ", " + getattr(check, "label", "check") or ""))
    return bad == 0


if __name__ == "__main__":
    sys.exit(0 if main() else 1)
