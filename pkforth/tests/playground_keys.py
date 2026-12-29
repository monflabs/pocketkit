#!/usr/bin/env python3
"""Check --playground: the input words of the plain machines, and their emulators' --keys.

    python3 pkforth/tests/playground_keys.py

On each plain machine that has the option: KEY, GETKEY, KEY?, INKEY, KEY-CLEAR and ACCEPT with
keys typed, and a program that still waits when none is left. Then the errors: a machine that
has no --playground, and KEY without the option, whose message names it.
"""
import os, subprocess, sys, tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import machine  # noqa: E402

TARGETS = ["z80", "ez80", "m68k", "lh5801", "6502", "6809", "8086", "8086-small", "80186", "hd61700"]

ACCEPT = "CREATE B 9 ALLOT : MAIN B %d ACCEPT . B 5 TYPE KEY . ;"
CASES = [                   # program, keys, output, how it ends
    (": MAIN KEY . GETKEY . ;", "Az", "65 122 ", "returned"),
    (": MAIN KEY? . KEY DROP KEY? . ;", "A", "-1 0 ", "returned"),
    (": MAIN INKEY . INKEY . KEY? . ;", "A", "65 0 0 ", "returned"),
    (": MAIN KEY-CLEAR KEY? . INKEY . ;", "ABC", "0 0 ", "returned"),
    (": MAIN KEY . ;", "\xff", "255 ", "returned"),
    (": MAIN KEY EMIT KEY EMIT ;", "A", "A", "waiting"),
    (": MAIN BEGIN KEY DUP EMIT '!' = UNTIL ;", "ab!c", "ab!", "returned"),
    (ACCEPT % 9, "hello\rZ", "hello5 hello90 ", "returned"),
    (ACCEPT % 9, "helpx\b\b\blo\b\b\bhello\rZ", "helpx\b \b\b \b\b \blo\b \b\b \b\b \bhello6 hhell90 ", "returned"),
    (ACCEPT % 5, "\bhello, you\rZ", "hello5 hello90 ", "returned"),     # nothing to erase; full
    (ACCEPT % 9, "he\x01l\tlo\rZ", "hello5 hello90 ", "returned"),      # control characters are ignored
    (ACCEPT % 9, "hel", "hel", "waiting"),
    # the stack, a loop's counters and locals of the return stack around the words
    (": MAIN 11 22 33 4 0 DO I KEY + . LOOP . . . ;", "AAAA", "65 66 67 68 33 22 11 ", "returned"),
    (": MAIN 11 22 3 0 DO KEY? INKEY KEY? . . . KEY-CLEAR LOOP . . ;", "AB", "-1 65 -1 0 0 0 0 0 0 22 11 ", "returned"),
    (": W 7 >R KEY R> KEY SWAP . . . ; : MAIN 5 W . ;", "AB", "7 66 65 5 ", "returned"),
    (": N DUP IF KEY EMIT 1- RECURSE ELSE DROP THEN ; : MAIN 9 3 N . ;", "xyz", "xyz9 ", "returned"),
]


def compile(target, source, out, *options):
    src = os.path.splitext(out)[0] + ".fs"
    with open(src, "w") as f:
        f.write(source + "\n")
    return subprocess.run([machine.PKFORTH, "--target", target, *options, src, "-o", out], capture_output=True, text=True)


def main():
    bad = 0

    def check(what, got, want):
        nonlocal bad
        if got != want:
            bad += 1
            print("FAIL %s\n  got  %r\n  want %r" % (what, got, want))

    with tempfile.TemporaryDirectory() as tmp:
        out = os.path.join(tmp, "t.bin")
        for target in TARGETS:
            m = machine.MACHINES[target]()
            for options in ([], ["--size"], ["--no-opt"]):
                for source, keys, output, how in CASES:
                    what = "%s: %s with %r" % (" ".join([target, *options]), source, keys)
                    r = compile(m.target, source, out, "--playground", *m.options[2:], *options)
                    if r.returncode:
                        check(what, r.stderr, "")
                        continue
                    arg = "".join(c if " " < c < "\x7f" and c != "<" else "<%d>" % ord(c) for c in keys)
                    r = subprocess.run([m.sim(), *m.sim_args, "--max", "100000000", "--keys", arg, out], capture_output=True)
                    check(what, (r.stdout.decode("latin-1"), r.stderr.decode("latin-1").split()[1]), (output, how))
            r = compile(m.target, ": MAIN KEY . ;", out)
            check(target + ": KEY without --playground", r.returncode != 0 and ", or with --playground" in r.stderr, True)
        for target in ("g850", "c64", "dos"):
            r = compile(target, ": MAIN 1 . ;", out, "--playground")
            check(target + " --playground", (r.returncode, "not for --target " + target in r.stderr), (2, True))
            r = compile(target, ": MAIN AT-XY? ;", out)
            check(target + ": no hint", "--playground" in r.stderr, False)
    print("keys: %s" % ("%d failures" % bad if bad else "all passed on " + ", ".join(TARGETS)))
    return bad == 0


if __name__ == "__main__":
    sys.exit(0 if main() else 1)
