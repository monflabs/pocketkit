#!/usr/bin/env python3
"""A byte at a numeric address may be a register of the machine: each C@ and C! of it must stay in
the program, even when the compiler knows what was last read or written there.

    python3 pkforth/tests/io_reads.py
"""
import os, re, subprocess, sys, tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.dirname(HERE))
import build  # noqa: E402

PKFORTH = os.path.join(os.path.dirname(HERE), "pkforth")
TARGETS = ("z80", "ez80", "m68k", "lh5801", "6502", "6809", "8086", "c64", "pc1500")
ADDR = 53266
# (body, accesses to ADDR)
WORDS = [("$D012 C@ $D012 C@", 2), ("5 $D012 C! $D012 C@", 2), ("$D012 C@ V C! $D012 C@", 2),
         ("BEGIN $D012 C@ $D012 C@ = UNTIL", 2), ("$D012 C@ DROP $D012 C@ DROP", 2),
         ("V C@ $D012 C! $D012 C@ V C!", 2), ("$D012 C@ 7 = IF $D012 C@ V C! THEN", 2)]


def main():
    build.ensure_pkforth()
    bad = 0
    with tempfile.TemporaryDirectory() as tmp:
        src, out = os.path.join(tmp, "io.fs"), os.path.join(tmp, "io.asm")
        for body, want in WORDS:
            with open(src, "w") as f:
                f.write("VARIABLE V\n: MAIN %s ;\n" % body)
            for target in TARGETS:
                subprocess.run([PKFORTH, "--target", target, src, "-o", out], check=True)
                code = [re.sub(r";.*", "", line) for line in open(out)]
                n = sum(bool(re.search(r"(?<![\w-])(%d|-%d)\b" % (ADDR, 65536 - ADDR), line)) for line in code)
                if n != want:
                    bad += 1
                    print("FAIL  %s: %s: %d accesses, want %d" % (target, body, n, want))
    print("io_reads: %s" % ("%d failed" % bad if bad else "all passed on " + ", ".join(TARGETS)))
    return bad == 0


if __name__ == "__main__":
    sys.exit(0 if main() else 1)
