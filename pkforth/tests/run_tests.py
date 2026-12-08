#!/usr/bin/env python3
"""Compile each pkforth/tests/*.fs and run it on a machine (z80sim by default).

    python3 pkforth/tests/run_tests.py            # all tests, on z80sim (--target z80)
    python3 pkforth/tests/run_tests.py arith -v   # tests whose name contains "arith", verbose

Directives in the Forth source:
    \\ expect text 0 "HELLO"   output line 0 (on a machine with a screen: screen row 0) is HELLO
    \\ expect text 0 10 "HI"   the same, from column 10 (the columns before hold graphics)
    \\ expect mem FB00 0102    memory at FB00h holds these bytes after the run
    \\ pkforth --size          extra compiler options
    \\ expect pixel X Y V     LCD pixel (X, Y) is V (machines with an LCD)
    \\ expect out PORT        port PORT (hex) was written (machines that count port writes)
    \\ expect beeps           the speaker sounded (rt850)
    \\ expect halt            the program ends in HALT instead of returning (POWER-OFF)
    \\ expect size-max N      the program is at most N bytes (decimal)
    \\ error [MESSAGE]         the program must NOT compile (compile-error test); each MESSAGE
                              given must appear in the compiler's errors
    \\ setup ...               a machine-specific setup command (only machines that have it)

The tests here are for any target. Other folders run them on their own machine and add
their own tests: main(machine, dirs) (see Sharp-PC-G850VS/forth/run_tests.py).
"""
import os, re, subprocess, sys

HERE = os.path.dirname(os.path.abspath(__file__))
FORTH = os.path.dirname(HERE)
BUILD = os.path.join(FORTH, "build")
sys.path.insert(0, HERE)
import machine  # noqa: E402


def build_pkforth():
    machine.build.ensure_pkforth()


def run_one(path, m, out, verbose):
    name = os.path.splitext(os.path.basename(path))[0]
    src = open(path, encoding="utf-8").read()
    expects, setup, opts, want_error, messages = [], [], [], False, []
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
            if v:
                messages.append(v)
    os.makedirs(out, exist_ok=True)
    asm = os.path.join(out, name + ".asm")
    opts = ["--target", m.target] + opts + os.environ.get("PKFORTH_OPTS", "").split()   # e.g. PKFORTH_OPTS=--size
    r = subprocess.run([machine.PKFORTH, *opts, path, "-o", asm], capture_output=True, text=True)
    if want_error:
        if not r.returncode:
            return ["compiled, but a compile error was expected"]
        return ["no error %r in:\n%s" % (msg, r.stderr) for msg in messages if msg not in r.stderr]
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
    want_halt = any(e.split()[0] == "halt" for e in expects)
    if want_halt:
        fails = [] if res.status == "halt" else ["program did not end in HALT (%s)" % res.status]
    else:
        fails = [] if res.status == "returned" else ["program did not return (%s)" % res.status]
    for e in expects:
        w = e.split()
        if w[0] == "text":
            row, txt = int(w[1]), re.search(r'"(.*)"', e).group(1)
            col = int(w[2]) if w[2].isdigit() else 0
            got = res.lines[row][col:].rstrip() if row < len(res.lines) else ""
            if got != txt.rstrip():
                fails.append("line %d: got %r, want %r" % (row, got, txt))
        elif w[0] == "mem":
            got = res.dumps.get(int(w[1], 16), b"").hex().upper()
            want = "".join(w[2:]).upper()
            if got != want:
                fails.append("mem %s: got %s, want %s" % (w[1], got, want))
        elif w[0] == "pixel":
            if res.lcd is None:
                fails.append("%s has no LCD for: %s" % (m.name, e))
            elif res.pixel(int(w[1]), int(w[2])) != int(w[3]):
                fails.append("pixel %s,%s: got %d, want %s" % (w[1], w[2], res.pixel(int(w[1]), int(w[2])), w[3]))
        elif w[0] == "out":
            if res.ports is None:
                fails.append("%s does not count port writes: %s" % (m.name, e))
            elif int(w[1], 16) not in res.ports:
                fails.append("port %s was not written" % w[1])
        elif w[0] == "beeps":
            if res.beeps is None:
                fails.append("%s has no speaker: %s" % (m.name, e))
            elif not res.beeps:
                fails.append("no beep")
        elif w[0] == "halt":
            pass
        elif w[0] == "size-max":
            if res.size > int(w[1]):
                fails.append("%d bytes, more than %s" % (res.size, w[1]))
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
