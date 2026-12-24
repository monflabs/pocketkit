#!/usr/bin/env python3
"""Check that pkforth cuts no long text short in what it writes.

    python3 pkforth/tests/long_text.py

A source line of over 600 characters, with words past its 300th column, compiled with
--comments lines and --comments code: the source line's comment holds the whole line, and
the comment above each snippet the exact words, however far along the line they are (both
used to be cut at 200 and 255 characters). Then two names of 281 characters that differ only
in the last must be two words, in the evaluator (tests/long_names.fs runs such names on every
machine).
"""
import os, subprocess, sys, tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import machine  # noqa: E402

FAILED = []


def report(ok, what, detail=""):
    print(("ok    " if ok else "FAIL  ") + what)
    if not ok:
        if detail:
            print("      " + detail[:300])
        FAILED.append(what)


def compile_asm(src, *opts):
    with tempfile.TemporaryDirectory() as d:
        fs, asm = os.path.join(d, "t.fs"), os.path.join(d, "t.asm")
        open(fs, "w").write(src)
        r = subprocess.run([machine.PKFORTH, "--target", "z80", *opts, fs, "-o", asm], capture_output=True, text=True)
        return r, (open(asm).read() if os.path.exists(asm) else "")


def main():
    machine.build.ensure_pkforth()
    pad = " ".join(["1 DROP"] * 50)                     # 349 characters of code before the words
    line = ": MAIN ( -- ) " + pad + " 1234 EMIT-ME 5678 EMIT-ME ;  \\ " + "c" * 200
    src = ": EMIT-ME ( n -- ) . ;\n" + line + "\n"
    r, asm = compile_asm(src, "--comments", "lines")
    report(r.returncode == 0 and ("; 2  " + line.strip()) in asm, "--comments lines: a line of %d characters whole" % len(line),
           r.stderr)
    r, asm = compile_asm(src, "--comments", "code")
    report(r.returncode == 0 and "1234 EMIT-ME" in asm and "5678 EMIT-ME" in asm,
           "--comments code: the words at column %d and on" % line.index("1234"), r.stderr)
    a, b = "n" * 280 + "a", "n" * 280 + "b"
    with tempfile.TemporaryDirectory() as d:
        fs = os.path.join(d, "t.fs")
        open(fs, "w").write(": %s 1 ;\n: %s 2 ;\n: MAIN %s . %s . ;\n" % (a, b, a, b))
        r = subprocess.run([machine.PKFORTH, "--target", "z80", "--run", fs], capture_output=True, text=True)
    report(r.returncode == 0 and r.stdout.split() == ["1", "2"],
           "two names of 281 characters that differ in the last are two words", r.stdout + r.stderr)
    print("long_text: " + ("all passed" if not FAILED else "%d FAILED" % len(FAILED)))
    return 1 if FAILED else 0


if __name__ == "__main__":
    sys.exit(main())
