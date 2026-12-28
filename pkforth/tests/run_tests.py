#!/usr/bin/env python3
"""Compile each pkforth/tests/*.fs and run it on a machine (z80sim by default).

    python3 pkforth/tests/run_tests.py            # all tests, on z80sim (--target z80)
    python3 pkforth/tests/run_tests.py arith -v   # tests whose name contains "arith", verbose
    python3 pkforth/tests/run_tests.py --cpu eval32   # in the evaluator, with 32-bit cells
                                                  # (eval24: 24 bits; z80: 16)
    python3 pkforth/tests/run_tests.py --target ez80  # on another of pkforth's machines
                                                  # (z80: z80sim, the default; ez80: ez80sim)
    python3 pkforth/tests/run_tests.py --float f32-stack  # with that float format (as
                                                  # PKFORTH_OPTS=--float f32-stack)

Directives in the Forth source:
    \\ expect text 0 "HELLO"   output line 0 (on a machine with a screen: screen row 0) is HELLO
    \\ expect text 0 10 "HI"   the same, from column 10 (the columns before hold graphics)
    \\ expect mem FB00 0102    memory at FB00h holds these bytes after the run
    \\ pkforth --size          extra compiler options (a --float here wins over PKFORTH_OPTS's)
    \\ expect pixel X Y V     LCD pixel (X, Y) is V (machines with an LCD)
    \\ expect out PORT        port PORT (hex) was written (machines that count port writes)
    \\ expect beeps           the speaker sounded (rt850)
    \\ expect halt            the program ends in HALT instead of returning (POWER-OFF)
    \\ expect size-max N      the program is at most N bytes (decimal)
    \\ error [MESSAGE]         the program must NOT compile (compile-error test); each MESSAGE
                              given must appear in the compiler's errors
    \\ setup ...               a machine-specific setup command (only machines that have it)
    \\ cells 16                the test is only for processors with these cell widths (16, 24,
                              32; several separated by commas): skipped on the others
    \\ family 8086            the test is only for the targets of this processor family
    \\ expect cells=24,32 ...  an expectation only for these cell widths, endian=big (or little)
                              only for that byte order, cpu=z80,lh5801 only for these
                              processors (a size, which depends on the code); several
                              may be given. For text, it replaces the plain expect text
                              line of the same row: write the output of 16-bit cells
                              plainly, and a line for each width where it differs (32767 1+ . is -32768 with 16-bit cells, 32768 wider)
    \\ floats                 the test needs floating point: skipped on a back end without it
    \\ floats f32 f32-stack   ... and is written for these formats: skipped with the others
                              (run_tests.py --float, or PKFORTH_OPTS's)
    \\ machine only: REASON    the test checks what only compiled code does (an uncaught THROW,
                              memory past the data space): not run in the evaluator

A program larger than the machine's memory, which its emulator refuses as too-large, is
skipped: the PC-1500 has little RAM.

With --cpu, the tests run in pkforth's compile-time evaluator (pkforth --run --cpu NAME)
instead of z80sim, to check the front end at cell widths that have no back end yet. Only the
expect text lines are checked there; compile-error tests and the expectations on compiled
code (mem, size-max, pixel...) are left out.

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


def widths(v):
    """The cell widths of "16,24" ([] if not that form)."""
    return [int(w) for w in v.split(",")] if re.fullmatch(r"\d+(,\d+)*", v) else []


def qualified(v, m):
    """An expectation with its qualifiers (cells=..., endian=..., cpu=...): (applies to m, qualified,
    the expectation without them); a bad qualifier raises ValueError."""
    applies, qual = True, False
    while True:
        mq = re.match(r"(cells|endian|cpu)=(\S+)\s+(.*)$", v)
        if not mq:
            return applies, qual, v
        k, val, v = mq.groups()
        qual = True
        if k == "cells":
            if not widths(val):
                raise ValueError("bad qualifier cells=" + val)
            applies &= m.cell_bits in widths(val)
        elif k == "cpu":
            applies &= getattr(m, "cpu", None) in val.split(",")
        else:
            if val not in ("big", "little"):
                raise ValueError("bad qualifier endian=" + val)
            applies &= m.big_endian == (val == "big")


def select(expects):
    """The expectations that apply: a qualified text line replaces the plain one of its row."""
    rows = {e.split()[1] for q, e in expects if q and e.split()[0] == "text"}
    return [e for q, e in expects if q or e.split()[0] != "text" or e.split()[1] not in rows]


def run_one(path, m, out, verbose):
    """The failures of one test file on machine m: [] if it passes, None if it is skipped."""
    name = os.path.splitext(os.path.basename(path))[0]
    src = open(path, encoding="utf-8").read()
    expects, setup, opts, want_error, messages = [], [], [], False, []
    for line in src.splitlines():
        mt = re.match(r"\s*\\\s+(\w+)\b\s*(.*?)\s*$", line)
        if not mt:
            continue
        k, v = mt.groups()
        if k == "cells" and widths(v):      # only "cells 16,24": a comment may start with "cells"
            if m.cell_bits not in widths(v):
                return None
        elif k == "family":
            if getattr(m, "family", None) != v:
                return None
        elif k == "expect":
            try:
                applies, qual, e = qualified(v, m)
            except ValueError as err:
                return ["%s: %s" % (err, v)]
            if applies:
                expects.append((qual, e))
        elif k == "machine" and v.startswith("only:") and m.evaluates:
            return None
        elif k == "floats" and (not v or FORMATS.issuperset(v.split())):
            if not m.floats or (v and float_format() not in v.split()):
                return None
        elif k == "setup":
            setup.append(v)
        elif k == "pkforth":
            opts += v.split()
        elif k == "error":
            want_error = True
            if v:
                messages.append(v)
    expects = select(expects)
    if m.evaluates:
        return run_eval(path, m, expects, opts, want_error, verbose)
    os.makedirs(out, exist_ok=True)
    asm = os.path.join(out, name + ".asm")
    opts = ([] if "--target" in opts else m.options) + with_env(opts)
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
    if res.status == "too-large":           # more than the machine's RAM (the PC-1500's): skipped
        return None
    if m.max_bin and res.size > m.max_bin:  # it would overwrite the machine's stacks or system area
        return ["the program, %d bytes, is larger than %s has room for (%d)" % (res.size, m.name, m.max_bin)]
    want_halt = any(e.split()[0] == "halt" for e in expects)
    if want_halt:
        fails = [] if res.status == "halt" else ["program did not end in HALT (%s)" % res.status]
    else:
        fails = [] if res.status == "returned" else ["program did not return (%s)" % res.status]
    for e in expects:
        w = e.split()
        if w[0] == "text":
            f = check_text(e, res.lines)
            if f:
                fails.append(f)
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


def check_text(e, lines):
    """The failure of an expect text line on the output lines, or None."""
    w = e.split()
    row, txt = int(w[1]), re.search(r'"(.*)"', e).group(1)
    col = int(w[2]) if w[2].isdigit() else 0
    got = lines[row][col:].rstrip() if row < len(lines) else ""
    return None if got == txt.rstrip() else "line %d: got %r, want %r" % (row, got, txt)


FORMATS = {"f32", "f32-stack", "f64", "f64-stack", "bcd"}


def float_format():
    """the --float of PKFORTH_OPTS (run_tests.py --float), f32 by default"""
    env = os.environ.get("PKFORTH_OPTS", "").split()
    return env[env.index("--float") + 1] if "--float" in env[:-1] else "f32"


def with_env(opts):
    """A test's options, then PKFORTH_OPTS's (e.g. PKFORTH_OPTS=--size); the test's own --float
    wins."""
    env = os.environ.get("PKFORTH_OPTS", "").split()
    if "--float" in opts and "--float" in env:
        i = env.index("--float")
        del env[i:i + 2]
    return opts + env


def run_eval(path, m, expects, opts, want_error, verbose):
    """A test in the evaluator: only its output lines are checked; None if nothing to check."""
    texts = [e for e in expects if e.split()[0] == "text"]
    if want_error or not texts:
        return None
    res = m.run_source(path, with_env(opts))
    if res.status != "returned":
        return ["the evaluator " + res.status]
    fails = [f for f in (check_text(e, res.lines) for e in texts) if f]
    if verbose:
        print("  " + "\n  ".join("|%s|" % l for l in res.lines))
    return fails


def main(m=None, dirs=None, out=None):
    """Run the tests of dirs (default: this folder) on machine m (default: z80sim)."""
    argv = sys.argv[1:]
    if "--cpu" in argv:                 # in the evaluator, with that CPU's cells
        i = argv.index("--cpu")
        m = machine.Evaluator(argv[i + 1])
        del argv[i:i + 2]
    if "--target" in argv:              # on pkforth's own machine for that target
        i = argv.index("--target")
        m = machine.for_target(argv[i + 1])
        del argv[i:i + 2]
    if "--float" in argv:               # every test with that float format, unless it has its own
        i = argv.index("--float")
        os.environ["PKFORTH_OPTS"] = (os.environ.get("PKFORTH_OPTS", "") + " --float " + argv[i + 1]).strip()
        del argv[i:i + 2]
    m = m or machine.Z80Sim()
    if not dirs:                        # with those of the target alone, if it has a folder: tests/dos
        dirs = [d for d in (HERE, os.path.join(HERE, m.target)) if os.path.isdir(d)]
    if not out:                         # one folder for each machine and format: runs may overlap
        out = os.path.join(BUILD, "tests", "-".join([getattr(m, "key", m.target)] + os.environ.get("PKFORTH_OPTS", "").replace("--", "").split()))
    args = [a for a in argv if not a.startswith("-")]
    verbose = "-v" in argv
    build_pkforth()
    tests = sorted(os.path.join(d, f) for d in dirs for f in os.listdir(d) if f.endswith(".fs"))
    if args:
        tests = [t for t in tests if any(a in os.path.basename(t) for a in args)]
    bad = skipped = 0
    for t in tests:
        fails = run_one(t, m, out, verbose)
        print(("skip  " if fails is None else "ok    " if not fails else "FAIL  ") + os.path.relpath(t, os.path.dirname(FORTH)))
        for f in fails or []:
            print("      " + f)
        bad += bool(fails)
        skipped += fails is None
    print("%d/%d passed on %s (--target %s)%s" % (len(tests) - bad - skipped, len(tests) - skipped, m.name, m.target,
                                                  ", %d skipped" % skipped if skipped else ""))
    return bad == 0


if __name__ == "__main__":
    sys.exit(0 if main() else 1)
