#!/usr/bin/env python3
"""Check that pkforth's output does not depend on the host's C compiler.

    python3 pkforth/tests/portable.py [N]

Builds pkforth twice more, once with plain char signed and once unsigned (-fsigned-char /
-funsigned-char; MSVC: the default and /J), then compiles the same programs with both and
with the normal build: the test files, the benchmarks and N fuzz programs (default 100),
for each target, with and without the optimiser; the fuzz programs are also run in the
compile-time evaluator (--run). Everything written (asm, messages, exit status) must be
identical. ARM Linux makes char unsigned, macOS, x86 and Windows signed: this finds such a
bug on any machine. Sizes of short, int and long are covered by src/cell.h instead.
"""
import glob, os, random, subprocess, sys

HERE = os.path.dirname(os.path.abspath(__file__))
FORTH = os.path.dirname(HERE)
OUT = os.path.join(FORTH, "build", "portable")
sys.path.insert(0, HERE)
import machine  # noqa: E402
import fuzz  # noqa: E402

build = machine.build


def variants():
    """{name: compiler flags} of the two extra builds."""
    msvc = build.compiler()[1]
    return {"signed-char": [] if msvc else ["-fsigned-char"],
            "unsigned-char": ["/J"] if msvc else ["-funsigned-char"]}


def build_variant(name, flags):
    srcs = [s for s in build.files("src/*.c") + build.files("src/*/*.c") if not s.endswith("embedded.c")]
    return build.compile(os.path.join(OUT, "pkforth-" + name), srcs + [build.EMBEDDED],
                         includes=[os.path.join(FORTH, "src")], extra=flags)


def outputs(exe, cases):
    """What exe writes for each case: (exit status, stdout, stderr, asm) by case name."""
    res = {}
    for name, fs, opts, run in cases:
        asm = os.path.join(OUT, "out.asm")
        if os.path.exists(asm):
            os.remove(asm)
        args = [exe, *opts, fs] + ([] if run else ["-o", asm])
        r = subprocess.run(args, capture_output=True, text=True, cwd=FORTH)
        text = open(asm).read() if os.path.exists(asm) else ""
        # the program's own name appears in its messages
        res[name] = (r.returncode, r.stdout, r.stderr.replace(exe, "pkforth"), text)
    return res


def main(nfuzz=100):
    build.ensure_pkforth()
    os.makedirs(OUT, exist_ok=True)
    exes = {"normal": build.PKFORTH}
    for name, flags in variants().items():
        exes[name] = build_variant(name, flags)

    files = sorted(glob.glob(os.path.join(HERE, "*.fs")) + glob.glob(os.path.join(HERE, "bench", "*.fs")))
    for i in range(nfuzz):
        fs = os.path.join(OUT, "fuzz%d.fs" % i)
        open(fs, "w").write(fuzz.gen_program(random.Random(9000 + i)))
        files.append(fs)
    cases = []
    for fs in files:
        n = os.path.relpath(fs, FORTH)
        for t in ("z80", "g850", "ez80", "m68k", "ti92p", "lh5801", "pc1500", "6502", "c64", "6809", "8086", "dos", "fx890p", "hd61700", "fx870p"):
            cases.append(("%s --target %s" % (n, t), fs, ["--target", t], False))
            cases.append(("%s --target %s --no-opt" % (n, t), fs, ["--target", t, "--no-opt"], False))
        if os.path.basename(fs).startswith("fuzz"):
            dump = ["--dump", "%Xh" % machine.Z80Sim.pad, str(fuzz.NRES * 2)]
            cases.append(("%s --run" % n, fs, ["--target", "z80", "--run"] + dump, True))

    got = {name: outputs(exe, cases) for name, exe in exes.items()}
    bad = 0
    for name, _, _, _ in cases:
        ref = got["normal"][name]
        diff = [v for v in exes if got[v][name] != ref]
        if diff:
            bad += 1
            if bad <= 10:
                print("FAIL  %s: the %s build writes something else" % (name, " and ".join(diff)))
    print(("ok    " if not bad else "FAIL  ") + "%d compilations identical with char signed and unsigned (%d differ)"
          % (len(cases) - bad, bad))
    return not bad


if __name__ == "__main__":
    sys.exit(0 if main(int(sys.argv[1]) if len(sys.argv) > 1 else 100) else 1)
