#!/usr/bin/env python3
"""Check pkforth's eZ80 emulator (tools/ez80sim.c) against CEmu's eZ80 core.

    python3 pkforth/tests/ez80check/ez80check.py [N] [--seed S]

pkforth's eZ80 tests run on ez80sim, which was written with the compiler; this compares it
with an independent eZ80: the core of CEmu, the TI-84 Plus CE emulator
(https://github.com/CE-Programming/CEmu). ez80xcheck.c runs N random single instructions
(default 200000) in ADL mode on both, and compares the registers, the documented flags and
the memory written. The cycles are counted, not compared: CEmu's come from the TI-84 Plus
CE's memory, which a plain machine does not have.

CEmu is under the GPL: its files are not part of this repository. They are downloaded at a
fixed commit, checked against their SHA-256 sums, kept in pkforth/build/ext/, and built with
cemu_shim.c, which stands in for the rest of CEmu (shim/ replaces two of its headers).
Needs a C compiler and, the first time, the network (without it, the check is skipped).
"""
import hashlib, os, subprocess, sys, urllib.request

HERE = os.path.dirname(os.path.abspath(__file__))
FORTH = os.path.dirname(os.path.dirname(HERE))
sys.path.insert(0, FORTH)
import build  # noqa: E402   pkforth/build.py: the C compiler

COMMIT = "d086019633ea4227d3857f0ceb58ad5ad071a55f"
URL = "https://raw.githubusercontent.com/CE-Programming/CEmu/%s/core/%s"
FILES = {
    "cpu.c": "a5aec71f499fe97c30733c6150c6d82cf53dc346cffe1f98d97c6c01eeda085a",
    "cpu.h": "2e486f5c04803215383532bb2afed37134414e9e53e3b4b7c8c6fc02b31296fe",
    "registers.h": "a1c75ac01fcabb86ae14fe03d50acd99ea5f9f443798751d90072eac30fadd70",
    "defines.h": "3241dbfafbbaeed8432bdb5ac5e0c3093968b3fb79c68184567f291e381bb006",
    "atomics.h": "8f4362974d9bdf03245aedd4b46ee5b8224a9f32686c60829d1c51a07a6383e8",
    "control.h": "9fc5e32f5cc8c306107e41872b27b32c0e53c78bc039522b5127887d71e033bd",
    "interrupt.h": "f7b4730c7a2ea3dcb4dd455fd3107935761f90b95345d0d60723383fb933fabf",
    "schedule.h": "07849cb19de228fe3a4764e646f002182e34f380b17f713f52395a9f9577fedf",
    "bus.h": "fbdd18520d6fd001913045d880fdaeb711a0d073d8798997fdf6b91d2d8abcc1",
    "port.h": "beac8119243526926c08af1ebc11adfd2607e1d8b3dd1e588a6e613d2ceadfae",
    "debug/debug.h": "cfde4ace8c21e6b3d8c8ab64d68f3cef6378f2e04e9422fe78de0e20a3d25594",
}
CORE = os.path.join(FORTH, "build", "ext", "cemu-" + COMMIT[:12], "core")


def fetch():
    """CEmu's files, downloaded once and checked"""
    for name, sha in FILES.items():
        path = os.path.join(CORE, *name.split("/"))
        data = open(path, "rb").read() if os.path.exists(path) else None
        if data is None or hashlib.sha256(data).hexdigest() != sha:
            try:
                data = urllib.request.urlopen(URL % (COMMIT, name), timeout=60).read()
            except OSError as e:                # offline: skipped, as asm_check.py without z88dk
                print("skip  ez80check: cannot download CEmu's %s (%s)" % (name, e))
                return False
            if hashlib.sha256(data).hexdigest() != sha:
                sys.exit("ez80check: CEmu's %s does not have the expected SHA-256" % name)
            os.makedirs(os.path.dirname(path), exist_ok=True)
            open(path, "wb").write(data)
    return True


def main():
    args = sys.argv[1:]
    seed = "0"
    if "--seed" in args:
        i = args.index("--seed")
        seed = args[i + 1]
        del args[i:i + 2]
    n = args[0] if args else "200000"
    if not fetch():
        return 0
    out = os.path.join(FORTH, "build", "ez80check")
    os.makedirs(out, exist_ok=True)
    srcs = [os.path.join(HERE, "ez80xcheck.c"), os.path.join(HERE, "cemu_shim.c"), os.path.join(CORE, "cpu.c")]
    exe = build.exe(os.path.join(out, "ez80xcheck"))
    if build.stale(exe, srcs + [os.path.join(FORTH, "tools", "ez80sim.c"), os.path.join(HERE, "cemu_shim.h")]):
        # cpu.c finds CEmu's headers next to it; emu.h and mem.h, which are not there, in shim/
        build.compile(os.path.join(out, "ez80xcheck"), srcs,
                      includes=[os.path.join(HERE, "shim"), HERE, CORE, os.path.join(FORTH, "tools")],
                      std="gnu11", warnings=False)
    r = subprocess.run([exe, n, seed], capture_output=True, text=True)
    lines = r.stderr.strip().splitlines()
    print(("ok    " if r.returncode == 0 else "FAIL  ") + (lines[-1] if lines else "no output"))
    if r.returncode:
        print(r.stderr)
    return r.returncode


if __name__ == "__main__":
    sys.exit(main())
