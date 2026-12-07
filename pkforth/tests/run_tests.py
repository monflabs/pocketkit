#!/usr/bin/env python3
"""Compile each pkforth/tests/*.fs and run it on a machine (z80sim by default).

    python3 pkforth/tests/run_tests.py            # all tests, on z80sim (--target z80)
    python3 pkforth/tests/run_tests.py arith -v   # tests whose name contains "arith", verbose

Directives in the Forth source:
    \\ expect text 0 "HELLO"   output line 0 (on a machine with a screen: screen row 0) is HELLO
    \\ expect mem FB00 0102    memory at FB00h holds these bytes after the run
    \\ pkforth --size          extra compiler options
    \\ error                   the program must NOT compile (compile-error test)
    \\ setup ...               a machine-specific setup command (only machines that have it)

The tests here are for any target. Other folders run them on their own machine and add
their own tests: main(machine, dirs) (see Sharp-PC-850VS/forth/run_tests.py).
"""
import os, re, subprocess, sys

HERE = os.path.dirname(os.path.abspath(__file__))
FORTH = os.path.dirname(HERE)
BUILD = os.path.join(FORTH, "build")
sys.path.insert(0, HERE)
import machine  # noqa: E402


def build_pkforth():
    r = subprocess.run(["make", "-s", "-C", FORTH, "pkforth"], capture_output=True, text=True)
    if r.returncode:
        sys.exit("cannot build pkforth:\n" + r.stdout + r.stderr)


def run_one(path, m, out, verbose):
    name = os.path.splitext(os.path.basename(path))[0]
    src = open(path, encoding="utf-8").read()
    expects, setup, opts, want_error = [], [], [], False
    for line in src.splitlines():
        mt = re.match(r"\s*\\\s+(\w+)\b\s*(.*?)\s*$", line)
        if not mt:
            continue
        k, v = mt.groups()
        if k == "expect":
            expects.append(v)
        elif k == "setup":
            setup.append(v)
        elif k == "pkforth":
            opts += v.split()
        elif k == "error":
            want_error = True
    os.makedirs(out, exist_ok=True)
    asm = os.path.join(out, name + ".asm")
    opts = ["--target", m.target] + opts + os.environ.get("PKFORTH_OPTS", "").split()   # e.g. PKFORTH_OPTS=--size
    r = subprocess.run([os.path.join(FORTH, "pkforth"), *opts, path, "-o", asm], capture_output=True, text=True)
    if want_error:
        return [] if r.returncode else ["compiled, but a compile error was expected"]
    if r.returncode:
        return ["compile failed:\n" + r.stderr]
    dumps = []
    for e in expects:
        w = e.split()
        if w[0] == "mem":
            dumps.append((int(w[1], 16), len("".join(w[2:])) // 2))
    try:
        res = m.run(asm, dumps=dumps, setup=setup)
    except (RuntimeError, ValueError) as e:
        return [str(e)]
    fails = [] if res.status == "returned" else ["program did not return (%s)" % res.status]
    for e in expects:
        w = e.split()
        if w[0] == "text":
            row, txt = int(w[1]), re.search(r'"(.*)"', e).group(1)
            got = res.lines[row].rstrip() if row < len(res.lines) else ""
            if got != txt.rstrip():
                fails.append("line %d: got %r, want %r" % (row, got, txt))
        elif w[0] == "mem":
            got = res.dumps.get(int(w[1], 16), b"").hex().upper()
            want = "".join(w[2:]).upper()
            if got != want:
                fails.append("mem %s: got %s, want %s" % (w[1], got, want))
        else:
            fails.append("unknown expectation: " + e)
    if verbose:
        print("  " + "\n  ".join("|%s|" % l for l in res.lines))
        print("  %s states=%d, %d bytes" % (res.status, res.states, res.size))
    return fails


def main(m=None, dirs=None, out=None):
    """Run the tests of dirs (default: this folder) on machine m (default: z80sim)."""
    m = m or machine.Z80Sim()
    dirs = dirs or [HERE]
    out = out or os.path.join(BUILD, "tests")
    args = [a for a in sys.argv[1:] if not a.startswith("-")]
    verbose = "-v" in sys.argv
    build_pkforth()
    tests = sorted(os.path.join(d, f) for d in dirs for f in os.listdir(d) if f.endswith(".fs"))
    if args:
        tests = [t for t in tests if any(a in os.path.basename(t) for a in args)]
    bad = 0
    for t in tests:
        fails = run_one(t, m, out, verbose)
        print(("ok    " if not fails else "FAIL  ") + os.path.relpath(t, os.path.dirname(FORTH)))
        for f in fails:
            print("      " + f)
        bad += bool(fails)
    print("%d/%d passed on %s (--target %s)" % (len(tests) - bad, len(tests), m.name, m.target))
    return bad == 0


if __name__ == "__main__":
    sys.exit(0 if main() else 1)
