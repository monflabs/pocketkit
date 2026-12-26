#!/usr/bin/env python3
"""Build a program and test it on rt850, the PC-G850VS emulator with the real ROM: any .asm or .fs file.

    python3 tools/g850test.py prog.asm              # assemble, run, check its "; @expect" lines
    python3 tools/g850test.py prog.fs -v            # compile with pkforth, run, check "\\ expect" lines
    python3 tools/g850test.py prog.fs -a            # also print the LCD as dots (graphics)
    python3 tools/g850test.py prog.fs --user 75FF   # a larger USER area (default 3FFF for Forth)

Run it from the Sharp-PC-G850VS/ folder. Several files can be given; the exit status is 0 when all pass.

Assembly (.asm): exactly as tools/runex.py runs the guide's examples. The source is assembled with
z88dk at 0100h (include "g850.inc" works: inc/ is on the include path), loaded into a machine
with MON USER1FFF done (build/user.ram), and called at 0100h. Its directives are the "; @..."
comment lines that runex.py's docstring lists: @keys, @setup, @timer, @snapshot, @max, @jump, and
@expect text/mem/reg/pixel/out/beeps/halt.

Forth (.fs): compiled and assembled by pkforth (--target g850, built first if needed), loaded at 0100h into a
machine with MON USERxxxx done (USER3FFF unless --user says otherwise; BASIC keeps the memory above,
which files, CIRCLE and PAINT need), and called at 0100h. Its directives are the "\\ ..." comment
lines of docs/pkforth/09-testing-programs.md: "\\ setup keys 2C 28" (rt850 commands run before the call,
here keys to type), "\\ pkforth --size" (compiler options), and "\\ expect text ROW [COL] "..."",
"\\ expect mem ADDR BYTES", "\\ expect pixel X Y V", "\\ expect out PORT", "\\ expect beeps",
"\\ expect halt", "\\ error MESSAGE" (must not compile).

A program with no expect line passes when it returns (or ends in HALT for "expect halt");
-v shows the final screen, the status and the T-states (8 MHz: 8,000,000 a second).
Key codes for "@keys"/"\\ setup keys": python3 research/tools/keys.py "TEXT" (then 28 for RETURN).
"""
import os, sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))      # Sharp-PC-G850VS/
sys.path.insert(0, os.path.join(ROOT, "tools"))
sys.path.insert(0, os.path.join(ROOT, "forth"))
import runex  # noqa: E402
import rt850machine as rm  # noqa: E402
import examples  # noqa: E402

STACKS = 512        # pkforth's stacks with the default sizes


def art(lcd):
    """The 144 x 48 LCD as text: '#' for a dark dot, '.' for a clear one, with a column ruler."""
    lines = ["     " + "".join(str(x // 10 % 10) if x % 10 == 0 else " " for x in range(144))]
    for y in range(48):
        row = lcd[y // 8] if y // 8 < len(lcd) else b""
        lines.append("%3d  " % y + "".join("#" if x < len(row) and row[x] >> (y % 8) & 1 else "." for x in range(144)))
    return "\n".join(lines)


def test_asm(path, verbose, show_art):
    fails, _, out = runex.run(path, verbose)
    if show_art:
        import re
        lcd = [bytes.fromhex(m[:288]) for m in re.findall(r"^L\d:(\w+)", out, re.M)]
        print(art(lcd))
    return fails


def test_forth(path, verbose, show_art, user_end):
    pk = rm.pkforth_module("run_tests")
    pk.build_pkforth()
    m = rm.RT850()
    m.snap = examples.user_snapshot(user_end)
    m.max_bin = user_end + 1 - 0x100 - STACKS
    last = {}
    run = m.run

    def keep(*a, **k):
        last["res"] = run(*a, **k)
        return last["res"]
    m.run = keep
    fails = pk.run_one(path, m, os.path.join(rm.OUT, "g850test"), verbose)
    if show_art and "res" in last:
        print(art(last["res"].lcd))
    return fails


def main():
    args = sys.argv[1:]
    verbose, show_art = "-v" in args, "-a" in args
    user_end = examples.USER_END
    if "--user" in args:
        i = args.index("--user")
        user_end = int(args[i + 1], 16)
        del args[i:i + 2]
    files = [a for a in args if not a.startswith("-")]
    if not files:
        sys.exit(__doc__)
    bad = 0
    for f in files:
        if not os.path.isfile(f):
            print("FAIL  %s: no such file" % f)
            bad += 1
            continue
        try:
            if f.lower().endswith(".fs"):
                fails = test_forth(os.path.abspath(f), verbose, show_art, user_end)
            elif f.lower().endswith(".asm"):
                fails = test_asm(os.path.abspath(f), verbose, show_art)
            else:
                fails = ["not a .asm or .fs file"]
        except Exception as ex:  # noqa: BLE001
            fails = [str(ex)]
        print(("ok    " if not fails else "FAIL  ") + f)
        for x in fails:
            print("      " + x)
        bad += bool(fails)
    print("%d/%d passed on rt850" % (len(files) - bad, len(files)))
    sys.exit(1 if bad else 0)


if __name__ == "__main__":
    main()
