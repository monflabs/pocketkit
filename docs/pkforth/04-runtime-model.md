# 4. Runtime model

pkforth compiles to native code for four processors: the Z80, the eZ80, the 68000 and the LH5801. They have different registers, cells and addresses, but the compiled program follows one model on all of them. This chapter describes that model and what changes with the processor. Each processor has its own page for the details:

| Page | Processor | Platforms (`--target`) |
|---|---|---|
| [4.a Z80](04a-z80.md) | Z80 | `g850` (PC-G850V, PC-G850VS), `z80` |
| [4.b eZ80](04b-ez80.md) | eZ80 in ADL mode | `ez80`, `ti84ce` (TI-84 Plus CE) |
| [4.c 68000](04c-m68k.md) | 68000 | `m68k`, `ti92p` (TI-92 Plus) |
| [4.d LH5801](04d-lh5801.md) | Sharp LH5801 | `lh5801`, `pc1500` (PC-1500, PC-1500A) |

The processor sets the cell size, the registers and the calling convention. The platform sets what depends on the machine: where the stacks are, how the program starts and ends, `EMIT` and the BREAK key ([4.8](#48-platforms)).

## 4.1 Registers and stacks

On every processor:
- **The top of the data stack (TOS) is in a register.** Most words take their operands there and leave their result there.
- **The rest of the data stack is in memory**, reached through a register that points to it.
- **The return stack is the processor's own call stack**, so a word is called with the processor's call instruction and returns with its return instruction. The Z80 is the exception: there the data stack has the processor's stack pointer, SP, and each word handles its return address ([4.a.2](04a-z80.md#4a2-why-sp-is-the-data-stack)).
- **Between calls, the code keeps more items in registers** than the TOS: the next items, constants, a comparison left in the flags ([chapter 12](12-processor-optimisations.md)). At a call, the stack is put back into its canonical form, the TOS in its register and the rest in memory, so any word can call any other.

| | Z80 | eZ80 | 68000 | LH5801 |
|---|---|---|---|---|
| TOS | HL | HL | D7 | Y |
| The rest of the data stack | at SP, growing down | at IX, growing down | at A6, growing down | at U, growing up |
| Return addresses | on SP, moved out of the way by each word that needs to ([4.a.3](04a-z80.md#4a3-how-calls-are-compiled)) | SP | SP (A7) | S |
| A word's `>R` cells and `DO` loops | fixed cells, or a frame on a memory return stack in a recursive word | a frame on SP | a frame on SP | fixed cells, or a frame on S in a recursive word |
| Free between words | DE, BC, A | DE, BC, A, IY | D0–D6, A0–A4 | A, X |
| Call, return | `call`, then `ret` or `jp (ix)` | `call`, `ret` | `jsr`, `rts` | `SJP`, `RTN` |

Floats, with the `--float` options of [chapter 6](06-float.md), are two or four cells on the data stack, or on a float stack in the program's data (`--float f32-stack`, `f64-stack`). `--float bcd`, on the PC-G850VS only, keeps BASIC's numbers on a float stack of their own ([10.2.10](platforms/g850-words.md#10210-basics-numbers)).

**Where the stacks are** is the platform's choice:

| Platform | Data stack | Return stack |
|---|---|---|
| `g850` | from the top of the USER area (the word at 7FFEh) | return addresses on the data stack; recursive words' frames on `rt_rp`, `--dstack` bytes below |
| `z80` | from FFFFh | the same as `g850`, from FFFFh |
| `ez80` | from E00000h | from F00000h |
| `ti84ce` | from D09466h: 25,200 bytes of TI-OS's scratch RAM | TI-OS's stack, 4 KB |
| `m68k` | from E00000h | from F00000h |
| `ti92p` | 1024 cells at the end of the program | AMS's stack |
| `lh5801` | from C000h, growing up | from EFFFh |
| `pc1500` | 64 cells at the end of the program | 192 bytes at the end of the program |

**At start-up**, the code at the load address saves the caller's stack pointer, sets up the stacks, keeps the empty data stack's pointer in `rt_sp0` (for `DEPTH` and `CLEAR`), does what the machine needs (clear the screen, set a font), and calls the entry word. **On exit** (the entry word returned, `BYE`, or an uncaught `THROW`) it puts the caller's stack pointer back, undoes what it changed for the machine, and returns to the caller: BASIC, the monitor, TI-OS or AMS. Each processor's page shows the start-up code; each platform's page has its memory map ([chapter 10](10-platforms.md)).

## 4.2 Cells and addresses

A cell is as wide as the processor's address registers, so **an address always fits in one cell**:

| | Z80 | eZ80 | 68000 | LH5801 |
|---|---|---|---|---|
| Cell | 16 bits | 24 bits | 32 bits | 16 bits |
| `1 CELLS` | 2 | 3 | 4 | 2 |
| Numbers | −32768 to 32767 | −8388608 to 8388607 | −2147483648 to 2147483647 | −32768 to 32767 |
| Double cell | 32 bits | 48 bits | 64 bits | 32 bits |
| Byte order of a cell | low byte first | low byte first | high byte first | high byte first |
| Cells aligned on (`ALIGN`, `ALIGNED`) | 1 | 1 | 2 | 1 |
| Address bits | 16 | 24 | 24, of a 32-bit address | 16, in two 64 KB spaces |
| Memory that `@`, `!`, `C@` and `C!` reach | 64 KB | 16 MB | 16 MB | the first space, ME0 |
| A `DEFER`'s code | `jp` (C3h) and 2 bytes | `jp` (C3h) and 3 bytes | `jmp` (4EF9h) and 4 bytes | `JMP` (BAh) and 2 bytes |
| The data space built at compile time | at most 32 KB | at most 32 KB | at most 64 KB | at most 32 KB |

So pkforth needs no far pointers, segments or double-cell addresses: on every processor an address is a cell, `@` and `!` take it as it is, and address arithmetic is cell arithmetic. A wider address changes four things.

**1. The numbers.** Everything that depends on the cell's width changes with it: the range of numbers, `-1 U.` (65535, 16777215 or 4294967295), `CELLS` and `CELL+`, the double cells, and where `D>S` throws −11. Characters are 8 bits everywhere. The compile-time evaluator computes at the target's width ([13.7](13-inside-the-compiler.md#137-the-compile-time-evaluator)), so a constant folds to the value the machine would compute: `$10000 1-` is −1 on the Z80 and 65535 on the eZ80.

**2. Addresses known when compiling.** The front end never knows where the program will be in memory. The address of a variable, a string or a word stays symbolic, a label and an offset such as `v_count+2`, through folding, the evaluator and the data space ([13.7](13-inside-the-compiler.md#137-the-compile-time-evaluator)). The assembler gives it its value, in the processor's width: `defw` on the Z80, `dw24` on the eZ80, `dc.l` on the 68000, `.word` on the LH5801. So the same program compiles for any load address: 0100h on the PC-G850VS, D1A87Fh on the TI-84 Plus CE. AMS loads a TI-92 Plus program anywhere: pkforth writes a relocation table with the program, and AMS adds the load address to every absolute address in the code ([10.8](platforms/ti92p.md)). `PAD` and `TIB` are fixed addresses on most platforms, and labels in the program on `ti92p` and `pc1500`.

**3. Addresses written as numbers.** A machine's own addresses, such as a ROM variable or a port in memory, are plain numbers, and must fit in a cell: `$D00080 C@` reads TI-OS's flags on the eZ80, but on the Z80 the number wraps to 0080h. The 68000 ignores an address's top 8 bits, so `$FFFF01` and `$FFFFFF01` are the same byte; the addresses pkforth makes always have those bits clear.

**4. Alignment and byte order.**
- On the 68000, a cell, or anything of 16 bits, at an odd address is an address error, which stops the machine (m68ksim prints `exception 3`). The data of `CREATE`, `VARIABLE`, `VALUE` and `DEFER` starts at an even address. A program that computes a cell's address itself rounds it with `ALIGNED`. `C@` and `C!` work at any address.
- The byte order matters only when a program reads a cell's bytes one at a time, or builds a structure that the machine's ROM reads. `2!` and `2@` put the high cell first on every processor, as Forth 2012 says. A float in memory is the cells of a double ([6.3](06-float.md#63-how-a-float-is-laid-out)).

The data space that the compiler builds, with `,`, `ALLOT`, `CREATE` and the others, has at most 32 KB, or 64 KB on the 68000, whatever the processor can address: it is the program's data, written into its file. At run time, the program reaches the rest of memory through addresses written as numbers. The LH5801's second memory space, ME1, is reached only by the runtime routines that need it (the console of `--target lh5801`): `@` and `!` reach ME0.

**Writing a program for several processors.** Write `CELLS`, `CELL+` and `ALIGNED`, never 2. Keep the numbers within 16 bits, or test them on each processor. Keep the machine's own addresses in the platform's words ([10.2](platforms/g850-words.md)) or in one place of the program.

## 4.3 How calls are compiled

A colon definition becomes a subroutine. A call is the processor's call instruction to the word's label (`w_NAME`), after the stack is put into its canonical form. Nothing stays in the free registers across a call. A call that is the last thing in a word becomes a jump ([12.5](12-processor-optimisations.md#125-calls-frames-and-tail-calls)).

`5 .` compiles to:

| Z80 | eZ80 | 68000 | LH5801 |
|---|---|---|---|
| `push hl`<br>`ld hl,5`<br>`call w_dot` | `lea ix,ix-3`<br>`ld (ix+0),hl`<br>`ld hl,5`<br>`call w_dot` | `move.l d7,-(a6)`<br>`moveq #5,d7`<br>`jsr w_dot` | `LDA YH` / `SIN U`<br>`LDA YL` / `SIN U`<br>`LDI YH,0`<br>`LDI YL,5`<br>`SJP w_dot` |

The old TOS goes into memory, 5 becomes the TOS, and the word is called.

What a word does with its return address depends on where the data stack is:
- **eZ80, 68000, LH5801:** the return address is on the return stack, out of the data's way. A word that has `>R` cells or `DO` loops reserves a **frame** for them below its return address, and gives it back before it returns. A word without them has no prologue and no epilogue.
- **Z80:** the return address lands on the data stack, above the data. The compiler sorts each word into a class, which decides how its return address is moved out of the way: from not at all, to the memory return stack ([4.a.3](04a-z80.md#4a3-how-calls-are-compiled)).

**Runtime routines** (`rt_mul`, `rt_type`, `rt_emit` and the others) take their arguments in registers, and are called without putting the stack into canonical form. On the Z80, `'*' EMIT` is `ld a,42` / `call rt_emit`.

**Recursion.** The call-graph analysis finds the words that can be active twice at once: a word that calls itself, directly or through a cycle of words. It is conservative: a word that calls `EXECUTE`, `CATCH` or a `DEFER` is treated as possibly calling every word whose xt has been taken. On the Z80 and the LH5801, a word that is not recursive keeps its return address (Z80) or its `>R` cells and loop parameters in fixed cells of its own; a recursive word keeps them in a frame.

**Inlining:** most small words are never called. Their body is copied in, and constants fold through them ([11.4](11-optimisations.md#114-inlining)).

## 4.4 Return stack, loop parameters

- **`>R` cells, and a `DO` loop's index and limit,** are cells of the running word:

  | | Z80 | eZ80 | 68000 | LH5801 |
  |---|---|---|---|---|
  | In a word that is not recursive | fixed cells | a frame on SP | a frame on SP | fixed cells |
  | In a recursive word | a frame on the memory return stack `rt_rp` | a frame on SP | a frame on SP | a frame on S |
  | A loop's index in a register | BC, in an innermost loop | BC, in an innermost loop | D5, D4, D3: three nested loops | no |

  A loop's index is in a register only in a loop whose body calls no word ([12.6](12-processor-optimisations.md#126-side-by-side)).
- **Balance:** the return stack must balance inside each word. A `>R` without its `R>`, or an `R>` that takes a value pushed by the caller, is a compile error.

## 4.5 Execution tokens, DEFER, CATCH

- **xt:** an execution token is the address of the word's code. `EXECUTE` calls it: on the Z80 and the eZ80 through a routine of two instructions (`push de` / `ret`), on the 68000 with `jsr (a0)`, on the LH5801 through `rt_execute`. A word whose xt is taken keeps the normal calling convention, so any word can be executed this way.
- **DEFER** words are a jump in the data area: the processor's jump instruction, then the address of the action ([4.2](#42-cells-and-addresses)). `IS` and `DEFER!` overwrite the address, and calling the DEFER runs the jump. An unset DEFER jumps to `UNDEF`, which raises THROW −256.
- **CATCH** keeps a frame on the return stack: the data stack pointer, with the whole data stack in memory, TOS included, and the previous handler (on the Z80, also the return address). `rt_handler` points to the newest frame. **THROW** with a non-zero code goes back to the newest frame, restores the stack pointers and reads the TOS back from memory. So the cells the xt changed keep their new values, as the Forth 2012 tests expect.
  - An uncaught THROW prints `ERROR n` and a new line, and leaves the program as at its end. (Forth850's prompt shows `<ERR-n>` instead, or `<BRK>` for −28.)
  - Codes −1 (`ABORT`), −2 (`ABORT"`) and −56 leave quietly, as in Forth850.

## 4.6 Output

`EMIT` is a runtime routine of each platform, and `TYPE`, `.` and the other output words go through it:

| Platform | `EMIT` |
|---|---|
| `g850` | Forth850's terminal output ([10.1](platforms/g850.md#screen-output)): an x/y cursor on the 24×6 screen; a lazy wrap (after column 23 is written, the cursor stays at the end of the line until the next character); scrolling at the bottom; the control codes BS, TAB, LF, VT, FF, CR and 28–31 (cursor right, left, up and down). `AT-XY`, `X!`, `Y!`, `X@` and `Y@` read and set the cursor |
| `z80`, `ez80` | the byte to I/O port 1 ([10.4](platforms/z80.md#console)) |
| `m68k` | the byte to FFFF01h |
| `lh5801` | the byte to F001h in ME1 |
| `ti84ce` | TI-OS's `PutC`, in the large font ([10.6](platforms/ti84ce.md#console)) |
| `ti92p` | AMS's `DrawChar`, in the 6×8 font, on 40 columns, with scrolling ([10.8](platforms/ti92p.md#console)) |
| `pc1500` | the ROM's `CHAR_OUT`, on the display's one line, waiting for a key when it is full ([10.10](platforms/pc1500.md#console)) |

On the plain machines, `CR` writes LF (0Ah) and `PAGE` a form feed (0Ch).

## 4.7 BREAK

On `--target g850`, every backward branch (`AGAIN`, `UNTIL`, `REPEAT`, `LOOP`, `+LOOP`) tests the BREAK key with three instructions:

```
        in      a, (1Fh)
        add     a, a
        call    c, rt_break      ; THROW -28
```

The test costs 6 bytes, and 25 T-states when BREAK is not pressed. Code without loops pays nothing, and is not stopped by BREAK: unlike Forth850, which stops even a chain of calls with no loop in it. The words of the prelude have the test in their loops too, so `.`, `U.`, `SPACES` and the other number-printing words also stop at BREAK; `TYPE` and `EMIT`, which are runtime routines, do not.

`--no-break` removes the tests. The other platforms have none yet: the plain machines have no BREAK key, and the break keys of the two calculators and of the PC-1500 are not tested yet. Uncaught, −28 prints `ERROR -28` and ends the program. A program can `CATCH` it to stop cleanly:

```forth
: SPIN  BEGIN AGAIN ;
: MAIN  ['] SPIN CATCH  -28 = IF ." STOPPED" THEN ;
```

On the PC-G850VS, BREAK makes `MAIN` print `STOPPED`. (Tested on rt850 with the BREAK key held.)

## 4.8 Platforms

The code generator emits the processor's code. Everything that depends on the machine (the start-up and exit code, the BREAK test, `PAD` and `TIB`, `EMIT`, the machine's own runtime modules and words) is collected in one entry of the platform table in `src/platform.c`, chosen with `--target`. What depends on the processor (the cell, the byte order, the alignment, a DEFER's code, the back end) is one entry of the processor table in `src/cpu.c` ([13.15](13-inside-the-compiler.md#1315-extending-pkforth)). [Chapter 10](10-platforms.md) compares the platforms and has a page for each.

<a id="machine-words"></a>
**Machine words.** Some words exist only on the targets that have what they need: on the PC-G850VS, the words marked **(G)** in [chapter 10.2](platforms/g850-words.md): the cursor, keyboard, screen, sound, graphics, file, serial-port and printer words, most of which call the ROM. A program that uses one does not compile for another target, and a machine word runs only in compiled code, never at compile time. How they are declared, and how to add one, is in [chapter 10](10-platforms.md#machine-words); how one is compiled, in [13.5](13-inside-the-compiler.md#machine-words-internals); what the ROM changes around them, in [10.1](platforms/g850.md#the-rom).
