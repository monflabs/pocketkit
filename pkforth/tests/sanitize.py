#!/usr/bin/env python3
"""Run pkforth's tests on a build of pkforth with AddressSanitizer and UndefinedBehaviorSanitizer.

    python3 pkforth/tests/sanitize.py [N]

Builds build/sanitize/pkforth with -fsanitize=address,undefined (GCC or Clang), checks that
the sanitizers stop a small program with an overflow, then runs check.py's quick steps, the
Forth 2012 suite (Z80, LH5801) and N fuzz programs (default 100) for each processor, with
that pkforth (machine.py takes it from PKFORTH_EXE). A memory error
(an access out of bounds, a use after free...) or undefined behaviour (an overflow of a
signed number, a shift too far...) stops pkforth and writes a report into build/sanitize/;
any report, or any failed step, fails the run. Leaks are not checked: pkforth frees little
before it exits, on purpose.

Skipped with MSVC, which has no UndefinedBehaviorSanitizer, and when the compiler cannot
build with the sanitizers (on Linux, gcc needs libasan and libubsan).
"""
import glob, os, shutil, subprocess, sys, time

HERE = os.path.dirname(os.path.abspath(__file__))
FORTH = os.path.dirname(HERE)
OUT = os.path.join(FORTH, "build", "sanitize")
sys.path.insert(0, FORTH)
import build  # noqa: E402

FLAGS = ["-fsanitize=address,undefined", "-fno-sanitize-recover=all", "-fno-omit-frame-pointer", "-g"]


def build_sanitized():
    """The sanitized pkforth, or None (and why) when it cannot be built here."""
    if build.compiler()[1]:
        return None, "MSVC has no UndefinedBehaviorSanitizer"
    build.ensure_pkforth()                          # writes src/embedded.c
    os.makedirs(OUT, exist_ok=True)
    srcs = [s for s in build.files("src/*.c") + build.files("src/*/*.c") if not s.endswith("embedded.c")]
    try:
        exe = build.compile(os.path.join(OUT, "pkforth"), srcs + [build.EMBEDDED],
                            includes=[os.path.join(FORTH, "src")], extra=FLAGS)
    except SystemExit as e:
        return None, "the compiler cannot build with the sanitizers:\n" + str(e.code)[-600:]
    if b"__asan" not in open(exe, "rb").read():                  # its runtime may be a library
        return None, "the build has no AddressSanitizer in it"
    return exe, None


CANARY = """#include <stdlib.h>
int main(int argc, char **argv) { char *p = malloc(8); (void)argv; p[8 + argc - 1] = 1; return p[0]; }
"""


def canary_caught():
    """Whether a program with an overflow, built the same way, is stopped with a report: else
    the build would pass whatever pkforth does."""
    src = os.path.join(OUT, "canary.c")
    open(src, "w").write(CANARY)
    exe = build.compile(os.path.join(OUT, "canary"), [src], extra=FLAGS)
    r = subprocess.run([exe], capture_output=True, text=True, env=dict(os.environ, ASAN_OPTIONS="detect_leaks=0"))
    # AddressSanitizer's report, or UndefinedBehaviorSanitizer's when it sees the size first (gcc 15)
    return r.returncode != 0 and ("heap-buffer-overflow" in r.stderr or "insufficient space" in r.stderr)


def steps(nfuzz):
    """check.py's quick steps, the Forth 2012 suite on the Z80 and the fuzzer on each processor."""
    import check
    s = list(check.QUICK) + [["tests/suite.py"], ["tests/suite.py", "--target", "lh5801"], ["tests/suite.py", "--target", "6502"],
                                ["tests/suite.py", "--target", "6809"], ["tests/suite.py", "--target", "80186-small"]]
    s += [["tests/fuzz.py", str(nfuzz), "1", "--target", t] for t in ("z80", "ez80", "m68k", "lh5801", "6502", "6809", "8086", "hd61700")]
    return s


def main(nfuzz=100):
    exe, why = build_sanitized()
    if not exe:
        print("skip  the sanitizer build: " + why)
        return 0
    if not canary_caught():
        print("FAIL  the sanitizers do not stop a program with an overflow")
        return 1
    print("ok    the sanitizers stop a program with an overflow")
    for f in glob.glob(os.path.join(OUT, "report*")):
        os.remove(f)
    report = os.path.join(OUT, "report")
    env = dict(os.environ, PKFORTH_EXE=exe,
               ASAN_OPTIONS="detect_leaks=0:log_path=" + report,
               UBSAN_OPTIONS="print_stacktrace=1:log_path=" + report)
    failed = []
    for step in steps(nfuzz):
        print("\n---- " + " ".join(step), flush=True)
        t = time.time()
        r = subprocess.run([sys.executable, os.path.join(FORTH, step[0])] + step[1:], env=env)
        print("---- %s (%.0f s)" % ("ok" if r.returncode == 0 else "FAILED", time.time() - t), flush=True)
        if r.returncode:
            failed.append(" ".join(step))
    reports = sorted(glob.glob(report + "*"))
    for f in reports[:5]:
        print("\n==== " + os.path.basename(f) + "\n" + open(f, errors="replace").read()[:4000])
    print("\nsanitize: %s" % ("all passed, no sanitizer report" if not failed and not reports else
                              "%d step(s) failed, %d sanitizer report(s) in %s" % (len(failed), len(reports), OUT)))
    return 1 if failed or reports else 0


if __name__ == "__main__":
    sys.exit(main(int(sys.argv[1]) if len(sys.argv) > 1 else 100))
