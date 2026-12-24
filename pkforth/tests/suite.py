#!/usr/bin/env python3
"""Run the Forth 2012 test suite (Gerry Jackson, based on John Hayes' tests) against pkforth.

    python3 pkforth/tests/suite.py                    # core coreplus coreext double exception string
    python3 pkforth/tests/suite.py core -v            # one file, list every failing test
    python3 pkforth/tests/suite.py core --no-opt      # also compile without the IR optimiser
    python3 pkforth/tests/suite.py --suite DIR        # suite checkout (default pkforth/tests/ext/forth2012-test-suite)
    python3 pkforth/tests/suite.py --cpu eval32       # only in the evaluator, with 32-bit cells (eval24: 24)
    python3 pkforth/tests/suite.py --target ez80      # on another of pkforth's machines (ez80sim)

The suite runs its tests at the top level (T{ 1 2 + -> 3 }T). In pkforth that code would
run at compile time in the evaluator, so each test file is converted:

  * a test whose words can all run on the machine becomes a word of its own,
        : TST_17 #17 TESTNO ! T{ 1 2 + -> 3 }T ;
    and the program calls these words (in chunks that fit in memory, chosen with
    --entry) on a machine: z80sim by default (--target z80); Sharp-PC-G850VS/forth/suite.py runs
    them on rt850. The same words also run in the evaluator (pkforth --run).
  * a test that needs the interpreter (it defines words, uses HERE , ALLOT, POSTPONE,
    [ ], HEX ...) stays at the top level and runs at compile time, in the evaluator.
  * lines that pkforth cannot compile at all are commented out, one by one, and listed
    as skipped with the compiler's message.

With --cpu NAME, the program is still compiled for the machine (that decides which tests run
at compile time), but the tests only run in the evaluator, with that CPU's cells (pkforth
--run --cpu NAME): the front end is checked at cell widths that have no back end yet.

The harness is tests/suite/tester.fs (same T{ -> }T semantics as Hayes' tester.fr).
The suite files are in tests/ext/forth2012-test-suite/ (see the README there).
"""
import os, re, subprocess, sys

HERE = os.path.dirname(os.path.abspath(__file__))
FORTH = os.path.dirname(HERE)
BUILD = os.path.join(FORTH, "build")    # pkforth test output
OUT = os.path.join(BUILD, "suite")
SUITE = os.path.join(HERE, "ext", "forth2012-test-suite")
sys.path.insert(0, HERE)
import machine  # noqa: E402
PKFORTH = machine.PKFORTH
MACHINE = None          # set by main(): the machine the runtime tests run on
CPU = None              # --cpu NAME: the tests run only in the evaluator, with that CPU's cells

FILES = {"core": "core.fr", "coreplus": "coreplustest.fth",
         "coreext": "coreexttest.fth", "double": "doubletest.fth", "exception": "exceptiontest.fth",
         "string": "stringtest.fth"}
DEFAULT = ["core", "coreplus", "coreext", "double", "exception", "string"]
# not copied or run: prelimtest.fth is built on >IN / SOURCE / WORD (interpreter only); the block, file,
# locals, memory, search-order, facility and tools word sets are not in Forth850

# words that need the interpreter: a test using one stays at the top level (compile time)
COMPILE_TIME = set("""
: ; :NONAME CREATE VARIABLE 2VARIABLE CONSTANT 2CONSTANT VALUE 2VALUE DEFER BUFFER: HERE ALLOT , C,
ALIGN [ ] EVALUATE SOURCE >IN WORD FIND STATE POSTPONE IMMEDIATE LITERAL 2LITERAL SLITERAL DOES>
PARSE PARSE-NAME REFILL [COMPILE] COMPILE, HEX DECIMAL ENVIRONMENT? QUIT BYE MARKER UNUSED
SAVE-INPUT RESTORE-INPUT SOURCE-ID ACCEPT KEY RECURSE [IF] [ELSE] [THEN] [DEFINED] [UNDEFINED]
INCLUDED INCLUDE REQUIRE REQUIRED >BODY BASE
""".split())   # BASE: the test files set it at the top level, so it is compile-time state

