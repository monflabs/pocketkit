#!/usr/bin/env python3
"""Check pkforth's 6809 (tools/m6809core.h) against MAME's.

    python3 pkforth/tests/m6809check/m6809check.py [N] [--seed S]

pkforth's 6809 tests run on m6809sim, whose processor was written with the compiler; this
compares it with an independent one, that of MAME (https://github.com/mamedev/mame,
src/devices/cpu/m6809, by Nathan Woods and others, BSD-3-Clause), which runs the software of
the Dragon, the Color Computer, Thomson's computers and the Vectrex. m6809xcheck.cpp runs N
random single instructions (default 1000000) on both, and compares the registers, the flags,
the memory written and the cycles.

MAME's files are not part of this repository: they are downloaded at a fixed commit, checked
against their SHA-256 sums and kept in pkforth/build/ext/. The class of MAME's processor is
compiled as it is, without the classes of MAME that it is derived from. Needs a C compiler
and, the first time, the network (without it, the check is skipped).
"""
import hashlib, os, re, subprocess, sys, urllib.request

HERE = os.path.dirname(os.path.abspath(__file__))
FORTH = os.path.dirname(os.path.dirname(HERE))
sys.path.insert(0, FORTH)
import build  # noqa: E402   pkforth/build.py: the C compiler

COMMIT = "824aea80301f1f13802a9b32c36d37f4fbdc85e4"
URL = "https://raw.githubusercontent.com/mamedev/mame/%s/src/devices/cpu/m6809/%s"
FILES = {
    "m6809.cpp": "ba2e2a018b033d4301cc00b219c698c89d0957267d1e977e0b93e1ccfd63f199",
    "m6809.h": "a8581492454d4123fc2548725ad9e7fec0430c0b93e072e4e92a3761a4b72d59",
    "m6809inl.h": "416affb0e6593dd6544576f8f298e897f69d5de0fc736583346da945c472bf60",
    "m6809.lst": "91583a4c718c200f78b60abca9739d4d5aaf97b2c4656c5f4ffd0ff7a70a2ba2",
    "base6x09.lst": "601f44e2b2b87177d276f90072f8b433c10007ae508ae83deab10f76605fda89",
    "m6809make.py": "4c64da3f52075a7cbe292d8fbf51ca04f29e02fece04fc24b68e75dd0d66e547",
}
EXT = os.path.join(FORTH, "build", "ext", "mame-m6809-" + COMMIT[:12])


def fetch():
    """MAME's files, downloaded once and checked"""
    for name, sha in FILES.items():
        path = os.path.join(EXT, name)
        data = open(path, "rb").read() if os.path.exists(path) else None
        if data is None or hashlib.sha256(data).hexdigest() != sha:
            try:
                data = urllib.request.urlopen(URL % (COMMIT, name), timeout=60).read()
            except OSError as e:                # offline: skipped, as asm_check.py without z88dk
                print("skip  m6809check: cannot download MAME's %s (%s)" % (name, e))
                return False
            if hashlib.sha256(data).hexdigest() != sha:
                sys.exit("m6809check: MAME's %s does not have the expected SHA-256" % name)
            os.makedirs(EXT, exist_ok=True)
            open(path, "wb").write(data)
    return True


def between(text, first, last):
    i = text.index(first)
    return text[i:text.index(last, i)]


def generate(out):
    """mame_6809.hxx: the processor's class, its functions and its instructions"""
    def text(name):
        return open(os.path.join(EXT, name), encoding="utf-8").read()
    header, source = text("m6809.h"), text("m6809.cpp")
    members = between(header, "\t// addressing modes\n", "\t// Memory interface\n") \
        + between(header, "\t// CPU registers\n", "\t// Callbacks\n") \
        + between(header, "\t// eat cycles\n", "private:\n") \
        + between(header, "\t// other state\n", "\t// incidentals\n") \
        + "\tinline void execute_one();\n"
    functions = between(source, "uint16_t m6809_base_device::read_tfr_exg_816_register", "//-------------------------------------------------\n//  log_illegal")
    # MAME's own generator makes C++ of the list of instructions; in its folder, as it finds the
    # list's #include by a / in the path, which a path of Windows does not have
    code = subprocess.run([sys.executable, "-I", os.path.join(EXT, "m6809make.py"), "m6809.lst"],
                          cwd=EXT, capture_output=True, text=True, check=True).stdout
    with open(out, "w", encoding="utf-8", newline="\n") as f:
        f.write("struct m6809_base_device : Shim {\n" + members + "};\n"
                + re.sub(r'#include "m6809\.h"', "", text("m6809inl.h")) + functions
                + "void m6809_base_device::execute_one()\n{\n\tswitch(pop_state())\n\t{\n" + code + "\n\t}\n}\n")


def main():
    args = sys.argv[1:]
    seed = "0"
    if "--seed" in args:
        i = args.index("--seed")
        seed = args[i + 1]
        del args[i:i + 2]
    if not fetch():
        return 0
    out = os.path.join(FORTH, "build", "m6809check")
    os.makedirs(out, exist_ok=True)
    src = os.path.join(HERE, "m6809xcheck.cpp")
    exe = build.exe(os.path.join(out, "m6809xcheck"))
    if build.stale(exe, [src, os.path.abspath(__file__), os.path.join(FORTH, "tools", "m6809core.h")]):
        generate(os.path.join(out, "mame_6809.hxx"))
        build.compile(os.path.join(out, "m6809xcheck"), [src], includes=[out, os.path.join(FORTH, "tools")],
                      warnings=False, cxx=True)
    r = subprocess.run([exe, args[0] if args else "1000000", seed], capture_output=True, text=True)
    lines = r.stdout.strip().splitlines()
    print(("ok    " if r.returncode == 0 else "FAIL  ") + (lines[-1] if lines else "no output"))
    if r.returncode:
        print(r.stdout + r.stderr)
    return r.returncode


if __name__ == "__main__":
    sys.exit(main())
