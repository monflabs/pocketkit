#!/usr/bin/env python3
"""The Forth 2012 test suite through pkforth on the PC-G850VS (--target g850, on rt850).

    python3 Sharp-PC-G850VS/forth/suite.py                 # all files
    python3 Sharp-PC-G850VS/forth/suite.py core -v         # one file, list every failing test
    python3 Sharp-PC-G850VS/forth/suite.py core --no-opt   # without pkforth's IR optimiser

The conversion and the checks are pkforth/tests/suite.py's; the runtime tests run on rt850
in chunks that fit the USER area (0100-1FFF). The suite checkout is pkforth's
(pkforth/tests/ext/forth2012-test-suite, see that script). The same files in the real
Forth850: python3 Sharp-PC-G850VS/forth/f850.py --suite --compat.
"""
import os, sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import rt850machine as rm  # noqa: E402

if __name__ == "__main__":
    sys.exit(0 if rm.pkforth_module("suite").main(rm.RT850(), out=os.path.join(rm.OUT, "suite")) else 1)
