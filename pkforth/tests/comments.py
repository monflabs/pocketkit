#!/usr/bin/env python3
"""The Forth source in the assembly's comments (--comments): the instructions are the same in all
three modes, each inlined word is enclosed in a Begin and an End that nest, with one bar for each
word around a line, and a word that gives no code has neither.

    python3 pkforth/tests/comments.py [OTHER-PKFORTH]     (also: the same instructions as that one)
"""
import glob, os, re, subprocess, sys, tempfile
from concurrent.futures import ThreadPoolExecutor

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.dirname(HERE))
import build  # noqa: E402

PKFORTH = os.path.join(os.path.dirname(HERE), "pkforth")
TARGETS = ("z80", "ez80", "m68k", "lh5801", "6502", "6809", "8086", "hd61700", "g850", "c64")
SQUARES = """: SQUARE ( n -- n*n ) DUP * ;
: SUM ( a b -- n ) SQUARE SWAP SQUARE + ;
: NOTHING ;
: MAIN ( -- ) 3 0 DO I NOTHING
  I 1+ SUM . LOOP ;
"""
LINES = ["; : MAIN ( -- ) 3 0 DO I NOTHING", "; >>> Begin Inlining word: SUM   (squares.fs)", "; | : SUM ( a b -- n ) SQUARE SWAP SQUARE + ;",
         "; | >>> Begin Inlining word: SQUARE   (squares.fs)", "; | | : SQUARE ( n -- n*n ) DUP * ;",
         "; | <<< End Inlining: SQUARE", "; <<< End Inlining: SUM", "; I 1+ SUM . LOOP ;   (continued)"]


def compile_asm(exe, target, path, mode, out):
    r = subprocess.run([exe, "--target", target, "--comments", mode, path, "-o", out], capture_output=True, text=True)
    return open(out).read() if r.returncode == 0 else None


def code(asm):
    """the lines without the comments that are alone on a line"""
    return [line for line in asm.split("\n") if line.strip() and not line.startswith(";")]


def nesting(asm):
    """what is wrong with the blocks of the inlined words, or None"""
    names = []                                              # the open words
    for line in asm.split("\n"):
        begin = re.match(r"; ((?:\| )*)>>> Begin Inlining word: (\S+)", line)
        end = re.match(r"; ((?:\| )*)<<< End Inlining: (\S+)$", line)
        if begin:
            if len(begin[1]) != 2 * len(names):
                return "bars: " + line
            names.append(begin[2])
        elif end:
            if not names or names.pop() != end[2] or len(end[1]) != 2 * len(names):
                return "does not match its Begin: " + line
        elif line.startswith("; ----") or line.startswith("; ===="):
            if names:
                return "not closed: " + names[-1]
    return "not closed: " + names[-1] if names else None


def check(job):
    target, path, other = job
    bad = []
    with tempfile.TemporaryDirectory() as tmp:
        asm = {m: compile_asm(PKFORTH, target, path, m, os.path.join(tmp, "x.asm")) for m in ("none", "lines", "code")}
        if asm["none"] is None:                             # not for this target
            return 0, bad
        for mode in ("lines", "code"):
            if code(asm[mode]) != code(asm["none"]):
                bad.append("%s: %s: --comments %s changes the instructions" % (target, os.path.basename(path), mode))
            wrong = nesting(asm[mode])
            if wrong:
                bad.append("%s: %s: --comments %s: %s" % (target, os.path.basename(path), mode, wrong))
        if other:
            before = compile_asm(other, target, path, "lines", os.path.join(tmp, "y.asm"))
            if before is None or code(before) != code(asm["lines"]):
                bad.append("%s: %s: not the instructions of %s" % (target, os.path.basename(path), other))
    return 1, bad


def main():
    build.ensure_pkforth()
    other = sys.argv[1] if len(sys.argv) > 1 else None
    files = sorted(glob.glob(os.path.join(HERE, "*.fs")) + glob.glob(os.path.join(HERE, "bench", "*.fs")))
    with ThreadPoolExecutor(os.cpu_count()) as pool:
        results = list(pool.map(check, [(t, f, other) for t in TARGETS for f in files]))
    bad = [b for r in results for b in r[1]]
    with tempfile.TemporaryDirectory() as tmp:
        path = os.path.join(tmp, "squares.fs")
        open(path, "w").write(SQUARES)
        lines = compile_asm(PKFORTH, "z80", path, "lines", os.path.join(tmp, "s.asm")).split("\n")
        bad += ["squares.fs: missing: " + want for want in LINES if want not in lines]
        bad += ["squares.fs: a word with no code is announced: " + line for line in lines if "NOTHING" in line and "Inlining" in line]
    for b in bad:
        print("FAIL  " + b)
    print("comments: %s" % ("%d failed" % len(bad) if bad else "%d programs, all passed" % sum(r[0] for r in results)))
    return not bad


if __name__ == "__main__":
    sys.exit(0 if main() else 1)
