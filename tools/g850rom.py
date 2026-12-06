"""Shared helpers for the PC-G850VS ROM dump in ../roms.

Address model: 0000-003F = base.bin (page-0 vectors), 8000-BFFF = bank 00,
C000-FFFF = selected bank (00..15h). Everything else reads as 00.
"""
import os

ROMDIR = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "roms")
NBANKS = 0x16
TRAMPOLINE = 0x93CB          # CALL 93CBh / DB bank / DW addr
TRAMPOLINES = (0x93CB, 0xBAF0)  # BAF0 = inlined variant (same inline format), reached via JP BB3B


def load_banks(romdir=ROMDIR):
    return [open(os.path.join(romdir, f"rom{i:02x}.bin"), "rb").read() for i in range(NBANKS)]


def load_base(romdir=ROMDIR):
    return open(os.path.join(romdir, "base.bin"), "rb").read()


def image(bank, banks=None, base=None):
    """64 KB memory image as seen with `bank` mapped at C000."""
    banks = banks or load_banks()
    base = base if base is not None else load_base()
    mem = bytearray(0x10000)
    mem[0:len(base)] = base
    mem[0x8000:0xC000] = banks[0]
    mem[0xC000:0x10000] = banks[bank]
    return mem


def rd(mem, a):
    return mem[a & 0xFFFF]


def rd16(mem, a):
    return mem[a & 0xFFFF] | mem[(a + 1) & 0xFFFF] << 8


def resolve(bank, addr, banks):
    """Follow JP chains and 93CB far calls. Returns list of (bank, addr) hops."""
    hops = [(bank, addr)]
    for _ in range(8):
        mem = image(bank, banks)
        op = mem[addr]
        if op == 0xC3:                                   # JP nn
            nb = bank if (n := rd16(mem, addr + 1)) >= 0xC000 else 0
            addr = n; bank = nb if n >= 0xC000 else 0
        elif op == 0xCD and rd16(mem, addr + 1) in TRAMPOLINES:   # far call
            bank, addr = mem[addr + 3], rd16(mem, addr + 4)
        else:
            break
        hops.append((bank, addr))
    return hops
