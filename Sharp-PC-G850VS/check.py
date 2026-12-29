#!/usr/bin/env python3
"""Run the PC-G850VS kit's tests: the ROM examples and pkforth's g850 target on rt850.

    python3 check.py            # every test
    python3 check.py --quick    # the examples and pkforth's test files on rt850

First it sets up what the tests need: the ROM image (downloaded from PockEmul and checked,
roms/fetch.py, which asks whether you own the machine; --own-machine answers yes), rt850 and its RAM snapshots (tools/rt850/rtbuild.py). Works the same on
macOS, Linux and Windows. Needs Python 3, a C compiler, z88dk and, once, the network.
"""
import importlib.util, os, sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "roms"))
sys.path.insert(0, os.path.join(HERE, "tools", "rt850"))
import fetch, rtbuild  # noqa: E402
# pkforth/check.py (run_steps), loaded by path: this file has the same name
_spec = importlib.util.spec_from_file_location("pkforth_check", os.path.join(rtbuild.cbuild.HERE, "check.py"))
pkcheck = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(pkcheck)

QUICK = [["tools/runex.py"], ["forth/run_tests.py"], ["forth/run_tests.py", "--float", "bcd", "float_words"],
         ["forth/run_tests.py", "--float", "f64", "float"], ["forth/examples.py"]]
FULL = QUICK + [["forth/fuzz.py", "200", "1"], ["forth/fuzz.py", "100", "2", "--f850"], ["forth/ffuzz.py", "100", "1"],
                ["forth/bfuzz.py", "40", "1", "4"], ["forth/suite.py"],
                ["forth/bench.py"], ["forth/perf.py"], ["forth/simcheck.py"], ["forth/machinecheck.py"], ["forth/doc_examples.py"]]


def setup(own=False):
    if not fetch.main(own):
        sys.exit("the ROM image is missing: see above")
    rtbuild.ensure_rt850()
    rtbuild.ensure_snapshots()
    pkcheck.build.ensure_pkforth()


def main(quick=False, own=False):
    setup(own)
    return pkcheck.run_steps(HERE, QUICK if quick else FULL)


if __name__ == "__main__":
    failed = main("--quick" in sys.argv, "--own-machine" in sys.argv)
    print("\nSharp-PC-G850VS: " + ("all passed" if not failed else "FAILED: " + "; ".join(failed)))
    sys.exit(1 if failed else 0)
