#!/usr/bin/env python3
"""Check pkforth's Z80 emulator (pkforth/tools/z80sim.c) against the PC-G850VS emulator.

    python3 Sharp-PC-G850VS/forth/simcheck.py [N]

pkforth's own tests run on z80sim, so z80sim must behave like a real Z80. Two checks:
  1. z80xcheck.c: N random single instructions (default 300000) on z80sim and on the Z80
     core of g800 that rt850 uses; registers, flags, memory and T-states must agree,
     except for the differences listed in z80xcheck.c (g800's, not z80sim's).
  2. whole programs: pkforth's benchmarks, fuzz programs and float fuzz programs (the
     floating-point library uses the shadow registers), compiled with --target g850
     --no-break (no ROM calls, no output), run on z80sim and on rt850; the T-states and
     the results at PAD must be identical. (Except that g800 counts ADD IX,rr, used by
     CATCH, as 10 T instead of 15: such a program may take 5 T more per CATCH on z80sim.)
Uses g800's Z80 core in tools/rt850/g800/, as rt850 does.
"""
import os, random, subprocess, sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import rt850machine as rm  # noqa: E402



def instructions(n):
    os.makedirs(rm.OUT, exist_ok=True)
    rb = rm.rtbuild
    exe = rb.cbuild.compile(os.path.join(rm.OUT, "z80xcheck"), [os.path.join(HERE, "z80xcheck.c"), rb.z80fix()],
                            includes=[rb.G800, os.path.join(rm.PKFORTH, "tools")], defines=rb.DEFINES,
                            std="gnu99", warnings=False, extra=rb.cflags())
    r = subprocess.run([exe, str(n)], capture_output=True, text=True)
    print(("ok    " if r.returncode == 0 else "FAIL  ") + r.stderr.strip().splitlines()[-1])
    if r.returncode:
        print(r.stderr)
    return r.returncode == 0


def programs(nfuzz=40, nffuzz=10):
    sim, rt = rm.machine.Z80Sim(), rm.RT850(big=True)
    fz, ff, bench = rm.pkforth_module("fuzz"), rm.pkforth_module("ffuzz"), rm.pkforth_module("bench")
    out = os.path.join(rm.OUT, "simcheck")
    os.makedirs(out, exist_ok=True)
    cases = []
    for f in sorted(os.listdir(bench.BENCH)):
        if f.endswith(".fs"):
            cases.append((f[:-3], open(os.path.join(bench.BENCH, f)).read() + "\n: MAIN BENCH $7B00 ! ;\n", fz.NRES * 2))
    for i in range(nfuzz):
        cases.append(("fuzz%d" % i, fz.gen_program(random.Random(4242 + i)), fz.NRES * 2))
    for i in range(nffuzz):
        cases.append(("ffuzz%d" % i, ff.gen_program(random.Random(4343 + i)), ff.NRES * 2))
    bad = nix = 0
    for name, src, nbytes in cases:
        fs, asm = os.path.join(out, name + ".fs"), os.path.join(out, name + ".asm")
        open(fs, "w").write(src)
        r = subprocess.run([rm.machine.PKFORTH, "--target", "g850", "--no-break", fs, "-o", asm],
                           capture_output=True, text=True)
        if r.returncode:
            print("FAIL  %s: %s" % (name, r.stderr.strip()))
            bad += 1
            continue
        a = sim.run(asm, dumps=[(0x7B00, nbytes)], max_states=2000000000)
        b = rt.run(asm, dumps=[(0x7B00, nbytes)], max_states=0x7FFFFFFF)
        same = (a.status, a.dumps) == (b.status, b.dumps)
        d = a.states - b.states
        if same and d and d % 5 == 0 and d > 0 and "add     ix," in open(asm).read():
            nix += 1                # g800 counts ADD IX,rr as 10 T, a Z80 takes 15 (rt_catch)
        elif not same or d:
            print("FAIL  %s: z80sim %s %d T, rt850 %s %d T%s" % (name, a.status, a.states, b.status, b.states,
                  "" if a.dumps == b.dumps else ", results differ"))
            bad += 1
    print(("ok    " if not bad else "FAIL  ") + "%d programs give the same results and T-states on z80sim and rt850%s"
          % (len(cases) - bad, " (%d of them 5 T per ADD IX more on z80sim: g800 counts 10 T, a Z80 15)" % nix if nix else ""))
    return not bad


if __name__ == "__main__":
    n = int(sys.argv[1]) if len(sys.argv) > 1 else 300000
    sys.exit(0 if instructions(n) & programs() else 1)
