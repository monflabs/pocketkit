#!/usr/bin/env python3
"""Check that a change to pkforth leaves its output as it was: for a refactoring.

    python3 pkforth/tests/same_output.py [REF] [-j N]

REF is another pkforth to compare with, or a git revision to build one from (HEAD by
default: the last commit; the build goes into build/same_output/). Both compile every test
file, benchmark and Forth program of the repository (pkforth's tests, the PC-G850VS kit's
examples and Forth files) for every target, with the default options, --no-opt,
--comments code and --comments none: what they write (the asm, the messages, the exit
status) must be identical. Prints the cases that differ, and fails if there are any.
"""
import glob, os, shutil, subprocess, sys, tempfile
from concurrent.futures import ThreadPoolExecutor

HERE = os.path.dirname(os.path.abspath(__file__))
FORTH = os.path.dirname(HERE)
REPO = os.path.dirname(FORTH)
OUT = os.path.join(FORTH, "build", "same_output")
sys.path.insert(0, FORTH)
import build  # noqa: E402

TARGETS = ["z80", "g850", "ez80", "ti84ce", "m68k", "ti92p", "lh5801", "pc1500", "6502", "c64", "6809", "8086", "dos", "fx890p", "z1gr", "hd61700", "fx870p", "vx4"]
OPTIONS = [[], ["--no-opt"], ["--comments", "code"], ["--comments", "none"]]


def sources():
    pats = ["pkforth/tests/*.fs", "pkforth/tests/bench/*.fs", "Sharp-PC-G850VS/examples/forth/*.fs",
            "Sharp-PC-G850VS/forth/*.fs"]
    return sorted(f for p in pats for f in glob.glob(os.path.join(REPO, p)))


def reference(ref):
    """The reference pkforth: ref itself if it is a program, else built from that revision."""
    if os.path.isfile(ref) and os.access(ref, os.X_OK):
        return os.path.abspath(ref)
    os.makedirs(OUT, exist_ok=True)
    tree = os.path.join(OUT, "tree")
    if os.path.exists(tree):
        subprocess.run(["git", "-C", REPO, "worktree", "remove", "--force", tree], capture_output=True)
        shutil.rmtree(tree, ignore_errors=True)
    subprocess.run(["git", "-C", REPO, "worktree", "prune"], check=True)
    r = subprocess.run(["git", "-C", REPO, "worktree", "add", "--detach", tree, ref], capture_output=True, text=True)
    if r.returncode:
        sys.exit("same_output: no revision %s:\n%s" % (ref, r.stderr))
    try:
        sys.path.insert(0, os.path.join(tree, "pkforth"))
        r = subprocess.run([sys.executable, os.path.join(tree, "pkforth", "build.py")], capture_output=True, text=True)
        if r.returncode:
            sys.exit("same_output: building %s failed:\n%s" % (ref, r.stderr))
        exe = os.path.join(OUT, build.exe("pkforth-ref"))
        shutil.copy2(build.exe(os.path.join(tree, "pkforth", "pkforth")), exe)
    finally:
        subprocess.run(["git", "-C", REPO, "worktree", "remove", "--force", tree], capture_output=True)
    return exe


def output(exe, fs, target, opts, tmp):
    asm = os.path.join(tmp, "out.asm")
    r = subprocess.run([exe, "--target", target, *opts, fs, "-o", asm], capture_output=True, text=True,
                       errors="replace", cwd=REPO)
    text = open(asm, errors="replace").read() if os.path.exists(asm) else ""
    return r.returncode, r.stdout, r.stderr.replace(exe, "pkforth"), text


def case(args):
    ref, new, fs, target, opts = args
    tmp = tempfile.mkdtemp()
    try:
        a = output(ref, fs, target, opts, os.path.join(tmp))
        b = output(new, fs, target, opts, os.path.join(tmp))
    finally:
        shutil.rmtree(tmp, ignore_errors=True)
    return a == b


def main(argv):
    jobs = os.cpu_count() or 4
    if "-j" in argv:
        k = argv.index("-j")
        jobs = int(argv[k + 1])
        del argv[k:k + 2]
    ref = reference(argv[0] if argv else "HEAD")
    new = build.ensure_pkforth()
    cases = [(ref, new, fs, t, o) for fs in sources() for t in TARGETS for o in OPTIONS]
    with ThreadPoolExecutor(jobs) as ex:
        same = list(ex.map(case, cases))
    bad = [c for c, s in zip(cases, same) if not s]
    for t in TARGETS:                   # how many of each target differ
        k = sum(1 for b in bad if b[3] == t)
        if k:
            print("      --target %s: %d different" % (t, k))
    for _, _, fs, t, o in bad[:40]:
        print("DIFF  --target %s %s %s" % (t, " ".join(o), os.path.relpath(fs, REPO)))
    print("same_output: %d compilations, %s" % (len(cases), "all the same" if not bad else "%d different" % len(bad)))
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
