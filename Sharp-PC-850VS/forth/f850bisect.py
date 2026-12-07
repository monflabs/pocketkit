#!/usr/bin/env python3
"""Find where a fuzz program first differs between pkforth --run and Forth850.

    python3 Sharp-PC-850VS/forth/f850bisect.py Sharp-PC-850VS/build/forth/fuzz/f53.fs W5

The word is cut after each token where no control structure is open; MAIN then stores the
whole stack (depth first) at PAD, and both engines must agree."""
import os, subprocess, sys
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import f850  # noqa: E402

OPEN = {"IF": 1, "DO": 1, "?DO": 1, "BEGIN": 1, "THEN": -1, "LOOP": -1, "+LOOP": -1, "REPEAT": -1, "UNTIL": -1, "AGAIN": -1}
RSTACK = {">R": 1, "R>": -1, "2>R": 1, "2R>": -1}
DUMP = ": SNAP DEPTH DUP PAD ! 0 ?DO PAD I 1+ CELLS + ! LOOP ;"


def both(src):
    os.makedirs(f850.WORK, exist_ok=True)
    fs = os.path.join(f850.WORK, "bisect.fs")
    open(fs, "w").write(src)
    r = subprocess.run([os.path.join(f850.rm.PKFORTH, "pkforth"), "--target", "g850", "--run", "--dump", "7B00h", "24", fs],
                       capture_output=True, text=True)
    a = r.stdout.strip().splitlines()[-1] if r.returncode == 0 else "error: " + r.stderr.strip()
    pre = open(os.path.join(HERE, "f850compat.fs")).read().split("\n")
    res = f850.run(pre + src.split("\n") + ["MAIN"], dump=[(0x7B00, 24)], name="bisect")
    b = res.dumps[0x7B00].hex().upper() if not res.caught else "exception %s" % (res.caught,)
    return a, b


def main():
    path, word = sys.argv[1], sys.argv[2].upper()
    lines = open(path).read().rstrip("\n").split("\n")
    i = next(k for k, l in enumerate(lines) if l.upper().startswith(": %s " % word))
    toks = lines[i].split()[2:-1]
    calls = lines[-1].split()[5:]                              # ": MAIN PAD RP ! ..."
    before = " ".join(calls[:calls.index(word)])
    depth = rdepth = 0
    for k in range(1, len(toks) + 1):
        depth += OPEN.get(toks[k - 1].upper(), 0)
        rdepth += RSTACK.get(toks[k - 1].upper(), 0)
        if depth or rdepth or toks[k - 1].upper() in ("ELSE", "WHILE"):
            continue
        test = lines[:i] + [": %s %s ;" % (word, " ".join(toks[:k]))] + [DUMP, ": MAIN PAD RP ! %s %s SNAP ;" % (before, word)]
        a, b = both("\n".join(test) + "\n")
        if a.startswith("error") and "address" in a:
            continue                     # an address on the stack: the evaluator cannot store it
        print("%s %-50s pkforth %s" % ("  " if a == b else "<>", " ".join(toks[:k])[-50:], a[:40]))
        if a != b:
            print("   %-50s Forth850 %s" % ("", b[:40]))
            return


if __name__ == "__main__":
    main()
