#!/usr/bin/env python3
"""Build a program for the PC-G850V(S) and write the files needed to move it to a machine.

    python3 tools/g850build.py examples/asm/ex_hello.asm [--org 0100]
    python3 tools/g850build.py examples/forth/loan.fs [--org 0100] [PKFORTH-OPTIONS]

An assembly source is assembled with z88dk; it must start with "org" at the same address
(default 0100h). A Forth source (.fs) is compiled and assembled by pkforth, with --target g850,
the options of the source's "\ pkforth" lines (such as "\ pkforth --float bcd"), then those
given (such as --size; --org is passed on too): pkforth, in ../pkforth/, is
built first if it is missing or older than its sources, so it never needs to be called by its
path. Its assembly is build/NAME.asm.

Writes, next to each other in build/:
  NAME.bin   the raw code, for an emulator that loads binaries
  NAME.hex   Intel HEX (CR LF line ends), for the monitor's R command over the serial port
  NAME.txt   the bytes as monitor S/E input, 8 per line, with the D-command checksum
             of every 16-byte block so a typed-in copy can be checked
and prints the size, the address range and the monitor USER command the program needs (for a
Forth program, with room for its stacks). An assembly source needs z88dk in ~/tools/z88dk; a
Forth source needs only a C compiler, to build pkforth.
"""
import os, subprocess, sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
PKFORTH_DIR = os.path.join(os.path.dirname(ROOT), "pkforth")
STACKS = {"--dstack": 256, "--rstack": 128, "--fstack": 16}   # pkforth's defaults (fstack in numbers)


def stack_bytes(options):
    """Bytes pkforth puts at the end of the USER area: the stacks the options ask for, the
    float stack of --float bcd at 8 bytes a number, and the 2-byte spare cell. (--float
    f32-stack and f64-stack keep their float stack in the program.)"""
    size = dict(STACKS)
    bcd = False
    for i, a in enumerate(options[:-1]):
        if a in size:
            v = options[i + 1]
            size[a] = int(v[2:], 16) if v.lower().startswith("0x") else int(v[:-1], 16) if v.lower().endswith("h") else int(v)
        elif a == "--float":
            bcd = options[i + 1] == "bcd"
    return size["--dstack"] + size["--rstack"] + (8 * size["--fstack"] if bcd else 0) + 2


def source_options(src):
    """The pkforth options of a Forth source's "\\ pkforth OPTIONS" lines."""
    opts = []
    with open(src, encoding="latin-1") as f:
        for line in f:
            if line.startswith("\\ pkforth "):
                opts += line.split()[2:]
    return opts


def pkforth():
    """The path of the pkforth compiler, built first if it is missing or out of date."""
    sys.path.insert(0, PKFORTH_DIR)
    import build
    return build.ensure_pkforth()


def compile_forth(src, options, outdir):
    """Compile a Forth source with pkforth for the PC-G850V(S), and assemble it with pkforth;
    writes NAME.asm and NAME.bin in outdir."""
    base = os.path.join(outdir, os.path.splitext(os.path.basename(src))[0])
    for args in ([*options, src, "-o", base + ".asm"], [base + ".asm", "-o", base + ".bin"]):
        r = subprocess.run([pkforth(), "--target", "g850", *args], capture_output=True, text=True)
        if r.returncode:
            sys.exit((r.stderr or r.stdout).strip())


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
    sources = [a for a in args if a.lower().endswith((".asm", ".fs"))]
    if len(sources) != 1:
        sys.exit(__doc__)
    src = sources[0]
    forth = src.lower().endswith(".fs")
    options = [a for a in args if a != src]
    if forth:
        options = source_options(src) + options
    if options and not forth:
        sys.exit("unknown option %s (pkforth's options go with a .fs source)" % options[0])
    name = os.path.splitext(os.path.basename(src))[0]
    outdir = os.path.join(ROOT, "build")
    os.makedirs(outdir, exist_ok=True)
    base = os.path.join(outdir, name)
    if forth:
        compile_forth(src, options + ["--org", "%04Xh" % org], outdir)
    else:
        from runex import z88dk
        z80asm, env = z88dk()
        r = subprocess.run([z80asm, "-b", "-I" + os.path.join(ROOT, "inc"),
                            "-o" + base + ".bin", src], capture_output=True, text=True, env=env)
        if r.returncode:
            sys.exit(r.stdout + r.stderr)
        obj = os.path.splitext(src)[0] + ".o"    # the assembler leaves its object next to the source
        if os.path.exists(obj):
            os.replace(obj, base + ".o")
    data = open(base + ".bin", "rb").read()
    end = org + len(data) - 1
    if end >= 0x7700:
        sys.exit("program ends at %04Xh: beyond the RAM a program can use" % end)
    open(base + ".hex", "w", newline="").write(ihex(data, org))
    open(base + ".txt", "w").write(typein(data, org))
    user_end = max(end | 0xFF, 0x01FF)          # USER takes an end address; round up to a page
    if forth:                                   # the stacks are at the end of the USER area
        stacks = stack_bytes(options)
        user_end = (end + stacks) | 0xFF
    print("%s: %d bytes, %04Xh-%04Xh" % (name, len(data), org, end))
    rel = os.path.relpath(base)
    print("wrote %s.bin, %s.hex, %s.txt" % (rel, rel, rel))
    print("on the machine: MON, then USER%04X (or larger), then load, then G%X" % (user_end, org))
    if forth:
        print("(this includes %d bytes for pkforth's stacks; a program that uses files, CIRCLE or"
              " PAINT also needs BASIC's free memory above the USER area)" % stacks)


if __name__ == "__main__":
    main()
