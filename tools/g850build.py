#!/usr/bin/env python3
"""Assemble a program for the PC-G850V(S) and write the files needed to move it to a machine.

    python3 tools/g850build.py examples/ex_hello.asm [--org 0100]

Writes, next to each other in build/:
  NAME.bin   the raw code, for an emulator that loads binaries
  NAME.hex   Intel HEX (CR LF line ends), for the monitor's R command over the serial port
  NAME.txt   the bytes as monitor S/E input, 8 per line, with the D-command checksum
             of every 16-byte block so a typed-in copy can be checked
and prints the size, the address range and the monitor USER command the program needs.
The source must start with "org" at the same address (default 0100h). Needs z88dk in ~/tools/z88dk.
"""
import os, subprocess, sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
Z88 = os.path.expanduser("~/tools/z88dk")


def ihex(data, org, reclen=16):
    lines = []
    for off in range(0, len(data), reclen):
        chunk = data[off:off + reclen]
        addr = org + off
        rec = bytes([len(chunk), addr >> 8, addr & 0xFF, 0]) + chunk
        lines.append(":" + rec.hex().upper() + "%02X" % (-sum(rec) & 0xFF))
    lines.append(":00000001FF")
    return "\r\n".join(lines) + "\r\n"


def typein(data, org):
    out = []
    for blk in range(0, len(data), 16):
        a = org + blk
        part = data[blk:blk + 16]
        out.append("%04X: %s" % (a, " ".join("%02X" % b for b in part[:8])))
        if len(part) > 8:
            out.append("%04X: %s" % (a + 8, " ".join("%02X" % b for b in part[8:])))
        # The monitor's D command shows the sum of the whole 16-byte block at (a & FFF0h);
        # it matches this value when the block is fully covered by the program.
        note = "" if len(part) == 16 else " (these %d bytes only; D adds the rest of the block)" % len(part)
        out.append("      D%04X checksum %02X%s" % (a, sum(part) & 0xFF, note))
    return "\n".join(out) + "\n"


def main():
    args = sys.argv[1:]
    org = 0x0100
    if "--org" in args:
        i = args.index("--org")
        org = int(args[i + 1], 16)
        del args[i:i + 2]
    if len(args) != 1:
        sys.exit(__doc__)
    src = args[0]
    name = os.path.splitext(os.path.basename(src))[0]
    outdir = os.path.join(ROOT, "build")
    os.makedirs(outdir, exist_ok=True)
    base = os.path.join(outdir, name)
    env = dict(os.environ, PATH=os.path.join(Z88, "bin") + ":" + os.environ["PATH"],
               ZCCCFG=os.path.join(Z88, "lib", "config"))
    r = subprocess.run(["z88dk-z80asm", "-b", "-I" + os.path.join(ROOT, "inc"),
                        "-o" + base + ".bin", src], capture_output=True, text=True, env=env)
    if r.returncode:
        sys.exit(r.stdout + r.stderr)
    obj = os.path.splitext(src)[0] + ".o"        # the assembler leaves its object next to the source
    if os.path.exists(obj):
        os.replace(obj, base + ".o")
    data = open(base + ".bin", "rb").read()
    end = org + len(data) - 1
    if end >= 0x7700:
        sys.exit("program ends at %04Xh: beyond the RAM a program can use" % end)
    open(base + ".hex", "w", newline="").write(ihex(data, org))
    open(base + ".txt", "w").write(typein(data, org))
    user_end = max(end | 0xFF, 0x01FF)          # USER takes an end address; round up to a page
    print("%s: %d bytes, %04Xh-%04Xh" % (name, len(data), org, end))
    print("wrote build/%s.bin, build/%s.hex, build/%s.txt" % (name, name, name))
    print("on the machine: MON, then USER%04X (or larger), then load, then G%X" % (user_end, org))


if __name__ == "__main__":
    main()