# words that wait for keys: the tests that use them are skipped (no one types)
INTERACTIVE = {"ACCEPT", "KEY", "EDIT", "GETKEY"}

# ---------------------------------------------------------------- tokens


def tokens(line, in_def=(False,)):
    """(start, end, upper-case word) for each word of a line; comments and the text of
    parsing words are merged into the word before them. Stops at a \\ comment.
    Defining words (CREATE, CONSTANT ...) are not merged: inside a definition they parse
    their name only when the word runs."""
    out, i, n = [], 0, len(line)
    in_def = [in_def[0]]
    while i < n:
        while i < n and line[i] in " \t":
            i += 1
        if i >= n:
            break
        j = i
        while j < n and line[j] not in " \t":
            j += 1
        w = line[i:j].upper()
        if w == "\\":
            break
        if w in ("(", ".("):
            k = line.find(")", j)
            j = n if k < 0 else k + 1
            if w == "(":
                i = j
                continue
        elif w in ('S"', '."', 'C"', 'ABORT"', 'S\\"'):
            k = line.find('"', j + 1)
            j = n if k < 0 else k + 1
        elif w in ("[CHAR]", "[']", "POSTPONE", "[COMPILE]", ":") or \
                (w in ("CHAR", "'", "TO", "+TO", "IS", "ACTION-OF") and not in_def[0]):
            # the next word is parsed now (or, for CHAR ' TO IS, at the top level)
            k = j
            while k < n and line[k] in " \t":
                k += 1
            while k < n and line[k] not in " \t":
                k += 1
            j = k
        if w in (":", ":NONAME"):
            in_def[0] = True
        elif w == ";":
            in_def[0] = False
        out.append((i, j, w))
        i = j
    return out


def runtime_body(line, toks):
    """The test body with ' and CHAR turned into their compiling forms."""
    parts = []
    for s, e, w in toks:
        t = line[s:e]
        if w == "'":
            t = "[']" + t[1:]
        elif w == "CHAR":
            t = "[CHAR]" + t[4:]
        parts.append(t)
    return " ".join(parts)


# ---------------------------------------------------------------- conversion


RT_SRC = {}    # test number -> its ": TST_n ... ;" text


def to_compile_time(body, tests, n, extra=None):
    """Turn runtime test n back into a top-level (compile-time) test. extra: the pieces of
    the line being converted, searched too."""
    for lst in (body, extra or []):
        for i, line in enumerate(lst):
            if RT_SRC[n] in line:
                lst[i] = line.replace(RT_SRC[n], "#%d TESTNO ! %s" % (n, tests[n][2]))
                tests[n] = ("ct",) + tests[n][1:]
                return True
    return False


