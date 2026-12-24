#!/usr/bin/env python3
"""pkforth's floating-point fuzzer on the PC-G850VS: the evaluator against the compiled code
on rt850 (--target g850), an emulator independent of pkforth's z80sim.

    python3 Sharp-PC-G850VS/forth/ffuzz.py [count] [seed]

The programs are those of pkforth/tests/ffuzz.py: float operations on literals (computed by
pkforth at compile time) and on variables (computed by the program), each result stored at
PAD. Both must agree to the bit. pkforth's floats are complete IEEE 754, which Forth850's are
not (no infinities, NaN, -0 or subnormal numbers, and other rounding), so Forth850 is not
compared here.
"""
import os, sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import rt850machine as rm  # noqa: E402


def main():
    ff = rm.pkforth_module("ffuzz")
    return ff.main(rm.RT850(big=True), out=os.path.join(rm.OUT, "ffuzz"))


if __name__ == "__main__":
    sys.exit(0 if main() else 1)
