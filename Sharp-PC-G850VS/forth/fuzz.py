#!/usr/bin/env python3
"""pkforth's differential fuzzer on the PC-G850VS: the evaluator against the compiled code
on rt850 (--target g850), and with --f850 against the real Forth850 too.

    python3 Sharp-PC-G850VS/forth/fuzz.py [count] [seed] [--f850]

The programs are those of pkforth/tests/fuzz.py. With --f850 each one also runs in
Forth850 (f850.py, with f850compat.fs for the few words Forth850 lacks), the templates
outside Forth 2012 are left out, and all three results must agree.
"""
import os, sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import rt850machine as rm  # noqa: E402

NRES_PAD = 0x7B00


def forth850_check(nres):
    import f850
    pre = open(os.path.join(HERE, "f850compat.fs")).read().split("\n")

    def check(src, want):
        r = f850.run(pre + src.split("\n") + ["MAIN"], dump=[(NRES_PAD, nres * 2)], name="fuzz")
        if r.caught:
            return "Forth850: exception %d on line %d" % (r.caught[0][1], r.caught[0][0] - len(pre))
        got = r.dumps[NRES_PAD].hex().upper()
        return None if got == want else "Forth850 differs:\n    evaluator %s\n    Forth850  %s" % (want, got)
    check.label = "Forth850"
    return check


def main():
    fz = rm.pkforth_module("fuzz")
    f850 = "--f850" in sys.argv
    return fz.main(rm.RT850(), check=forth850_check(fz.NRES) if f850 else None, standard_only=f850,
                   out=os.path.join(rm.OUT, "fuzz"))


if __name__ == "__main__":
    sys.exit(0 if main() else 1)