def convert(src_lines, fname):
    """Returns (lines, tests): tests[n] = (kind, line number, text), kind 'rt' or 'ct'.

    A test stays at the top level (compile time) when it uses an interpreter word, when it
    calls an IMMEDIATE word (inside ": TST_n" it would run while TST_n is compiled), or when it
    calls a word that applies DOES> to the last definition. In the last case, the runtime tests
    since the last CREATE stay at the top level too: a ": TST_n" between CREATE and DOES>
    would become the last definition."""
    out, tests = [], {}
    # VALUEs and DEFERs changed by TO / +TO / IS: their run-time value is the last one set at
    # compile time, so tests that read them stay at the top level
    changed = set()
    for line in src_lines:                  # comments are not looked at
        toks = [line[a:b].upper().split() for a, b, _ in tokens(line)]
        for i, t in enumerate(toks):
            if t and t[0] in ("TO", "+TO", "IS"):
                nxt = t[1:] or (toks[i + 1][:1] if i + 1 < len(toks) else [])
                changed.update(nxt)
    st = {"in_def": False, "name": None, "create": False, "does": False}
    immediate, does_mod, definers, readers, since_create = set(), set(), set(), set(), []

    def scan(line, toks):
        for s_, e_, w in toks:
            if w in (":", ":NONAME") and st["in_def"]:
                st["create"] = True             # a word that defines words with :
            elif w in (":", ":NONAME"):
                st.update(in_def=True, name=line[s_:e_].split()[1].upper() if w == ":" and len(line[s_:e_].split()) > 1 else None,
                          create=False, does=False, reads=False)
            elif w == ";" and st["in_def"]:
                if st["does"] and not st["create"] and st["name"]:
                    does_mod.add(st["name"])
                elif st["create"] and st["name"]:
                    definers.add(st["name"])
                elif st.get("reads") and st["name"]:
                    readers.add(st["name"])
                st["in_def"] = False
            elif st["in_def"] and set(line[s_:e_].upper().split()) & (changed | readers):
                st["reads"] = True
            elif st["in_def"] and w in ("TO", "+TO", "IS"):
                st["create"] = True             # changes a VALUE or DEFER: compile-time state
            elif st["in_def"] and (w in definers or w in does_mod):
                st["create" if w in definers else "does"] = True
            elif w in ("CREATE", "VARIABLE", "CONSTANT", "VALUE", "DEFER", "2CONSTANT", "2VARIABLE", "BUFFER:"):
                if st["in_def"]:
                    st["create"] = True
                else:
                    st["name"] = "?"          # set by the next word
                    if w == "CREATE":
                        since_create.clear()
            elif st["name"] == "?" and not st["in_def"]:
                st["name"] = w
            elif w == "DOES>" and st["in_def"]:
                st["does"] = True
            elif w == "IMMEDIATE" and st["name"]:
                immediate.add(st["name"])

    for ln, line in enumerate(src_lines, 1):
        if line.strip().upper().startswith("TESTING"):
            out.append("\\ " + line)
            continue
        toks = tokens(line, (st["in_def"],))
        res, pos, k = [], 0, 0
        while k < len(toks):
            s_, e_, w = toks[k]
            if w == "T{" and not st["in_def"]:
                m = k + 1
                while m < len(toks) and toks[m][2] != "}T":
                    m += 1
                if m >= len(toks):           # test continues on the next line: compile time
                    n = len(tests) + 1
                    res.append(line[pos:s_] + "#%d TESTNO ! " % n)
                    pos = s_
                    tests[n] = ("ct", ln, line[s_:].strip() + " ...")
                    scan(line, toks[k:k + 1])
                    k += 1
                    continue
                body = toks[k + 1:m]
                n = len(tests) + 1
                words = {b[2] for b in body}
                text = line[s_:toks[m][1]]
                res.append(line[pos:s_])
                names = {n for b in body for n in line[b[0]:b[1]].upper().split()}
                if words & does_mod or names & does_mod:
                    for t in since_create:
                        to_compile_time(out, tests, t, res)
                    since_create.clear()
                if words & (COMPILE_TIME | {"TO", "+TO", "IS"}) or names & (immediate | does_mod | definers | changed | readers):
                    res.append("#%d TESTNO ! %s" % (n, text))
                    tests[n] = ("ct", ln, text)
                else:
                    res.append(": TST_%d #%d TESTNO ! T{ %s }T ;" % (n, n, runtime_body(line, body)))
                    tests[n] = ("rt", ln, text)
                    RT_SRC[n] = res[-1]
                    since_create.append(n)
                scan(line, body)
                pos = toks[m][1]
                k = m + 1
                continue
            scan(line, toks[k:k + 1])
            k += 1
        res.append(line[pos:])
        out.append("".join(res))
    return out, tests


# ---------------------------------------------------------------- compiling


def pkforth(args):
    return subprocess.run([PKFORTH, "--target", MACHINE.target] + args, capture_output=True, text=True, errors="replace")


def def_range(lines, idx):
    """Line range of the colon definition containing line idx (0-based), or (idx, idx)."""
    start = None
    for i in range(idx, -1, -1):
        t = [w for _, _, w in tokens(lines[i])]
        if any(w == ";" for w in t) and i != idx:
            break
        if any(w in (":", ":NONAME") for w in t):
            start = i
            break
    if start is None:
        return idx, idx
    for j in range(idx, len(lines)):
        if any(w == ";" for _, _, w in tokens(lines[j])):
            return start, j
    return start, idx


