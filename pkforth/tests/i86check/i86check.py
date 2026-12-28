#!/usr/bin/env python3
"""Check pkforth's 8086 and 80186 (tools/i86core.h) against real processors.

    python3 pkforth/tests/i86check/i86check.py

The SingleStepTests (https://github.com/SingleStepTests, by Daniel Balsom, MIT licence) hold
single instructions with the registers and the memory before and after, recorded on a chip.
This runs the minimal suite of the 8086 (an Intel 80C86: every documented opcode), and for
the instructions that the 80186 adds, some of those of the NEC V20, which has them too.

The files are not part of this repository: they are downloaded at a fixed commit, about 20 MB,
and kept in pkforth/build/ext/. Needs a C compiler and, the first time, the network (without
it, the check is skipped).
"""
import gzip, os, subprocess, sys, urllib.request
from concurrent.futures import ThreadPoolExecutor

HERE = os.path.dirname(os.path.abspath(__file__))
FORTH = os.path.dirname(os.path.dirname(HERE))
sys.path.insert(0, FORTH)
import build  # noqa: E402   pkforth/build.py: the C compiler

RAW = "https://raw.githubusercontent.com/SingleStepTests/%s/%s/%s"
I8086 = ("8086", "b5cf1e37482db4f185964bca7804ef3c9d7a4c1f", "v2/minimal/core")
V20 = ("v20", "ac81c1125c0450da88b5bb420f015584afee58c9", "v1_native_binary")
# the opcodes the 80186 adds, with the flags they define
SHIFTS = ["C1.0", "C1.1", "C1.2", "C1.3", "C1.4", "C1.5", "C1.7", "C0.4", "C0.7"]
V20_FILES = [(["60", "61", "68", "6A", "C8", "C9"], 0x0CD5), (["69", "6B"], 0x0801), (SHIFTS, 0x00C5)]
# opcodes that Intel does not document: they stop pkforth's processor
UNDOCUMENTED = {"0F", "C0", "C1", "C8", "C9", "D6", "F1", "D0.6", "D1.6", "D2.6", "D3.6", "F6.1", "F7.1", "FF.7"} \
    | {"%02X" % n for n in range(0x60, 0x70)} | {"%02X" % n for n in range(0xD8, 0xE0)}
V20_COUNT = "1500"
EXT = os.path.join(FORTH, "build", "ext")


def download(repo, commit, path):
    """the file, unpacked if it is a .gz, downloaded once; its path"""
    out = os.path.join(EXT, "sst-%s-%s" % (repo, commit[:12]), *path.split("/"))
    if out.endswith(".gz"):
        out = out[:-3]
    if not os.path.exists(out):
        data = urllib.request.urlopen(RAW % (repo, commit, path), timeout=120).read()
        if path.endswith(".gz"):
            data = gzip.decompress(data)
        os.makedirs(os.path.dirname(out), exist_ok=True)
        with open(out + ".part", "wb") as f:
            f.write(data)
        os.replace(out + ".part", out)
    return out


def main():
    try:
        index = open(download(I8086[0], I8086[1], I8086[2] + "/index.csv")).read()
        names = sorted({c for line in index.splitlines() for c in line.replace('"', "").split(",") if c.endswith((".MOO", ".MOO.gz"))})
        names = sorted({n.split("/")[-1].split(".MOO")[0] for n in names} - UNDOCUMENTED)
        names = [n + ".MOO.gz" for n in names]
        with ThreadPoolExecutor(8) as pool:
            files = list(pool.map(lambda n: download(I8086[0], I8086[1], I8086[2] + "/" + n), names))
            groups = [(list(pool.map(lambda n: download(V20[0], V20[1], "%s/%s.MOO.gz" % (V20[2], n)), ns)), mask)
                      for ns, mask in V20_FILES]
    except OSError as e:                        # offline: skipped, as ez80check.py
        print("skip  i86check: cannot download the SingleStepTests (%s)" % e)
        return 0
    if len(files) < 270:
        print("FAIL  i86check: only %d files in the index" % len(files))
        return 1
    exe = build.exe(os.path.join(FORTH, "build", "i86xcheck"))
    src = [os.path.join(HERE, "i86xcheck.c"), os.path.join(FORTH, "tools", "i86core.h")]
    if build.stale(exe, src):
        build.compile(exe, src[:1])
    rc = 0
    print("8086:", flush=True)
    rc |= subprocess.run([exe, "0", "0", "FFFF"] + files).returncode
    for fs, mask in groups:
        print("80186, %s:" % " ".join(os.path.basename(f)[:-4] for f in fs), flush=True)
        rc |= subprocess.run([exe, "1", V20_COUNT, "%X" % mask] + fs).returncode
    print("i86check: %s" % ("FAILED" if rc else "all passed"))
    return 1 if rc else 0


if __name__ == "__main__":
    sys.exit(main())
