# 13. The assembler

pkforth assembles what it writes. One C engine (`src/asm/`) serves its eight processor families: the Z80, the eZ80, the 68000, the LH5801, the 6502, the 6809, the 8086 with the 80186, and the HD61700. So pkforth alone turns a Forth program into a binary or a calculator's program file, with no other assembler and no Python.

The output is in each processor's own syntax, the one its maker or its usual assembler defined. Code editors and other toolchains read it, and another assembler gives the same bytes. It is also the syntax of a program's own assembly, between `CODE` and `END-CODE` ([5.b](05b-embedded-assembler.md)):

| Processor | Syntax | Other assemblers that take it |
|---|---|---|
| Z80 | Zilog's mnemonics and directives (`defb`, `defw`, `defm`, `defs`, `org`, `equ`) | z88dk-z80asm (pkforth's tests check it, byte for byte), and Zilog-syntax assemblers in general |
| eZ80 | Zilog's for the eZ80 in ADL mode (ZDS II): `.assume adl=1`, `dw24` | ZDS II; z88dk-z80asm `-mez80` once `dw24` is written `defp` |
| 68000 | Motorola's (`dc.b`, `dc.w`, `dc.l`, `ds.b`, `even`, `org`, `equ`, `$` for hexadecimal, `(ADDR).w`) | vasm (`-Fbin -m68000`), Devpac, A68k |
| LH5801 | Sharp's mnemonics in the syntax of TASM (the Telemark assembler) with Jeff Birt's LH5801 table, `TASM5801.TAB`: `.org`, `.byte`, `.word` after `.msfirst`, `.block`, `.equ` | TASM 3.2 with that table, as Jeff Birt's PC-1500 ROM disassembly is built |
| 6502 | MOS Technology's mnemonics and operands in the syntax of TASM with its 6502 table, `TASM65.TAB`: `.org`, `.byte`, `.word` (low byte first), `.text`, `.block`, `.equ`, `=` | TASM 3.2 with that table, and 6502 assemblers that take TASM's directives and read expressions from left to right |
| 8086, 80186 | NASM's (the Netwide Assembler): Intel's mnemonics, the destination first, `[address]` for memory, `cpu`, `bits 16`, `section`, `org`, `equ`, `db`, `dw`, `resb` | NASM (`-f bin`) |
| HD61700 | that of HD61, Ao's cross assembler: Casio's mnemonics and Ao's for the instructions that Casio did not document, `$0` to `$31` for the registers, `&H` for hexadecimal; `ORG`, `EQU`, `DB`, `DW`, `DS` | HD61 |
| 6809 | Motorola's mnemonics, operands and directives: `ORG`, `EQU`, `FCB`, `FCC`, `FDB`, `RMB`, `SETDP` | lwasm (`--raw`) and other 6809 assemblers |

**Not tested with the other assemblers.** Only z88dk runs in pkforth's tests, and clang for single instructions of the 8086 ([13.5](#135-testing)). vasm, Devpac, A68k, ZDS II, TASM, NASM and HD61 have not assembled pkforth's output: the syntax follows their manuals.

## 13.1 Using it

```sh
pkforth --target z80 prog.fs -o prog.bin       # compile, then assemble
pkforth --target ti84ce prog.fs -o prog.8xp    # ... and pack for the calculator
pkforth --target ti92p prog.fs -o prog.9xz
pkforth --target c64 prog.fs -o prog.prg        # ... with a Commodore's load address
pkforth --target dos prog.fs -o prog.com        # a DOS program
pkforth --target fx870p prog.fs -o prog.bas     # a BASIC program for Casio's FX-870P
pkforth --target z80 prog.fs -l prog.lst       # also a listing
pkforth --target m68k mine.asm -o mine.bin     # assemble a file written by hand
```

The output's extension chooses what pkforth writes ([chapter 2](02-command-line.md)). It assembles its output even when it writes a `.asm`: an error there is pkforth's own, and is reported as an internal error. A file given to pkforth as `.asm` or `.s` is only assembled, for the processor of `--target`.

The listing has one line per source line: the address, up to 8 of its bytes, the line number and the text.

```text
000100  CD 0B 01                    9          call    w_main
```

## 13.2 What it takes

