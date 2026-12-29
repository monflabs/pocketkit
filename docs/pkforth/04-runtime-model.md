# 4. Runtime model

pkforth compiles to native code for eight processor families: the Z80, the eZ80, the 68000, the LH5801, the 6502, the 6809, the 8086 with the 80186, and the HD61700. They have different registers, cells and addresses, but the compiled program follows one model on all of them. This chapter describes that model and what changes with the processor. Each processor has its own page for the details:

| Page | Processor | Platforms (`--target`) |
|---|---|---|
| [4.a Z80](04a-z80.md) | Z80 | `g850` (PC-G850V, PC-G850VS), `z80` |
| [4.b eZ80](04b-ez80.md) | eZ80 in ADL mode | `ez80`, `ti84ce` (TI-84 Plus CE) |
| [4.c 68000](04c-m68k.md) | 68000 | `m68k`, `ti92p` (TI-92 Plus) |
| [4.d LH5801](04d-lh5801.md) | Sharp LH5801 | `lh5801`, `pc1500` (PC-1500, PC-1500A) |
| [4.e 6502](04e-6502.md) | MOS 6502 (NMOS) | `6502`, `c64` (Commodore 64) |
| [4.f 8086 and 80186](04f-8086.md) | Intel 8086, 80186 and their 8-bit bus versions | `8086`, `dos`, `fx890p` (Casio FX-890P, Z-1), `z1gr` (Z-1GR) |
| [4.g HD61700](04g-hd61700.md) | Hitachi HD61700 | `hd61700`, `fx870p` (Casio FX-870P), `vx4` (VX-4) |
| [4.h 6809](04h-6809.md) | Motorola 6809 | `6809` |

