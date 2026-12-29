#!/usr/bin/env python3
"""Check that the runtime library is linked routine by routine.

    python3 pkforth/tests/linking.py

Compiles small programs and checks which runtime routines their output holds: a routine is there
when the program uses it, or when a routine that is there calls it or runs into it, and not
otherwise, even if its module is there. Every output must assemble (z88dk's z80asm for the
Z80, pkforth's own assembler for the others). What the programs print is
checked by the other tests (run_tests.py, the test suite); this checks only what is linked.
"""
import os, re, subprocess, sys, tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import machine  # noqa: E402

# (target, program, routines that must be there, routines that must not)
CASES = [
    ("z80", ": MAIN 3 4 UM* D. ;", ["rt_umstar", "rt_umstar_1", "rt_umstar_2"], ["rt_mstar"]),
    ("z80", ": MAIN -3 4 M* D. ;", ["rt_mstar", "rt_mstar_1", "rt_mstar_2", "rt_umstar", "rt_dneg"], []),
    ("z80", "VARIABLE V : MAIN V @ 3 / . ;", ["rt_sdiv", "rt_smrem", "rt_umdiv"], ["rt_fmmod", "rt_mstar"]),
    ("g850", ": MAIN KEY DROP ;", ["rt_getkey"], ["rt_beep", "rt_keyq", "rt_keyclear", "rt_inkey"]),
    # BEEP's loop: rt_beep runs into rt_beep_1, which runs into rt_beep_2
    ("g850", ": MAIN BEEP ;", ["rt_beep", "rt_beep_1", "rt_beep_2"], ["rt_getkey", "rt_keyq"]),
    ("g850", ": MAIN 1 REVERSE ;", ["rt_reverse", "rt_reverse_buf"], ["rt_draw", "rt_view"]),
    ("6502", ": MAIN 3 4 UM* D. ;", ["rt_umstar"], ["rt_mstar", "rt_fplus"]),
    ("6502", "FVARIABLE A : MAIN A F@ A F@ F+ F. ;", ["rt_fplus", "rt_fplus_0", "rt_fpack", "rt_fget2"], ["rt_fstar", "rt_fslash_0"]),
    ("6502", "FVARIABLE A : MAIN A F@ A F@ F/ F. ;", ["rt_fslash", "rt_fslash_0", "rt_fscale", "rt_fzb"], ["rt_fstar_0"]),
    ("6809", ": MAIN 3 4 UM* D. ;", ["rt_umstar"], ["rt_mstar", "rt_fplus", "rt_catch"]),
    ("6809", "FVARIABLE A : MAIN A F@ A F@ F+ F. ;", ["rt_fplus"], ["rt_fstar", "rt_fslash"]),
    ("6809", "FVARIABLE A : MAIN A F@ A F@ F/ F. ;", ["rt_fslash"], ["rt_fstar", "rt_fplus"]),
    ("8086", ": MAIN 3 4 UM* D. ;", [], ["rt_mstar", "rt_fplus", "rt_catch"]),
    ("8086", "FVARIABLE A : MAIN A F@ A F@ F+ F. ;", ["rt_fplus", "rt_fadd", "rt_fpack"], ["rt_fstar", "rt_fslash"]),
    ("8086", ": MAIN DS 0 CS 0 4 MOVEL ;", ["rt_movel"], ["rt_move", "rt_fill", "rt_type"]),
    ("hd61700", ": MAIN 3 4 UM* D. ;", ["rt_umstar"], ["rt_mstar", "rt_fplus", "rt_catch"]),
    ("hd61700", "FVARIABLE A : MAIN A F@ A F@ F+ F. ;", ["rt_fplus", "rt_fpack", "rt_funpk2"], ["rt_fstar", "rt_fslash"]),
    ("c64", ": MAIN BEGIN AGAIN ;", ["rt_break", "rt_throw", "rt_c64_init", "rt_c64_done"], ["rt_catch"]),
]


def labels(asm):
    return set(re.findall(r"^(rt_\w+):", asm, re.M))


def main():
    machine.build.ensure_pkforth()
    failed = 0
    with tempfile.TemporaryDirectory() as tmp:
        for n, (target, prog, want, unwanted) in enumerate(CASES):
            src, out = os.path.join(tmp, "t%d.fs" % n), os.path.join(tmp, "t%d.asm" % n)
            open(src, "w").write(prog + "\n")
            r = subprocess.run([machine.PKFORTH, "--target", target, src, "-o", out], capture_output=True, text=True)
            problems = []
            if r.returncode:
                problems.append("pkforth: " + (r.stdout + r.stderr).strip())
            else:
                have = labels(open(out).read())
                problems += ["%s is missing" % x for x in want if x not in have]
                problems += ["%s is linked but not used" % x for x in unwanted if x in have]
                try:
                    if target in ("z80", "g850"):
                        machine.assemble(out)
                    else:                   # z88dk knows only the Z80: pkforth's own assembler
                        machine.pkasm(out, target)
                except RuntimeError as e:
                    problems.append(str(e))
            print("%s  %-5s %s" % ("FAIL" if problems else "ok  ", target, prog))
            for p in problems:
                print("      " + p)
            failed += bool(problems)
    print("linking: %d cases, %d failed" % (len(CASES), failed))
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