The same engine reads all seven syntaxes (the LH5801 and the 6502 share TASM's). What differs:

| | Zilog (Z80, eZ80) | Motorola (68000) | TASM (LH5801, 6502) | NASM (8086) | HD61 (HD61700) | Motorola (6809) |
|---|---|---|---|---|---|---|
| A label | in column 1 with a colon, or indented with a colon | in column 1, with or without a colon | in column 1, with or without a colon | anywhere, with a colon | anywhere, with a colon | in column 1, with or without a colon |
| A constant | `NAME equ EXPR`, `NAME: equ EXPR` | `NAME equ EXPR`, `NAME = EXPR` | `NAME .equ EXPR`, `NAME = EXPR` | `NAME equ EXPR`, `NAME: equ EXPR` | `NAME EQU EXPR` | `NAME equ EXPR`, `NAME = EXPR` |
| Here | `$` | `*` | `$` or `*` | `$` | none: a label | `*` |
| Hexadecimal | `0FFh`, `$FF`, `0xFF` | `$FF`, `0FFh` | `$FF`, `0FFh` | `0FFh`, `$0FF`, `0xFF` | `&HFF`, `0FFh`, `0xFF` | `$FF`, `0FFh` |
| Data | `defb`/`db`/`defm`, `defw`/`dw`, `dw24`/`defp`, `defs`/`ds` | `dc.b`, `dc.w`, `dc.l`, `ds.b`, `ds.w`, `ds.l`, `even` | `.byte`/`.db`/`.text`, `.word`/`.dw`, `.block`, `.fill` | `db`, `dw`, `resb`, `resw` | `DB`, `DW`, `DS` | `fcb`, `fcc`, `fdb`, `rmb` |
| Expressions | with C's precedence | with C's precedence | strictly from left to right, as TASM reads them: `(V >> 8)` | with C's precedence | with C's precedence | with C's precedence |
| A comment | `;` | `;`, or `*` in column 1 | `;` | `;` | `;` | `;`, or `*` in column 1 |

Numbers are also binary (`%1010` or `1010b`), and a character in quotes (`'A'`). Strings go in double quotes. Labels are case-sensitive and mnemonics are not. `org` may appear more than once: the binary runs from the lowest address assembled to the highest, with zeros between.

A label, a name or an operand is at most 255 characters, and a data line holds at most 64 items: anything longer is an error, never cut short. A line may be of any length.

The instructions of each processor:
- **Z80:** every documented instruction, and those that use IXH, IXL, IYH and IYL.
- **eZ80:** ADL mode only (24-bit addresses: `jp`, `call`, `ld rr,nn` and `ld (nn)` take 3 bytes), with the eZ80's own instructions: `ld rr,(hl)` and `ld (hl),rr`, `ld rr,(ix+d)` and back, `lea`, `pea`, `mlt`, `tst`, `in0`, `out0`, `ld mb,a`, `slp`, `stmix`, `rsmix`. Of the mode suffixes, only `.sil` is taken, on `add`, `adc` and `sbc hl,rr` (`rr` not `sp`): 16-bit arithmetic with the carry out of bit 15, for the Z80's float routines. The others (`.lil`, `.sis`...) are not, and nor are `ld b,b`, `ld c,c`, `ld d,d` and `ld e,e`, whose opcodes are the suffixes.
- **68000:** the 68000's instructions and addressing modes, with the sizes `.b`, `.w` and `.l`. Not taken: the 68010's and later, `movep`, `abcd`, `sbcd`, `nbcd`, `chk`, `tas`, `reset`, `move usp`.
- **LH5801:** every instruction, with `(X)` for memory in ME0 and `#(X)` for ME1. The encodings come from MAME's LH5801 disassembler (`5801dasm.cpp`, Peter Trauner, BSD-3-Clause).
- **6502:** the 151 opcodes of the NMOS 6502, as MOS's programming manual gives them, and none of the 65C02's. The operands: none or `A` (`ASL A`), `#n`, an address, `ADDR,X` and `ADDR,Y`, `(zp,X)`, `(zp),Y` and `JMP (ADDR)`. An instruction that has no form for an operand is an error: `STA #1`, `STX ADDR,X`, `STY ADDR,X` with an address past FFh.
- **8086 and 80186:** the documented instructions of each level, without a coprocessor's. After `cpu 8086`, those that the 80186 adds are errors: `push` and `imul` with a constant, a shift by another constant than 1, `pusha`, `popa`, `enter`, `leave`, `bound`, `ins` and `outs`. The size of a memory operand is written, `byte` or `word`, when no register gives it: `inc word [bx]`. A label alone is its address, and `[label]` what is there. `section .text` and `section .data` may alternate: each one's lines are put together, the code first.
- **HD61700:** every instruction that HD61 takes, 1,125 forms. `$n` is a register, `($n)` the memory at the address in a pair of them, `(IX+$n)`, `(IX-$n)`, `(IX+5)` and the same with IZ the memory at an index. As with HD61's default level, a second operand `$31`, `$30` or `$0` is written through SX, SY or SZ, which hold these numbers on Casio's machines: a byte shorter. A jump may be the last operand of most operations on registers (`SBW $0,$30,JR loop`).
- **6809:** the documented instructions, as Motorola's programming manual gives them, with every indexed form: `,X`, `5,X`, `A,X` `B,X` `D,X`, `,X+` `,X++` `,-X` `,--X`, `ADDR,PCR`, and the same in brackets for an indirect address, `[4,S]`. `<ADDR` is an address in the direct page, `>ADDR` a 16-bit one. `ASL` and `LSL`, `BHS` and `BCC`, `BLO` and `BCS` are the same instructions.

## 13.3 How it assembles

The engine reads the text once into lines, then runs passes over them until no address moves, and then a last pass that writes the bytes and reports the errors. In the passes before the last one, a label may still hold the address of the pass before, so the engine reports no errors there.

Some instructions have two lengths, and each processor chooses:
- **68000:** an unsized branch (`bra`, `bne`...) starts as a word branch. At the end of each pass, one whose target is within reach of a byte, with a margin of 2, becomes short for good. `.s` and `.w` choose the length themselves.
- **LH5801:** a branch reaches 255 bytes. A branch whose target is further away becomes the opposite branch over a `JMP` (`BZS far` becomes `BZR $+5` / `JMP far`, and `BCH far` becomes `JMP far`), and the source that pkforth writes holds those two instructions, so that another assembler gives the same bytes.
- **6502:** an address operand takes the zero-page form (2 bytes) when its value is known in the pass that first sees it and is below 100h, and the absolute form (3 bytes) otherwise. Once a statement has taken the absolute form, it keeps it, so that the passes settle; a name defined after its use, even in the zero page, gives the absolute form, so pkforth writes its zero page's names before the code. `LDA ADDR,Y`, which has no zero-page form, is always absolute. A branch reaches −128 to +127 bytes; one whose target is further away becomes the opposite branch over a `JMP` (`BEQ far` becomes `BNE *+5` / `JMP far`), written into the source, as on the LH5801.
- **8086:** a displacement or a constant takes its one-byte form when its value is known in the pass that first sees it and fits. A `jmp` starts short (2 bytes) and becomes near (3) when its target is too far; a conditional jump, which reaches 127 bytes, becomes the opposite jump over a `jmp`, written into the source.
- **HD61700:** `JR` reaches 127 bytes. One whose target is further away becomes `JP`, and the jump inside an operation a `JP` after it, written into the source.
- **6809:** an address takes the direct form (2 bytes) when its value is known in the pass that first sees it and is in the page of `SETDP` (0 at the start), and the extended form (3 bytes) otherwise; an offset takes the shortest of its forms, 0, 5, 8 or 16 bits. A form that has grown stays so. A branch reaches −128 to +127 bytes; one whose target is further away becomes its long form (`BEQ far` becomes `LBEQ far`), and `BRA` and `BSR` become `JMP` and `JSR`, as short as `LBRA` and `LBSR` and faster, written into the source.
- **Z80 and eZ80:** every instruction has one length; pkforth's back end chooses `jr` or `jp` itself ([10.a](10a-z80.md)).

A program that passes the end of the processor's memory (FFFFh for the Z80, the LH5801, the 6502, the 6809, the HD61700, and a segment of the 8086, FFFFFFh for the eZ80, FFFFFFFFh for the 68000) is refused as too large.

## 13.4 Relocations

A TI-92 Plus program is loaded anywhere in RAM, so AMS adds the program's address to every 32-bit field that holds an address of the program. The assembler lists those fields: each value carries a count of the program's labels in it, so `lab`, `lab+4` and `lab2-lab+lab` are addresses and `lab2-lab` is a number. A field whose value is neither (`lab*2`) cannot be moved, and a `.9xz` with one is refused. The `.9xz` holds the list as AMS's relocation table ([8.f](08f-ti92p.md#8f1-the-machine)).

## 13.5 Testing

`tests/asm_check.py` checks the assembler:
- the Z80 and the eZ80 against z88dk-z80asm: every instruction form (about 1000 for each), then the test files compiled for `z80`, `g850`, `ez80` and `ti84ce`, must give the same bytes. Without z88dk this part is skipped;
- the 68000 and the LH5801: instructions whose bytes were checked against the processors' encodings;
- the 6502: each of its 151 opcodes, in its one mode, against a table taken from Ghidra's description of the 6502 (`6502.slaspec`), then the choices of the zero page or the absolute form and a long branch;
- the 8086 and the 80186: every instruction form against clang's assembler, skipped without clang; then the short and long forms, the sections and the long jumps;
- the HD61700: every instruction form against HD61's own table of its instructions, then the long jumps;
- the 6809: each instruction in all its modes, against a table taken from Ghidra's description of the 6809 (`6x09.sinc`), every indexed form with each register, then the choices of the direct page, of an offset's size and of a long branch;
- for each processor, errors that must stay errors (a branch out of reach, a byte out of range, a label defined twice, an instruction at an odd address on the 68000, an operand or a label too long);
- long text that must assemble whole: a long comment, a label of 255 characters, a data line of 64 items.

The rest of the tests run every program through the assembler: on every emulator, each binary is pkforth's ([chapter 12](12-testing-the-compiler.md)).
