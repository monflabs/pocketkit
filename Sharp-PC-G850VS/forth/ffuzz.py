#!/usr/bin/env python3
"""pkforth's floating-point fuzzer on the PC-G850VS: the evaluator against the compiled code
on rt850 (--target g850) and against the real Forth850, whose floating-point library pkforth
uses (pkforth/rt/z80/ext/forth850/mathr.asm).

    python3 Sharp-PC-G850VS/forth/ffuzz.py [count] [seed]

The programs are those of pkforth/tests/ffuzz.py: float operations on literals (computed by
pkforth at compile time) and on variables (computed by the program), each result stored at
PAD. All three must agree to the bit.
"""
import os, sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import rt850machine as rm  # noqa: E402

PAD = 0x7B00


def forth850_check(nbytes):
    import f850

    def check(src, want):
        r = f850.run(src.split("\n") + ["MAIN"], dump=[(PAD, nbytes)], name="ffuzz")
        if r.caught:
            return "Forth850: exception %d on line %d" % (r.caught[0][1], r.caught[0][0])
        got = r.dumps[PAD].hex().upper()
        return None if got == want else "Forth850 differs:\n    evaluator %s\n    Forth850  %s" % (want, got)
    check.label = "Forth850"
    return check


def main():
    ff = rm.pkforth_module("ffuzz")
    return ff.main(rm.RT850(big=True), check=forth850_check(ff.NBYTES), out=os.path.join(rm.OUT, "ffuzz"))


if __name__ == "__main__":
    sys.exit(0 if main() else 1)