def test_range(lines, a, b):
    """Widen lines a..b to whole multi-line tests (T{ on one line, }T on a later one)."""
    def opens(l):
        t = [w for _, _, w in tokens(l)]
        return t.count("T{") > t.count("}T")

    def closes(l):
        t = [w for _, _, w in tokens(l)]
        return t.count("}T") > t.count("T{")
    for i in range(a, max(-1, a - 20), -1):
        if i < a and closes(lines[i]):
            break
        if opens(lines[i]):
            a = i
            break
    if opens(lines[a]) and not closes(lines[b]):
        for j in range(b, min(len(lines), b + 20)):
            if closes(lines[j]):
                b = j
                break
    return a, b


def make_compilable(name, head, body, tail, path):
    """Comment out body lines until the file compiles; returns (body, skipped). The words that
    wait for a person to type (core.fr's ACCEPT-TEST) are commented out first."""
    skipped = []
    for ln in range(len(body)):
        if body[ln].startswith("\\ SKIPPED") or not any(w in INTERACTIVE for _, _, w in tokens(body[ln])):
            continue
        a, b = def_range(body, ln)
        a, b = test_range(body, a, b)
        for i in range(a, b + 1):
            if not body[i].startswith("\\ SKIPPED"):
                skipped.append((i, body[i].strip(), "reads the keyboard: needs a person to type"))
                body[i] = "\\ SKIPPED " + body[i]
    for _ in range(600):
        with open(path, "w") as f:
            f.write("\n".join(head + body + tail) + "\n")
        r = pkforth(["--entry", "SUITE-NOP", path, "-o", path[:-3] + ".asm"])
        if r.returncode == 0:
            return body, skipped, r
        m = re.search(r":(\d+):\d+: error: (.*)", r.stderr)
        if not m:
            raise SystemExit("%s: cannot compile:\n%s" % (name, r.stderr))
        ln = int(m.group(1)) - len(head) - 1
        if ln < 0 or ln >= len(body):
            raise SystemExit("%s: error outside the test file:\n%s" % (name, r.stderr))
        a, b = def_range(body, ln)
        a, b = test_range(body, a, b)
        for i in range(a, b + 1):
            if not body[i].startswith("\\ SKIPPED"):
                skipped.append((i, body[i].strip(), m.group(2)))
                body[i] = "\\ SKIPPED " + body[i]
    raise SystemExit("%s: too many errors" % name)


