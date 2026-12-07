#!/usr/bin/env python3
"""Disassemble ROM code as seen with a given bank at C000 (uses z88dk-dis).

Usage: dis.py BANK ADDR [COUNT_BYTES]     e.g.  dis.py 2 C9DC 64
       dis.py 0 BE62                       (follows nothing; raw listing)
"""
import sys, os, subprocess, tempfile
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "tools"))  # g850rom
from g850rom import image

DIS = os.path.expanduser("~/tools/z88dk/bin/z88dk-dis")


def main():
    bank, addr = int(sys.argv[1], 16), int(sys.argv[2], 16)
    n = int(sys.argv[3], 16) if len(sys.argv) > 3 else 0x40
    mem = image(bank)
    with tempfile.NamedTemporaryFile(suffix=".bin", delete=False) as f:
        f.write(bytes(mem) + bytes(4)); path = f.name   # padding: z88dk-dis reads past the end
    try:
        end = min(addr + n + 3, 0x10000)   # +3: finish an instruction that crosses the end
        out = subprocess.run([DIS, "-mz80", "-o", "0", "-s", hex(addr), "-e", hex(end), path],
                             capture_output=True, text=True).stdout
        lines = [l for l in out.splitlines() if not (l.rfind(";[") >= 0 and
         int(l[l.rfind(";[") + 2:l.rfind("]")], 16) >= addr + n)]
        print("\n".join(lines))
    finally:
        os.unlink(path)


if __name__ == "__main__":
    main()
