#!/usr/bin/env python3
"""Build and test everything, on macOS, Linux or Windows.

    python3 check.py                  # every test: the docs, pkforth on z80sim, then the PC-G850VS kit
    python3 check.py --quick          # the quick tests of all three
    python3 check.py docs             # only the documentation site's sidebar and links (docs/)
    python3 check.py pkforth          # only pkforth (add --quick for its test files only)
    python3 check.py kit              # only the kit (Sharp-PC-G850VS)
    python3 check.py clean            # remove what the builds and tests made

On Windows use "py" for "python3". Needs Python 3, a C compiler ($CC, cc, gcc, clang, or
MSVC's cl in a Developer Command Prompt) and z88dk (~/tools/z88dk, $Z88DK or the PATH).
The kit downloads the ROM image once, after asking whether you own a PC-G850V or PC-G850VS
(--own-machine answers yes, for scripts). "make check" and "make test" run this script.
"""
import os, shutil, subprocess, sys

HERE = os.path.dirname(os.path.abspath(__file__))
KIT = os.path.join(HERE, "Sharp-PC-G850VS")
PKFORTH = os.path.join(HERE, "pkforth")


def run(script, quick, own=False):
    args = (["--quick"] if quick else []) + (["--own-machine"] if own else [])
    return subprocess.run([sys.executable, script] + args).returncode == 0


def clean():
    sys.path.insert(0, PKFORTH)
    sys.path.insert(0, os.path.join(KIT, "tools", "rt850"))
    import build, rtbuild
    build.clean()
    rtbuild.clean()
    for d in (os.path.join(PKFORTH, "build"), os.path.join(KIT, "build")):
        shutil.rmtree(d, ignore_errors=True)


def main():
    args = sys.argv[1:]
    if "clean" in args:
        clean()
        return True
    quick = "--quick" in args
    parts = [a for a in args if a in ("docs", "pkforth", "kit")] or ["docs", "pkforth", "kit"]
    results = {}
    if "docs" in parts:
        results["docs"] = run(os.path.join(HERE, "docs", "check.py"), False)
    if "pkforth" in parts:
        results["pkforth"] = run(os.path.join(PKFORTH, "check.py"), quick)
    if "kit" in parts:
        results["Sharp-PC-G850VS"] = run(os.path.join(KIT, "check.py"), quick, "--own-machine" in args)
    print("\n" + ", ".join("%s: %s" % (k, "passed" if v else "FAILED") for k, v in results.items()))
    return all(results.values())


if __name__ == "__main__":
    sys.exit(0 if main() else 1)