The processor sets the cell size, the registers and the calling convention. The platform sets what depends on the machine: where the stacks are, how the program starts and ends, `EMIT` and the BREAK key ([4.8](#48-platforms)).

## 4.1 Registers and stacks

On every processor:
- **The top of the data stack (TOS) is in a register.** Most words take their operands there and leave their result there.
- **The rest of the data stack is in memory**, reached through a register that points to it.
- **The return stack is the processor's own call stack**, so a word is called with the processor's call instruction and returns with its return instruction. The Z80 is the exception: there the data stack has the processor's stack pointer, SP, and each word handles its return address ([4.a.2](04a-z80.md#4a2-why-sp-is-the-data-stack)).
- **Between calls, the code keeps more items in registers** than the TOS: the next items, constants, a comparison left in the flags ([chapter 10](10-processor-optimisations.md)). At a call, the stack is put back into its **standard form**: the TOS in its register and the rest in memory. Every word starts and ends in that form, so any word can call any other.

| | Z80 | eZ80 | 68000 | LH5801 | 6502 | 6809 | 8086 | HD61700 |
|---|---|---|---|---|---|---|---|---|
| TOS | HL | HL | D7 | Y | zr0, in the zero page | D | BX | `$0` |
| The rest of the data stack | at SP, growing down | at IX, growing down | at A6, growing down | at U, growing up | two arrays of bytes indexed by X, growing down | at U, growing down | at SI, growing down | at US, growing down |
| Return addresses | on SP, moved out of the way by each word that needs to ([4.a.3](04a-z80.md#4a3-how-calls-are-compiled)) | SP | SP (A7) | S | S | S | SP | SS |
| A word's `>R` cells and `DO` loops | static cells, or a frame on a memory return stack in a recursive word | a frame on SP | a frame on SP | static cells, or a frame on S in a recursive word | static cells or the zero page, or a frame at `zfp` in a recursive word | a frame on S, or Y | a frame on SP | registers that every word keeps, `$20` to `$29`, then a frame on SS |
| Free between words | DE, BC, A | DE, BC, A, IY | D0–D6, A0–A4 | A, X | A, Y, zr1–zr5 | X, Y | AX, CX, DX, DI, BP, ES | `$2`–`$19`, IX, IY, IZ |
| Call, return | `call`, then `ret` or `jp (ix)` | `call`, `ret` | `jsr`, `rts` | `SJP`, `RTN` | `JSR`, `RTS` | `JSR` or `BSR`, `RTS` | `call`, `ret` | `CAL`, `RTN` |

Floats, with the `--float` options of [chapter 6](06-float.md), are two or four cells on the data stack, or on a float stack in the program's data (`--float f32-stack`, `f64-stack`). `--float bcd`, on the PC-G850VS and the PC-1500 only, keeps BASIC's numbers on a float stack of their own ([8.a-1.10](08a-1-g850-words.md#8a-110-basics-numbers), [8.h.8](08h-pc1500.md#8h8-basics-numbers)).

**Where the stacks are**, and how large, is the platform's choice. On the Z80, the data stack and the return addresses share SP, and the memory return stack `rt_rp` of the recursive words starts `--dstack` bytes below the data stack's start. On the other processors, the data stack is an area that its register points to (on the 6502, that X indexes), and the return stack is SP (S on the LH5801, the 6502 and the 6809): the machine's own stack, or an area of the program's. [8.1](08-platforms.md#81-what-differs-between-platforms) compares the platforms, and each platform's page has its memory map.

**At start-up**, the code at the load address saves the caller's stack pointer, sets up the stacks, keeps the empty data stack's pointer in `rt_sp0` (if the program uses `DEPTH` or `CLEAR`), does what the machine needs (clear the screen, set a font), and calls the entry word. **On exit** (the entry word returned, `BYE`, or an uncaught `THROW`) it puts the caller's stack pointer back, undoes what it changed for the machine, and returns to the caller: BASIC, the monitor, TI-OS or AMS. That code is the platform's: each platform's page shows it ([chapter 8](08-platforms.md)).

## 4.2 Cells and addresses

A cell is as wide as the processor's address registers, so **an address always fits in one cell**:

| | Z80 | eZ80 | 68000 | LH5801 | 6502 | 6809 | 8086 | HD61700 |
|---|---|---|---|---|---|---|---|---|
| Cell | 16 bits | 24 bits | 32 bits | 16 bits | 16 bits | 16 bits | 16 bits | 16 bits |
| `1 CELLS` | 2 | 3 | 4 | 2 | 2 | 2 | 2 | 2 |
| Numbers | −32768 to 32767 | −8388608 to 8388607 | −2147483648 to 2147483647 | −32768 to 32767 | −32768 to 32767 | −32768 to 32767 | −32768 to 32767 | −32768 to 32767 |
| Double cell | 32 bits | 48 bits | 64 bits | 32 bits | 32 bits | 32 bits | 32 bits | 32 bits |
| Byte order of a cell | low byte first | low byte first | high byte first | high byte first | low byte first | high byte first | low byte first | low byte first |
| Cells aligned on (`ALIGN`, `ALIGNED`) | 1 | 1 | 2 | 1 | 1 | 1 | 1 | 1 |
| Address bits | 16 | 24 | 24, of a 32-bit address | 16, in two 64 KB spaces | 16 | 16 | 16, of an offset in a segment | 16, in a bank of 64 KB |
| Memory that `@`, `!`, `C@` and `C!` reach | 64 KB | 16 MB | 16 MB | the first space, ME0 | 64 KB | 64 KB | 64 KB, the data segment; all of 1 MB with `@L`, `!L`… | 64 KB, bank 1 |
| A `DEFER`'s code | `jp` (C3h) and 2 bytes | `jp` (C3h) and 3 bytes | `jmp` (4EF9h) and 4 bytes | `JMP` (BAh) and 2 bytes | `JMP` (4Ch) and 2 bytes | `JMP` (7Eh) and 2 bytes | the address alone, 2 bytes | `JP` (37h) and 2 bytes |
| The data space built at compile time | at most 32 KB | at most 32 KB | at most 64 KB | at most 32 KB | at most 32 KB | at most 32 KB | at most 32 KB | at most 32 KB |

So a program needs no far pointers, segments or double-cell addresses: on every processor an address is a cell, `@` and `!` take it as it is, and address arithmetic is cell arithmetic. On the 8086, that cell is an offset in the data segment, and other words reach the rest of its megabyte with a segment and an offset ([4.f.2](04f-8086.md#4f2-segments-and-addresses)). A wider address changes four things.

**1. The numbers.** Everything that depends on the cell's width changes with it: the range of numbers, `-1 U.` (65535, 16777215 or 4294967295), `CELLS` and `CELL+`, the double cells, and where `D>S` throws −11. Characters are 8 bits everywhere. The compile-time evaluator computes at the target's width ([11.7](11-inside-the-compiler.md#117-the-compile-time-evaluator)), so a constant folds to the value the machine would compute: `$10000 1-` is −1 on the Z80 and 65535 on the eZ80.

**2. Addresses known when compiling.** The front end never knows where the program will be in memory. The address of a variable, a string or a word stays symbolic, a label and an offset such as `v_count+2`, through folding, the evaluator and the data space ([11.7](11-inside-the-compiler.md#117-the-compile-time-evaluator)). The assembler gives it its value, in the processor's width: `defw` on the Z80, `dw24` on the eZ80, `dc.l` on the 68000, `.word` on the LH5801 and the 6502, `fdb` on the 6809, `dw` on the 8086 and the HD61700. So the same program compiles for any load address: 0100h on the PC-G850VS, D1A87Fh on the TI-84 Plus CE. AMS loads a TI-92 Plus program anywhere: pkforth writes a relocation table with the program, and AMS adds the load address to every absolute address in the code ([8.f](08f-ti92p.md)). `PAD` and `TIB` are fixed addresses on most platforms, and labels in the program on `ti92p` and `pc1500`.

**3. Addresses written as numbers.** A machine's own addresses, such as a ROM variable or a port in memory, are plain numbers, and must fit in a cell: `$D00080 C@` reads TI-OS's flags on the eZ80, but on the Z80 the number wraps to 0080h. The 68000 ignores an address's top 8 bits, so `$FFFF01` and `$FFFFFF01` are the same byte; the addresses pkforth makes always have those bits clear.

**4. Alignment and byte order.**
- On the 68000, a cell, or anything of 16 bits, at an odd address is an address error, which stops the machine (m68ksim prints `exception 3`). The data of `CREATE`, `VARIABLE`, `VALUE` and `DEFER` starts at an even address. A program that computes a cell's address itself rounds it with `ALIGNED`. `C@` and `C!` work at any address.
- The byte order matters only when a program reads a cell's bytes one at a time, or builds a structure that the machine's ROM reads. `2!` and `2@` put the high cell first on every processor, as Forth 2012 says. A float in memory is the cells of a double ([6.3](06-float.md#63-how-a-float-is-laid-out)).

The data space that the compiler builds, with `,`, `ALLOT`, `CREATE` and the others, has at most 32 KB, or 64 KB on the 68000, whatever the processor can address: it is the program's data, written into its file. At run time, the program reaches the rest of memory through addresses written as numbers. The LH5801's second memory space, ME1, is reached only by the runtime routines that need it (the console of `--target lh5801`): `@` and `!` reach ME0.

**Writing a program for several processors.** Write `CELLS`, `CELL+` and `ALIGNED`, never 2. Keep the numbers within 16 bits, or test them on each processor. Keep the machine's own addresses in the platform's words ([8.a-1](08a-1-g850-words.md)) or in one place of the program.

## 4.3 How calls are compiled

A colon definition becomes a subroutine. A call is the processor's call instruction to the word's label (`w_NAME`), after the stack is put into its standard form. Nothing stays in the free registers across a call. A call that is the last thing in a word can become a jump ([10.5](10-processor-optimisations.md#105-calls-frames-and-tail-calls)).

`5 .` compiles to:

| Z80 | eZ80 | 68000 | LH5801 | 6502 | 6809 | 8086 | HD61700 |
|---|---|---|---|---|---|---|---|
| `push hl`<br>`ld hl,5`<br>`call w_dot` | `lea ix,ix-3`<br>`ld (ix+0),hl`<br>`ld hl,5`<br>`call w_dot` | `move.l d7,-(a6)`<br>`moveq #5,d7`<br>`jsr w_dot` | `LDA YH` / `SIN U`<br>`LDA YL` / `SIN U`<br>`LDI YH,0`<br>`LDI YL,5`<br>`SJP w_dot` | `dex`<br>`lda zr0` / `sta rt_dlo,x`<br>`lda zr0+1` / `sta rt_dhi,x`<br>`lda #5` / `sta zr0`<br>`lda #0` / `sta zr0+1`<br>`jsr w_dot` | `pshu d`<br>`ldd #5`<br>`jsr w_dot` | `dec si` / `dec si`<br>`mov [si],bx`<br>`mov bx,5`<br>`call w_dot` | `PHUW $1`<br>`LDW $0,5`<br>`CAL w_dot` |

The old TOS goes into memory, 5 becomes the TOS, and the word is called.

What a word does with its return address depends on where the data stack is:
- **eZ80, 68000, LH5801, 6502, 6809, 8086, HD61700:** the return address is on the return stack, out of the data's way. A word that has `>R` cells or `DO` loops reserves a **frame** for them below its return address (on the 6502, in memory at `zfp`; on the HD61700, only for those that its registers cannot hold), and gives it back before it returns. A word without them has no prologue and no epilogue.
- **Z80:** the return address lands on the data stack, above the data. The compiler sorts each word into a class, which decides how its return address is moved out of the way: from not at all, to the memory return stack ([4.a.3](04a-z80.md#4a3-how-calls-are-compiled)).

**Runtime routines** (`rt_mul`, `rt_type`, `rt_emit` and the others) take their arguments in registers, and are called without putting the stack into standard form. On the Z80, `'*' EMIT` is `ld a,42` / `call rt_emit`.

**Recursion.** The call-graph analysis finds the words that can be active twice at once: a word that calls itself, directly or through a cycle of words. It is conservative: a word that calls `EXECUTE`, `CATCH` or a `DEFER` is treated as possibly calling every word whose xt has been taken. On the Z80, the LH5801 and the 6502, a word that is not recursive keeps its `>R` cells and loop parameters (and, on the Z80, its return address) in **static cells** of its own; a recursive word keeps them in a frame.

**Inlining:** most small words are never called. Their body is copied in, and constants fold through them ([9.4](09-optimisations.md#94-inlining)).

## 4.4 Return stack, loop parameters

- **`>R` cells, and a `DO` loop's index and limit,** are cells of the running word:

  | | Z80 | eZ80 | 68000 | LH5801 | 6502 | 6809 | 8086 | HD61700 |
  |---|---|---|---|---|---|---|---|---|
  | In a word that is not recursive | static cells | a frame on SP | a frame on SP | static cells | static cells | a frame on S | a frame on SP | registers, then a frame on SS |
  | In a recursive word | a frame on the memory return stack `rt_rp` | a frame on SP | a frame on SP | a frame on S | a frame at `zfp` | a frame on S | a frame on SP | the same |
  | A loop's index in a register | BC, in an innermost loop | BC, in an innermost loop | D5, D4, D3: three nested loops | no | zi0, zi1, zi2, in the zero page: three nested loops | Y, in an innermost loop | DI, in an innermost loop | `$16` to `$29`: up to five cells of `>R` values, indexes and limits |

  A loop's index is in a register only in a loop whose body calls no word, but on the HD61700, whose words keep each other's registers ([10.6](10-processor-optimisations.md#106-side-by-side)).
- **Balance:** the return stack must balance inside each word. A `>R` without its `R>`, or an `R>` that takes a value pushed by the caller, is a compile error.

## 4.5 Execution tokens, DEFER, CATCH

- **xt:** an execution token is the address of the word's code. `EXECUTE` calls it: on the Z80 and the eZ80 through a routine of two instructions (`push de` / `ret`), on the 68000 with `jsr (a0)`, on the 6809 with `jsr ,x`, on the LH5801 and the 6502 through `rt_execute`, on the HD61700 too, on the 8086 with `call ax`. A word whose xt is taken keeps the normal calling convention, so any word can be executed this way.
- **DEFER** words are a jump in the data area: the processor's jump instruction, then the address of the action ([4.2](#42-cells-and-addresses)); on the 8086, the address alone, which a call goes through ([4.f.5](04f-8086.md#4f5-execution-tokens-defer-catch)). `IS` and `DEFER!` overwrite the address, and calling the DEFER runs the jump. An unset DEFER jumps to `UNDEF`, which raises THROW −256.
- **CATCH** keeps a frame on the return stack: the data stack pointer, with the whole data stack in memory, TOS included, and the previous handler (on the Z80, also the return address). `rt_handler` points to the newest frame. **THROW** with a non-zero code goes back to the newest frame and restores the stack pointers, with the code as the TOS. The data stack is the one `CATCH` left in memory, so the cells the xt changed keep their new values, as the Forth 2012 tests expect.
  - An uncaught THROW prints `ERROR n` and a new line, and leaves the program as at its end. (Forth850's prompt shows `<ERR-n>` instead, or `<BRK>` for −28.)
  - Codes −1 (`ABORT`), −2 (`ABORT"`) and −56 leave quietly, as in Forth850.

## 4.6 Output

`EMIT` is a runtime routine of each platform, `rt_emit` (`rt/CPU/targets/NAME/`), and `TYPE`, `.` and the other output words go through it. It takes the character in A (Z80, eZ80, LH5801, 6502), B (6809), AL (8086), `$0` (HD61700) or D0 (68000), and keeps the registers that can hold stack items: BC, DE and HL on the Z80, every register on the eZ80, the 68000 and the 6809, X, Y and U on the LH5801, every register and the zero page on the 6502, every register but AX and ES on the 8086, `$2` to `$11` and `$16` to `$29` on the HD61700. So `EMIT` is called without putting the stack into standard form ([10.2](10-processor-optimisations.md#102-the-virtual-stack)). What it does on each machine (a port, a ROM routine, a screen with a cursor) is the platform's: [8.1](08-platforms.md#81-what-differs-between-platforms) compares them, and each platform's page describes its console.

## 4.7 BREAK

On a platform with a BREAK key, every backward branch (`AGAIN`, `UNTIL`, `REPEAT`, `LOOP`, `+LOOP`) tests it, and `THROW`s −28 when it is pressed. `g850`, `c64` (RUN/STOP, [8.j.5](08j-c64.md#8j5-break)), `fx890p` and `z1gr` (BRK, [8.m.6](08m-fx890p.md#8m6-break)), `fx870p` and `vx4` (BRK, [8.o.6](08o-fx870p.md#8o6-break)) have one today; the break keys of the two calculators and of the PC-1500 are not tested yet. The test and its cost are in [8.a.6](08a-g850.md#8a6-break); where the code generator puts it, in [10.7](10-processor-optimisations.md#107-break-checks).

Code without loops pays nothing, and is not stopped by BREAK: unlike Forth850, which stops even a chain of calls with no loop in it. `--no-break` removes the tests. Uncaught, −28 prints `ERROR -28` and ends the program; a program can `CATCH` it to stop cleanly ([8.a.6](08a-g850.md#8a6-break) has an example).

## 4.8 Platforms

The code generator emits the processor's code. Everything that depends on the machine (the start-up and exit code, the BREAK test, `PAD` and `TIB`, `EMIT`, the machine's own runtime modules and words) is collected in one entry of the platform table in `src/platform.c`, chosen with `--target`. What depends on the processor (the cell, the byte order, the alignment, a DEFER's code, the back end) is one entry of the processor table in `src/cpu.c` ([11.16](11-inside-the-compiler.md#1116-extending-pkforth)). [Chapter 8](08-platforms.md) compares the platforms and has a page for each.

<a id="machine-words"></a>
**Machine words.** Some words exist only on the targets that have what they need: on the PC-G850VS, the words marked **(G)** in [chapter 8.a-1](08a-1-g850-words.md): the cursor, keyboard, screen, sound, graphics, file, serial-port and printer words, most of which call the ROM. A program that uses one does not compile for another target, and a machine word runs only in compiled code, never at compile time. How they are declared, and how to add one, is in [chapter 8](08-platforms.md#83-machine-words); how one is compiled, in [11.5](11-inside-the-compiler.md#machine-words-internals); what the ROM changes around them, in [8.a](08a-g850.md#8a7-machine-words-and-the-rom).
