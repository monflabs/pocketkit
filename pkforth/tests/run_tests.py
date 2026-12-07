#!/usr/bin/env python3
"""Compile each pkforth/tests/*.fs with pkforth and run it on rt850 (tools/runex.py).

    python3 pkforth/tests/run_tests.py            # all tests
    python3 pkforth/tests/run_tests.py arith -v   # tests whose name contains "arith", verbose

Directives in the Forth source become runex directives in the generated assembly:
    \\ expect text 0 "HELLO"   ->  ; @expect text 0 "HELLO"
    \\ setup ..., \\ keys ..., \\ max ..., \\ timer, \\ jump   (same as runex.py)
    \\ pkforth --no-break      extra compiler options
    \\ error                  the program must NOT compile (compile-error test)
"""
import os, re, subprocess, sys

HERE = os.path.dirname(os.path.abspath(__file__))
FORTH = os.path.dirname(HERE)
ROOT = os.path.dirname(FORTH)
OUT = os.path.join(ROOT, "build", "pkforth")
sys.path.insert(0, os.path.join(ROOT, "tools"))
import runex  # noqa: E402

DIRECTIVES = ("expect", "setup", "keys", "max", "timer", "jump", "snapshot")


def build_pkforth():
    r = subprocess.run(["make", "-s", "-C", FORTH, "pkforth"], capture_output=True, text=True)
    if r.returncode:
        sys.exit("cannot build pkforth:\n" + r.stdout + r.stderr)


def run_one(path, verbose):
    name = os.path.splitext(os.path.basename(path))[0]
    src = open(path, encoding="utf-8").read()
    directives, opts, want_error = [], [], False
    for line in src.splitlines():
        m = re.match(r"\s*\\\s+(\w+)\b\s*(.*?)\s*$", line)
        if not m:
            continue
        k, v = m.groups()
        if k in DIRECTIVES:
            directives.append(f"; @{k} {v}".rstrip())
        elif k == "pkforth":
            opts += v.split()
        elif k == "error":
            want_error = True
    os.makedirs(OUT, exist_ok=True)
    asm = os.path.join(OUT, name + ".asm")
    opts += os.environ.get("PKFORTH_OPTS", "").split()      # e.g. PKFORTH_OPTS=--size
    r = subprocess.run([os.path.join(FORTH, "pkforth"), *opts, path, "-o", asm], capture_output=True, text=True)
    if want_error:
        return ([] if r.returncode else ["compiled, but a compile error was expected"]), r.stderr
    if r.returncode:
        return ["compile failed:\n" + r.stderr], ""
    body = open(asm, encoding="utf-8").read()
    with open(asm, "w", encoding="utf-8") as f:
        f.write("\n".join(directives) + "\n" + body)
    try:
        fails, screen, out = runex.run(asm, verbose)
    except RuntimeError as e:
        return [str(e)], ""
    return fails, out


def main():
    args = [a for a in sys.argv[1:] if not a.startswith("-")]
    verbose = "-v" in sys.argv
    build_pkforth()
    tests = sorted(f for f in os.listdir(HERE) if f.endswith(".fs"))
    if args:
        tests = [t for t in tests if any(a in t for a in args)]
    bad = 0
    for t in tests:
        fails, _ = run_one(os.path.join(HERE, t), verbose)
        print(("ok    " if not fails else "FAIL  ") + t)
        for f in fails:
            print("      " + f)
        bad += bool(fails)
    print(f"{len(tests) - bad}/{len(tests)} passed")
    sys.exit(1 if bad else 0)


if __name__ == "__main__":
    main()
