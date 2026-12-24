# MAME's LH5801 core, in pkforth

`5801tbl.hxx` is the instruction table of MAME's Sharp LH5801 emulator
(`src/devices/cpu/lh5801/5801tbl.hxx`), by Peter Trauner, under the BSD-3-Clause licence
(`BSD-3-Clause.txt`, MAME's `docs/legal/BSD-3-Clause`: the copyright holder is Peter Trauner,
as the file's header says). Copied unchanged from https://github.com/mamedev/mame at commit
22513fb6fe281f5ccb75aaddb6417a12a66c313d, the file's latest change.

pkforth's LH5801 machine, `tools/lh5801sim.cpp`, compiles it inside a small stand-in for the
MAME classes it uses (memory spaces, registers, the cycle counter). The encodings of
pkforth's LH5801 assembler (`src/asm/lh5801asm.c`) come from the same core's disassembler
(`5801dasm.cpp`, same author and licence), whose tables are not copied.