def chunks(path, entries_src, rt_tests, opts):
    """Split the runtime tests into entry words whose program fits in memory."""
    result, todo = [], [rt_tests] if rt_tests else []
    while todo:
        part = todo.pop(0)
        name = "CHUNK_%d_%d" % (part[0], part[-1])
        src = entries_src + [": %s RESET-TESTS %s REPORT ;" % (name, " ".join("TST_%d" % n for n in part))]
        with open(path, "w") as f:
            f.write("\n".join(src) + "\n")
        asm = path[:-3] + "_" + name.lower() + ".asm"
        r = pkforth(opts + ["--entry", name, path, "-o", asm])
        binf = None
        if r.returncode:                # pkforth assembles its output: it may be too large
            if "too large" not in r.stderr or len(part) == 1:
                raise SystemExit("cannot compile %s:\n%s" % (name, r.stderr))
        else:
            try:
                binf = MACHINE.assemble(asm)
            except RuntimeError as e:
                if not ("segment overflow" in str(e) or "too large" in str(e)) or len(part) == 1:
                    raise
                binf = None             # more than the assembler takes: too large
        size = os.path.getsize(binf) if binf and os.path.exists(binf) else 1 << 20
        if size > MACHINE.max_bin and len(part) > 1:
            todo[:0] = [part[:len(part) // 2], part[len(part) // 2:]]
            continue
        result.append((name, asm, part, size))
    with open(path, "w") as f:
        f.write("\n".join(entries_src + [": %s RESET-TESTS %s REPORT ;" % (c[0], " ".join("TST_%d" % n for n in c[2]))
                                         for c in result]) + "\n")
    return result


def parse_report(text):
    m = re.search(r"T\s*(-?\d+)\s+E\s*(-?\d+)((?:\s+-?\d+)*)", text.replace("\n", " "))
    if not m:
        return None
    return int(m.group(1)), int(m.group(2)), [int(x) for x in m.group(3).split()]


# ---------------------------------------------------------------- main


def run_file(key, opts, verbose):
    fname = FILES[key]
    src = open(os.path.join(SUITE, fname), encoding="latin-1").read().split("\n")
    tester = open(os.path.join(HERE, "suite", "tester.fs")).read().split("\n")
    if key != "core":                   # the later files use core.fr's constants
        tester += open(os.path.join(HERE, "suite", "coredefs.fs")).read().split("\n")
    body, tests = convert(src, fname)
    defined_names = set()
    for line in src:
        toks = [line[a:b].upper().split() for a, b, _ in tokens(line)]
        for i, t in enumerate(toks):
            if t and t[0] in ("VARIABLE", "CREATE", "VALUE", "2VALUE", "CONSTANT", "2CONSTANT", "DEFER", "BUFFER:", ":"):
                nxt = t[1:] or (toks[i + 1][:1] if i + 1 < len(toks) else [])
                defined_names.update(nxt)
    defined_names -= {";", ":", "POSTPONE"}
    tag = key + ("_noopt" if "--no-opt" in opts else "")
    os.makedirs(OUT, exist_ok=True)
    path = os.path.join(OUT, tag + ".fs")
    ct_report = ["DECIMAL", ".( compile-time tests: ) REPORT CR", ": SUITE-NOP ;"]
    skipped_all = []
    for _ in range(100):
        body, skipped, r = make_compilable(tag, tester, body, ct_report, path)
        skipped_all += skipped
        full = tester + body + ct_report
        # runtime tests that call words which only exist at compile time (DOES> ...): move them
        rts = [n for n, t in tests.items() if t[0] == "rt" and not any(t[1] - 1 == i for i, _, _ in skipped_all)]
        with open(path, "w") as f:
            f.write("\n".join(full + [": ALLTESTS RESET-TESTS %s REPORT ;" % " ".join("TST_%d" % n for n in rts)]) + "\n")
        rr = pkforth(["--entry", "ALLTESTS", path, "-o", path[:-3] + ".asm"])
        if rr.returncode == 0 or "program too large" in rr.stderr:    # it compiles; chunks() splits it
            break
        moved = 0
        for m in re.finditer(r":(\d+):\d+: error: (\S+)?", rr.stderr):
            line = full[int(m.group(1)) - 1] if int(m.group(1)) <= len(full) else ""
            for t in re.findall(r": TST_(\d+) ", line):
                moved += to_compile_time(body, tests, int(t))
            # a word that cannot run on the machine: move the tests that call it
            name = (m.group(2) or "").upper()
            if name and not name.startswith("TST_"):
                for n, t in list(tests.items()):
                    if t[0] == "rt" and name in t[2].upper().split():
                        moved += to_compile_time(body, tests, n)
        if not moved:
            raise SystemExit("%s: runtime tests do not compile:\n%s" % (tag, rr.stderr))
    skipped = skipped_all
    # names defined or set by lines that were skipped: the tests that use them are skipped too
    while True:
        lost = set()
        for i, text, why in skipped:
            if not re.search(r"T\{", text):
                for _, _, w in tokens(text.replace("\\ SKIPPED ", "")):
                    for n in w.split():
                        if n in defined_names:
                            lost.add(n)
        more = []
        for n, t in tests.items():
            if any(t[1] - 1 == i for i, _, _ in skipped):
                continue
            if {x for x in t[2].upper().split()} & lost:
                i = t[1] - 1
                if not body[i].startswith("\\ SKIPPED"):
                    more.append((i, body[i].strip(), "uses a name of a skipped line"))
                    body[i] = "\\ SKIPPED " + body[i]
        if not more:
            break
        skipped += more
    full = tester + body + ct_report

    # compile-time tests: output of the compilation (with --cpu, of a run with its cells)
    if CPU:
        r = pkforth(["--run", "--cpu", CPU, "--entry", "SUITE-NOP", path])
    ct = parse_report(r.stdout + r.stderr)
    skipped_tests = {n for n, t in tests.items() if any(t[1] - 1 == i for i, _, _ in skipped)}
    ct_tests = [n for n, t in tests.items() if t[0] == "ct" and n not in skipped_tests]
    rt_tests = [n for n, t in tests.items() if t[0] == "rt" and n not in skipped_tests]

    # runtime tests: the same chunks run in the evaluator and on the machine, each one as a
    # separate program that starts from the compiled data image
    ev_rep = [0, 0, []]
    ev_err = ""
    z_tests = z_err = 0
    z_failed, crashed = [], []
    for name, asm, part, size in chunks(path, full, rt_tests, opts):
        ev = pkforth(["--run", "--entry", name, path] + (["--cpu", CPU] if CPU else []))
        out = ev.stdout
        rep = parse_report(out)
        if rep and ev.returncode == 0:
            ev_rep[0] += rep[0]
            ev_rep[1] += rep[1]
            ev_rep[2] += rep[2]
        else:
            ev_err += "%s: %s\n" % (name, (ev.stderr or out)[-300:])
        if CPU:
            continue
        res = MACHINE.run(asm)
        rep = parse_report(" ".join(res.lines))
        if not rep or res.status != "returned":
            crashed.append((name, res.status + ": " + " / ".join(x.rstrip() for x in res.lines if x.strip())))
            continue
        z_tests += rep[0]
        z_err += rep[1]
        z_failed += rep[2]
    if ev_err:
        ev_rep = None

    def show(label, nt, ne, failed):
        print("  %-26s %4d tests, %3d failed" % (label, nt, ne))
        if verbose:
            for n in failed:
                k, ln, text = tests[n]
                print("      #%d %s:%d  %s" % (n, fname, ln, text))

    print("%s%s%s: %d tests (%d at run time, %d at compile time), %d lines skipped"
          % (fname, " --no-opt" if "--no-opt" in opts else "", " --cpu " + CPU if CPU else "", len(tests),
             len(rt_tests), len(ct_tests), len(skipped)))
    if ct:
        show("compile time (evaluator)", ct[0], ct[1], ct[2])
    if ev_rep:
        show("run time, evaluator", ev_rep[0], ev_rep[1], ev_rep[2])
    else:
        print("  run time, evaluator: no report\n" + ev_err)
    if not CPU:
        show("run time, on " + MACHINE.name, z_tests, z_err, z_failed)
    for name, scr in crashed:
        print("  %s: NO REPORT (crash or hang?) screen: %s" % (name, scr))
    if verbose and skipped:
        print("  skipped lines:")
        for i, text, why in skipped:
            print("      %s:%d  %-50.50s  <- %s" % (fname, i + 1, text, why))
    ok = (not ct or ct[1] == 0) and (ev_rep and ev_rep[1] == 0) and z_err == 0 and not crashed
    return ok


def main(m=None, out=None):
    """Run the suite files named on the command line (default: all) on machine m."""
    global SUITE, MACHINE, OUT, CPU
    MACHINE = m or machine.Z80Sim()
    OUT = out or OUT
    args = sys.argv[1:]
    if "--target" in args:             # on another of pkforth's machines
        MACHINE = machine.for_target(args[args.index("--target") + 1])
        OUT = os.path.join(OUT, MACHINE.target)
    if "--cpu" in args:
        CPU = args[args.index("--cpu") + 1]
        if CPU not in machine.Evaluator.CPUS:
            sys.exit("unknown CPU %s: %s" % (CPU, ", ".join(machine.Evaluator.CPUS)))
        OUT = os.path.join(OUT, CPU)
    verbose = "-v" in args
    opts = (["--no-opt"] if "--no-opt" in args else []) + os.environ.get("PKFORTH_OPTS", "").split()
    if "--suite" in args:
        SUITE = args[args.index("--suite") + 1]
    keys = [a for a in args if a in FILES] or DEFAULT
    if not os.path.isdir(SUITE):
        sys.exit("suite not found in %s" % SUITE)
    machine.build.ensure_pkforth()
    ok = True
    for k in keys:
        ok &= bool(run_file(k, opts, verbose))
    return ok


if __name__ == "__main__":
    sys.exit(0 if main() else 1)
