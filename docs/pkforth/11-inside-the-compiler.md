# 11. Inside the compiler

This chapter is for those who want to change pkforth. It explains how the compiler is built: the stages a program goes through, the data structures they share, which file does what, and how to add a word, a runtime module, a machine or a processor. What the generated code looks like, and why, is in [chapter 4](04-runtime-model.md) (the runtime model), [chapter 9](09-optimisations.md) (the optimisations of the IR) and [chapter 10](10-processor-optimisations.md) (the code generators); this chapter links to them rather than repeating them.

pkforth is C99 with the standard library only: about 17,000 lines written by hand, plus one generated file (`src/embedded.c`). It builds with one command on any system ([11.14](#1114-building)).

## 11.1 The stages

```
source ──► front end ──────► IR ──► analyser ──► optimiser ──► analyser ──► back end ──► .asm ──► assembler ──► .bin .8xp .9xz
           lexer             one op    reachability   inlining      again       virtual stack            (with -o FILE.bin…)
           dictionary        list per  data areas     folding                   instruction selection
           outer interpreter word      recursion      peepholes                 asm peephole
           evaluator                   checks         dead code                 runtime linking
```

`main()` (`src/main.c`) runs them in this order:

1. **Options.** It reads the command line into the `Program` ([11.4](#114-the-program-representation)): the platform (`--target`), `--org`, the stack sizes (`--dstack`, `--rstack`, `--fstack`), the float format (`--float`), `--no-break`, `--size`, `--no-opt`, the comment mode, and `-I` directories for `INCLUDE`. Then it selects the platform's processor (`cpu_select()`, [11.3](#113-foundations)), which sets the cell size, and allocates the memory that depends on it (`compiler_start()`).
2. **Front end.** It compiles the prelude (the files of `lib/`, embedded in the program) with `c->in_prelude` set, then the user's file. Code outside definitions runs at once in the evaluator. Every definition becomes IR.
3. **Entry word.** It picks the word to run: `--entry`, else `MAIN`, else the last colon definition that is not from the prelude and not a `DOES>` body.
4. **`--run`** stops here: the evaluator runs the entry word on the host, printing to stdout. The tests use it to compare the evaluator with the compiled code.
5. **Analysis** (`analyze()`): what the entry word needs, the data areas, recursion, and the checks that need the whole program.
6. **Optimisation** (`optimize()`, unless `--no-opt` or there are errors), then **analysis again** on the optimised IR (`analyze_reset()`, then `analyze()`): words inlined everywhere are no longer reachable, and call counts and recursion are recomputed.
7. **`--dump-ir`** prints the IR of each reachable word to stderr.
8. **Back end** (the processor's `backend->generate()`: `target_z80`, `target_ez80`, `target_m68k`, `target_lh5801`, `target_6502`, `target_6809`, `target_8086` or `target_hd61700`): the assembly text. If it reports errors, nothing is written.
9. **Assembly**, when the output is `.bin`, `.prg`, `.com`, `.z1`, `.8xp` or `.9xz` (`assemble_and_write()` in `main.c`): the processor's assembler (`src/asm/`, [chapter 13](13-the-assembler.md)) makes the program's bytes, and the listing of `-l`; `pack.c` wraps them in a calculator's file, and `main.c` puts a `.prg`'s load address, or a `.z1`'s header, before them. With a `.asm` input, pkforth only assembles it.

A stage that finds an error reports it and keeps going, so that one run shows as many errors as it can; `main()` then stops before the next stage ([11.15](#1115-errors)).

## 11.2 Where things are

| Path | What it is |
|---|---|
| `src/main.c` | the driver: options and stages ([11.1](#111-the-stages)) |
| `src/util.c`, `util.h` | memory that aborts on failure, growable arrays (`VEC`), string buffers (`Buf`), diagnostics, case-insensitive hashing, the source texts kept for comments |
| `src/cpu.c`, `cpu.h` | the processors: cell width, byte order, alignment, data-space size, the code of a `DEFER`, and the back end; the test CPUs `eval24` and `eval32` ([11.3](#113-foundations)) |
| `src/cell.h` | the target's integer types: `cell` and `dcell`, as wide as the processor says, the same on every host ([11.3](#113-foundations)) |
| `src/version.h` | the version string |
| `src/front/lexer.c`, `lexer.h` | source texts, words and delimited text, locations, number syntax |
| `src/front/source.c`, `source.h` | where `INCLUDE` finds a file, and reading it: paths, and the URL protocols, in a table (`file://`; `http://` and `https://` through the `curl` command) |
| `src/front/compile.c`, `compile.h` | the dictionary, the outer interpreter, compiling to IR, control flow, defining words, the compiler words (`SPECIAL_LIST`) |
| `src/front/eval.c` | the compile-time evaluator |
| `src/ir/ir.h`, `ir.c` | the program representation: `Program`, `Word`, `Def`, `Ir`, `Value`, `Sym` |
| `src/ir/prims.h` | the primitive table (`PRIM_LIST`) and the machine words (`MACHINE_LIST`) |
| `src/analyze/callgraph.c` | reachability, data areas, xt bodies, program-wide checks, recursion |
| `src/analyze/stackfx.c` | the data-stack effect of each word |
| `src/analyze/opt.c` | the IR optimiser |
| `src/target.h` | the back-end interface, and the embedded files |
| `src/gen/gen.h` | what every back end shares ([11.11](#1111-the-shared-generator)) |
| `src/gen/output.c` | the assembly text: instruction and label lines, labels from Forth names, source comments, lines for the peephole passes, data and strings |
| `src/gen/runtime.c` | the runtime library, linked routine by routine |
| `src/gen/loops.c` | analyses of the IR for a back end: flags, loops that can run on an address, what a loop body does with the stack, how long a `>R` value is held; the order of a word's code |
| `src/gen/vstack.c` | the items of the virtual stack |
| `src/gen/vgen.c` | the engine of the optimising generator: the virtual stack's moves, the stack layouts at labels, folding, the stack operations, the walk over a word's IR; the processor's instructions come from its `VOps` |
| `src/z80/z80_gen.c` | the Z80 back end: its runtime model, a word's cells, prologue and epilogue, word classes, word assembly, the program's start code |
| `src/z80/z80_prim.c` | the generic code of each primitive (`gen_prim()`), for the canonical stack |
| `src/z80/z80_vstack.c` | the virtual stack in HL, DE and BC: the Z80's operations for the engine (`z80_vops`), and `pair_hl()` |
| `src/z80/z80_arith.c` | arithmetic, logic and comparisons specialised for constants and registers (`v_add()`, `v_compare()`, `v_star()`, `v_div()`...) |
| `src/z80/z80_mem.c` | memory and output specialised the same way (`v_fetch()`, `v_store()`, `v_emit()`...) |
| `src/z80/z80_ir.c` | the IR ops the engine leaves to the back end (`z80_ir()`): primitives, with the choice of their specialised code (`v_prim()`), DO loops in BC, `I`, `>R`, `R@`, `R>`; tail calls |
| `src/z80/z80.h` | what the Z80 back end's files share: `G`, the generator's state |
| `src/z80/z80_peep.c` | the passes over a word's Z80 assembly: peephole, redundant loads, `djnz`, `jr`, T-states |
| `src/ez80/ez80_gen.c` | the eZ80 back end, ADL mode, on the engine ([10.b](10b-ez80.md)): its runtime model, its operations for the engine (`ez80_vops`), the IR ops that are its own (DO loops, with the index of an innermost one in BC), the peephole pass, words and the program |
| `src/ez80/ez80_opt.c` | the eZ80's specialised code of the primitives, on the virtual stack |
| `src/ez80/ez80_prim.c` | the eZ80's generic code of each primitive (`gen_prim()`), for the canonical stack |
| `src/ez80/ez80_peep.c` | the passes over a word's finished lines: IX moved less often, values kept on SP, `jr` and `djnz` |
| `src/ez80/ez80.h` | what the eZ80 back end's files share: `E`, the generator's state |
| `src/m68k/m68k_gen.c` | the 68000 back end, on the engine ([10.c](10c-m68k.md)): its runtime model, its operations for the engine (`m68k_vops`), the IR ops that are its own (DO loops, with their index in a register when the body makes no call), words and the program |
| `src/m68k/m68k_opt.c` | the 68000's specialised code of the primitives, on the virtual stack |
| `src/m68k/m68k_prim.c` | the 68000's generic code of each primitive (`gen_prim()`), for the canonical stack |
| `src/m68k/m68k.h` | what the 68000 back end's files share: `M`, the generator's state |
| `src/lh5801/lh5801_gen.c` | the LH5801 back end, on the engine ([10.d](10d-lh5801.md)): its runtime model, its operations for the engine (`lh_vops`), the IR ops that are its own (DO loops), words and the program |
| `src/lh5801/lh5801_opt.c` | the LH5801's specialised code of the primitives, on the virtual stack |
| `src/lh5801/lh5801_prim.c` | the LH5801's generic code of each primitive (`gen_prim()`), for the canonical stack: most words are runtime calls |
| `src/lh5801/lh5801_peep.c` | the LH5801's peephole passes |
| `src/lh5801/lh5801.h` | what the LH5801 back end's files share: `L`, the generator's state |
| `src/m6502/m6502_gen.c` | the 6502 back end, on the engine ([10.e](10e-6502.md)): its runtime model and zero page, its operations for the engine (`s_vops`), the IR ops that are its own (DO loops, with their index in the zero page when the body makes no call), the peephole passes, words and the program |
| `src/m6502/m6502_opt.c` | the 6502's specialised code of the primitives, on the virtual stack |
| `src/m6502/m6502_prim.c` | the 6502's generic code of each primitive (`gen_prim()`), for the canonical stack |
| `src/m6502/m6502.h` | what the 6502 back end's files share: `S`, the generator's state |
| `src/i86/i86_gen.c` | the back end of the 8086 family, on the engine ([10.f](10f-8086.md)): its runtime model, its operations for the engine (`i86_vops`), the IR ops that are its own (DO loops, with the index of an innermost one in DI), words and the program |
| `src/i86/i86_opt.c` | the 8086's specialised code of the primitives, on the virtual stack |
| `src/i86/i86_prim.c` | the 8086's generic code of each primitive (`gen_prim()`), for the canonical stack |
| `src/i86/i86_peep.c` | the 8086's peephole passes |
| `src/i86/i86.h` | what the 8086 back end's files share: `I`, the generator's state |
| `src/hd61700/hd61700_gen.c` | the HD61700 back end, on the engine ([10.g](10g-hd61700.md)): its runtime model, its operations for the engine (`h_vops`), the places of the `>R` cells and loop parameters, the IR ops that are its own, words and the program |
| `src/hd61700/hd61700_prim.c` | the HD61700's code of the primitives, on the virtual stack |
| `src/hd61700/hd61700_peep.c` | the HD61700's peephole passes, and the constants of loops kept in registers |
| `src/hd61700/hd61700.h` | what the HD61700 back end's files share: `H`, the generator's state |
| `src/m6809/m6809_gen.c` | the 6809 back end, on the engine ([10.h](10h-6809.md)): its runtime model, its operations for the engine (`m6809_vops`), the IR ops that are its own, words, each compiled in several ways, and the program |
| `src/m6809/m6809_opt.c` | the 6809's specialised code of the primitives, on the virtual stack |
| `src/m6809/m6809_prim.c` | the 6809's generic code of each primitive (`gen_prim()`), for the canonical stack |
| `src/m6809/m6809_peep.c` | the 6809's peephole passes, and the cost of a word's code |
| `src/m6809/m6809.h` | what the 6809 back end's files share: `N`, the generator's state |
| `src/asm/asm.c`, `asm.h` | the assembler's engine: passes, expressions, directives in Zilog's, Motorola's, TASM's, NASM's and HD61's syntax, sections, listings, relocations ([chapter 13](13-the-assembler.md)) |
| `src/asm/z80asm.c`, `m68kasm.c`, `lh5801asm.c`, `m6502asm.c`, `i86asm.c`, `hd61700asm.c`, `m6809asm.c` | each processor's instructions: the Z80 and the eZ80, the 68000, the LH5801, the 6502, the 8086 and the 80186, the HD61700, the 6809 |
| `src/asm/pack.c`, `pack.h` | the program files of some machines: `.8xp` (TI-84 Plus CE), `.9xz` (TI-92 Plus), `.bas` and `.pbf` (Casio FX-870P and VX-4) |
| `src/platform.c`, `platform.h` | the machines (`--target`), their processor, and which runtime routines each one provides |
| `src/fmath.c`, `fmath.h` | floating point at compile time: IEEE 754 single precision in C ([11.8](#118-floating-point-at-compile-time)) |
| `src/embedded.c`, `embedded.c.files` | generated by `tools/embed.c`: the runtime modules and the preludes, as C arrays by folder, and the list of files it was made from |
| `rt/<cpu>/*.asm` | runtime modules shared by all the machines of a processor (`rt/z80/`, `rt/ez80/`, `rt/m68k/`, `rt/lh5801/`, `rt/6502/`, `rt/8086/`, `rt/hd61700/`, `rt/6809/`) |
| `rt/<cpu>/targets/<name>/*.asm` | a machine's own modules: its console (`rt_emit`) for each one; for `g850`, also the cursor, BREAK, and the machine words of [chapter 8.a-1](08a-1-g850-words.md); for `ti92p` and `pc1500`, also the stacks and buffers inside the program (`data.asm`); for `6502` and `c64`, the data stack's two arrays (`data.asm`); for `c64`, also BREAK and BASIC's zero page saved and given back; for `dos`, `fx890p` and `fx870p`, also the cursor and the keyboard, and for the last two BRK and `POINT` |
| `lib/prelude.fs` | the words written in Forth ([3.3](03-how-a-program-is-compiled.md#33-the-prelude)) |
| `lib/float/*.fs` | the float words of the other formats ([11.6](#116-the-front-end)): `f64.fs`, `f64-ops.fs` and `f64-words.fs` (`--float f64`; the 68000 loads no `f64-ops.fs`), `float-stack.fs`, `float-stack-f32.fs` and `float-stack-f64.fs` (the float stack of `f32-stack` and `f64-stack`) |
| `rt/<cpu>/playground/keys.asm`, `lib/playground/prelude.fs` | the input words of a plain machine, with `--playground` only ([8.4](08-platforms.md#a-keyboard-for-the-plain-machines)) |
| `lib/targets/<name>/prelude.fs` | a machine's own words written in Forth (`g850`: `KEY`, `EDIT`, `ACCEPT`, the graphics, file and serial words built on its machine words; `dos`, `fx890p` and `fx870p`: `KEY` and `ACCEPT`, and on the last two the graphics and the time); `bcd.fs` in the folders `g850` and `pc1500`, the machine's part of the float words of `--float bcd` (the form of BASIC's numbers, `STR$`…; the common part is `lib/float/bcd.fs`), compiled only with that option, and `pc1500/bcdfn.fs`, the functions that the PC-1500's ROM does not have |
| `tools/embed.c` | build tool: text files to C arrays |
| `tools/z80sim.c` | the plain Z80 machine the tests run on, with its Z80 core ([8.b](08b-z80.md#8b7-testing)) |
| `tools/ez80sim.c` | the plain eZ80 machine, and the TI-84 Plus CE's stand-ins ([8.c](08c-ez80.md#8c7-testing)) |
| `tools/m68ksim.c`, `m68ksim_conf.h` | the plain 68000 machine, and the TI-92 Plus's loader and stand-ins ([8.e](08e-m68k.md#8e7-testing)), around Musashi (`tools/ext/musashi/`, MIT licence, unchanged) |
| `tools/lh5801sim.cpp` | the plain LH5801 machine, and the PC-1500's stand-ins ([8.g](08g-lh5801.md#8g7-testing)), around MAME's LH5801 core (`tools/ext/mame-lh5801/`, BSD-3-Clause, unchanged) |
| `tools/m6502sim.c` | the plain 6502 machine, with its NMOS 6502 core, and the Commodore 64's stand-ins ([8.i](08i-6502.md#8i7-testing)) |
| `tools/m6809core.h`, `tools/m6809sim.c` | the 6809, and the plain 6809 machine ([8.p](08p-6809.md#8p7-testing)) |
| `tools/i86core.h` | the 8086 and the 80186, for the two emulators that follow |
| `tools/i86sim.c` | the plain 8086 machine, and DOS's stand-ins ([8.k](08k-8086.md#8k7-testing)) |
| `tools/z1sim.c` | Casio's FX-890P, Z-1 and Z-1GR, which run their own ROM ([8.m](08m-fx890p.md#8m8-testing)) |
| `tools/hd61700core.h` | the HD61700, for the two emulators that follow |
| `tools/hd61700sim.c` | the plain HD61700 machine ([8.n](08n-hd61700.md#8n7-testing)) |
| `tools/vxsim.c` | Casio's FX-870P and VX-4, which run their own ROM ([8.o](08o-fx870p.md#8o8-testing)) |
| `tools/vxload.bas`, `vxload.asm`, `mkvxload.py` | the loader of `.pbf` files for these two, its machine code, and the script that makes the first from the second |
| `tools/ext/` | the emulator cores pkforth did not write: Musashi and MAME's LH5801 |
| `Makefile`, `build.py` | the build, with make or with Python only ([11.14](#1114-building)) |
| `check.py`, `tests/` | the tests ([chapter 12](12-testing-the-compiler.md)) |
| `release.py`, `RELEASING.md`, `CHANGES.md` | making a release, and the changes of each version |

## 11.3 Foundations

- **Diagnostics** (`util.h`). Every error has a `Loc`: file, line and column.
  - `diag_error()` prints `file:line:col: error: …`, counts the error in `g_errors` and returns, so the compiler goes on and can report more. After 20 errors it stops.
  - `diag_fatal()` prints and exits at once. It is used where going on makes no sense: an error inside the evaluator, a source that cannot be read, an internal limit.
  - `diag_warn()` prints a warning.
- **Arrays.** `VEC(T)` is a struct `{ T *a; int n, cap; }`, and `VEC_PUSH` grows it by doubling. Memory is mostly not freed: the compiler is a short-lived program.
- **Processors.** A `Cpu` (`src/cpu.h`) is what the front end, the evaluator and the optimiser need to know about the processor:

  | Field | What it is | Z80 | eZ80 | 68000 | LH5801 | 6502 | 6809 | 8086 | HD61700 |
  |---|---|---|---|---|---|---|---|---|---|
  | `cell_bits` | the width of a cell; a double cell is twice that | 16 | 24 | 32 | 16 | 16 | 16 | 16 | 16 |
  | `big_endian` | the byte order of a cell in memory | no | no | yes | yes | no | yes | no | no |
  | `align` | the alignment of cells: `ALIGN`, `ALIGNED`, and the address of a `CREATE`, `VARIABLE`, `VALUE` or `DEFER` | 1 | 1 | 2 | 1 | 1 | 1 | 1 | 1 |
  | `data_max` | the largest data space, in bytes | 8000h | 8000h | 10000h | 8000h | 8000h | 8000h | 8000h | 8000h |
  | `defer_op` | the code of a `DEFER` before the address of its action (its xt points to the code) | `jp` (C3h) | `jp` (C3h) | `jmp` (4EF9h) | `JMP` (BAh) | `JMP` (4Ch) | `JMP` (7Eh) | none: the address alone | `JP` (37h) |
  | `backend` | the back end that writes the assembly | `target_z80` | `target_ez80` | `target_m68k` | `target_lh5801` | `target_6502` | `target_6809` | `target_8086` | `target_hd61700` |

  Each platform names its `Cpu`; `main()` calls `cpu_select()` once the options are read. `cpus[]` lists them, with two test CPUs that have no back end: `eval24` (24-bit cells, low byte first, as an eZ80 in ADL mode) and `eval32` (32-bit cells, high byte first, aligned on 2, as a 68000). `--run --cpu NAME` runs a program in the evaluator with their cells ([12.3](12-testing-the-compiler.md#123-other-cell-widths)). A family of processors that share a back end and a runtime has a `Cpu` for each level of its instructions (`cpu_8086` and `cpu_80186`: the fields `family` and `level`). The Z80, the eZ80, the 68000, the LH5801, the 6502, the 6809, the 8086 family and the HD61700 have back ends; the rest of the compiler reads the cell size, byte order and alignment from the selected `Cpu` and never assumes 16 bits. An IEEE float is cut into pieces of 16 bits, one per cell, whatever the cell width: two cells in single precision, four in double precision ([6.3](06-float.md#63-how-a-float-is-laid-out)).
- **Cells.** All arithmetic on the target's values goes through `cell_of()` and `dcell_of()` (`cell.h`), which wrap a value to the selected processor's cell width (and twice that for a double) without relying on implementation-defined C conversions; `ucell_of()` and `udcell_of()` give the same bits unsigned. A cell is held in an `int32_t` and a double in an `int64_t`, wide enough for 32-bit cells; arithmetic that could overflow is done in 64 bits, or on unsigned values for doubles. `cell_get()` and `cell_put()` read and write a cell in the processor's byte order. The types come from `<stdint.h>`, never from `short`, `int`, `long` or plain `char`, whose sizes and signedness differ between hosts. `cell.h` stops the build on a host that breaks the remaining assumptions (8-bit bytes, an `int` of at least 32 bits, two's complement, arithmetic right shift), and `tests/portable.py` checks that the output does not depend on the C compiler.
- **Source texts.** `lex_push_text()` registers every source with `src_register()`, so the back end can copy source lines into the comments of the output (`src_line()`, `src_line_raw()`).

## 11.4 The program representation

Everything the stages share is in `src/ir/ir.h`.

**`Program`** is the whole program:

- `words`: every word ever defined, in order, including the primitives and the compiler words;
- `entry`: the word to run;
- the data space built at compile time: `dmem` (twice the processor's `data_max`), `dsize` (how much is used), and `dreloc`, which holds, for each byte offset, the symbol of an address stored there, or NULL ([11.7](#117-the-compile-time-evaluator));
- `dsym`, the symbol of the data space (`forth_data`), and `syms`, every symbol;
- the options: `opt`, `brk_mode` (0: no BREAK checks; 1: on backward branches; 2, also on calls, is planned and not used yet), `opt_size`, `comments`, `org`, `dstack`, `rstack`, `fmode` (the float format of `--float`: `FM_F32`, `FM_F32S`, `FM_F64`, `FM_F64S`, `FM_BCD`; `FMODE_CELLS()` gives the cells of an IEEE float, 2 or 4, and `FMODE_STACK()` whether it is on a float stack), `fstack` (the numbers on its float stack), and `plat`, the platform.

**`Word`** is one dictionary entry:

| `kind` | What it is | Fields used |
|---|---|---|
| `W_PRIM` | a primitive | `prim` |
| `W_COLON` | a colon definition, or the hidden `name~does` word of a `DOES>` part | `def` |
| `W_CONST`, `W_2CONST` | `CONSTANT`, `2CONSTANT` | `val`, `val2` |
| `W_CREATE` | `VARIABLE`, `2VARIABLE`, `CREATE`, `BUFFER:` | `val` = its data address, `does` = its `DOES>` word or NULL |
| `W_VALUE`, `W_2VALUE` | `VALUE`, `2VALUE` | `val` = the address of its cells |
| `W_DEFER` | `DEFER` | `val` = the address of its stub: the processor's jump, then the action's address |
| `W_SPECIAL` | a compiler word handled by the front end (`IF`, `:`, `CREATE`…), or an interpreter word that pkforth refuses | `special` |

Other fields: `immediate`, `from_prelude` and `loc`, then what the later stages fill in:
- `label`: the assembly label;
- `reachable`;
- `xt_taken`: the word is used through `'`, `[']`, `IS`…, so it must exist as a callable word;
- `recursive`: it is part of a cycle in the call graph;
- `ncalls`: its static call sites;
- the Tarjan fields;
- the stack-effect fields `fx_*` ([11.9](#119-the-analyser)).

**`Def`** is the body of a colon definition: a list of `Ir`, plus:
- `nlabels`: labels are numbered 0 to `nlabels`-1;
- `nslots`: the return-stack cells used by `>R`;
- `nloops`;
- `rsplit`: the branches of an `IF` do their own `R>` or `>R`.

**`Ir`** is one operation. It has `op`, three integers `a`, `b`, `c`, a `Value v`, a `Word *w` and its `loc`. It also has `ecol`, the last source column folded into it, used for comments. Structured control flow is already resolved into labels and branches, except DO loops: they keep their own operations, so that the back end can choose where to keep the index.

| Op | Meaning |
|---|---|
| `I_LIT` | push `v` |
| `I_PRIM` | primitive `a` |
| `I_CALL` | call word `w` |
| `I_LABEL` | label `a` |
| `I_BRANCH` | jump to label `a` |
| `I_0BRANCH` | pop a flag; jump to label `a` if it is 0 |
| `I_DO` | loop `a` starts: `( limit index -- )`; `b` = 1 for `?DO`; `c` = its exit label |
| `I_LOOP`, `I_PLOOP` | `LOOP` or `+LOOP` of loop `a`: back to label `b`, exit label `c` |
| `I_LEAVE`, `I_UNLOOP` | leave or discard loop `a` |
| `I_LOOPI` | push the index of loop `a` (`I`, `J`, `K`) |
| `I_RPUSH`, `I_RPOP`, `I_RFETCH` | `>R`, `R>`, `R@` on return slot `a` |
| `I_SLIT` | push string `v` and its length `b` |
| `I_EXIT` | return |
| `I_BREAK` | a BREAK-key check point |
| `I_NOP` | nothing (removed by the optimiser) |
| `I_DOES`, `I_COMPILE`, `I_COMPLIT`, `I_SPECIAL` | compile time only: the rest is the `DOES>` part of `w`; compile a reference to `w`; compile the top of the stack as a literal; run compiler word `a` |

The last four exist only in words that run at compile time (defining words, `IMMEDIATE` words). A reachable word that contains one is an error ([11.9](#119-the-analyser)).

**`Value`** is a cell: `{ n, sym }`. With `sym` NULL it is the number `n`; otherwise it is the address `sym + n`, which only the assembler resolves. This is how a compile-time address (a variable, a string, an xt) stays relocatable through folding, the evaluator and the data space.

**`Sym`** is a link-time name:

| Kind | What it names | Label in the output |
|---|---|---|
| `SYM_DATA` | the data space (one symbol, `dsym`) | the label of the area that holds the offset ([11.11](#1111-the-shared-generator)) |
| `SYM_WORD` | the xt of a word (`sym_word()`, one per word) | `w_…` |
| `SYM_STR` | a string literal (`sym_str()`) | `s_…` |
| `SYM_RT` | a named runtime cell or routine (`sym_rt()`, e.g. `rt_base`) | its name |

Each symbol has a `used` flag, set by the analyser, so that only what the program uses is emitted.

## 11.5 The primitive table

`src/ir/prims.h` defines every primitive once, in the X-macro `PRIM_LIST`:

```c
PRIM(id, "NAME", in, out, flags)
```

- `id` becomes the enum value `P_id`;
- `in` and `out` are the data-stack cells it consumes and produces, -1 when it varies (`PICK`, `?DUP`, `EXECUTE`…);
- `flags`:

| Flag | Value | Meaning |
|---|---|---|
| `PF_COMPILE_OK` | 1 | the evaluator can run it, outside definitions |
| `PF_RSTACK` | 2 | it touches the return stack: the front end turns it into slot operations ([11.6](#116-the-front-end)) |
| `PF_HOSTONLY` | 4 | compile-time data space (`HERE`, `ALLOT`, `,`): not in compiled code |
| `PF_MACHINE` | 8 | a machine word: only the targets that have its routine have it |
| `PF_THROWS` | 16 | it can throw: the analyser does not give its callers the class keep ([4.a.3](04a-z80.md#4a3-how-calls-are-compiled)) |

The same table feeds four parts of the compiler:
- the names, to the dictionary;
- the stack effects, to the analyser and the optimiser;
- the cases of the evaluator's `eval_prim()`;
- the cases of the back end's code generation.

Words that are easier to write in Forth go in `lib/prelude.fs` instead and are compiled like user words.

<a id="machine-words-internals"></a>
**Machine words.** `MACHINE_LIST`, in the same file, names the runtime routine each machine word needs, in one of two forms:

```c
#define MACHINE_LIST \
 NEED(ATXY, "rt_xy") NEED(XSTORE, "rt_xy") ... \
 MCALL(KEYQ, "rt_keyq") MCALL(GETKEY, "rt_getkey") ... MCALL(GLINE, "rt_g_line") ...
```

- **`NEED`**: the back end has the word's own code in `gen_prim()` (the cursor words, which read and write the cursor cells directly).
- **`MCALL`**: the back end emits one fixed calling convention, so the word needs no C at all. The Z80, eZ80 and 8086 back ends have it (`z80_prim.c`, `ez80_prim.c`, `i86_prim.c`). On the 8086, the arguments are in BX (1), CX, BX (2) or DX, CX, BX (3), the top of the stack last, and the result in BX; the routine keeps SI and BP. On the Z80 and the eZ80: The arguments are in HL (1); DE, HL (2); or BC, DE, HL (3), the top of the stack last. The results are in HL (1), or DE then HL (2). With no argument the old top of stack is pushed first, and with no result it is popped after. The routine keeps IX and SP balanced; everything else is free. So the Z80's `gen_prim()` emits `pop de` and `pop bc` as needed, the `call`, then `pop hl` or `push de`. Words with more than 3 cells of arguments (`LINE`, `EDIT`, the file words) are written in Forth, in the target's prelude, on top of `MCALL` words of at most 3.

`prim_needs(p)` (`ir.c`) returns the routine's name, or NULL; `prim_mcall(p)` is true for the `MCALL` form. A target has the word when one of its own modules provides the routine; `platform_provides()` reads the `;! provides:` lines of the platform's modules, `platform_rt()` ([11.13](#1113-platforms-and-runtime-modules)). There are two checks:

- **In the analyser**, as it walks the reachable code ([11.9](#119-the-analyser)). On a target without the routine, the error is `X! is only available with --target g850`, at the use, or at the `[']` that took the word's xt. `platforms_providing()` builds the list of targets for the message. A definition that is never used is not checked, because it is not compiled.
- **In the evaluator.** A machine word outside a definition is an error. On a target that lacks the routine the message is the same as above; on one that has it, the message says the word "runs only in compiled code".

The back end then generates the word's code without checking anything. [4.8](04-runtime-model.md#machine-words) describes the user's view.

## 11.6 The front end

**Lexer** (`src/front/lexer.c`).
- Sources are a stack of `Src` (name, text, position, line, column). `INCLUDE` pushes one, and the end of a source pops back to the file that included it.
- `lex_word()` returns the next blank-delimited word with its `Loc`. `lex_parse()` returns the text up to a delimiter, after the one blank that ended the previous word (for `."`, `S"`, `(`, `CHAR`…).
- The lexer does not change case: the dictionary compares names without case.
- `parse_number()` reads Forth850's integer syntax: an optional `-`, the prefixes `$` `#` `%`, character literals `'c'`, and a `.` anywhere for a double. Floats are read by `fmath_atof()`, or `fmath_atod()` with `--float f64` and `f64-stack` ([11.8](#118-floating-point-at-compile-time)).

**Dictionary** (`compile.c`).
- `word_new()` appends to `Program.words` and links the word at the head of one of 4096 hash chains (`str_hash_ci()`, case-insensitive FNV-1a), so `dict_find()` finds the newest word of a name.
- The word being defined is hidden until `;`.
- `compiler_init()` registers:
  - a `W_PRIM` for each entry of `PRIM_LIST`;
  - a `W_SPECIAL` for each compiler word of `SPECIAL_LIST` (`compile.h`), with its `IMMEDIATE` flag;
  - about 40 interpreter words that pkforth refuses (`FIND`, `WORDS`, `STATE`, `:NONAME`, `MARKER`…), as `S_UNSUPPORTED`.

**Outer interpreter.** `compile_source()` reads words until the end of the input:

- a compiler word runs (`special_run()`) when interpreting or when it is immediate; otherwise it is compiled;
- another word runs in the evaluator (`eval_word()`) when interpreting or when it is `IMMEDIATE`; otherwise `compile_ref()` compiles a reference to it;
- anything else goes to `do_number()`: an integer in the current `BASE`, else a float (always decimal) in the format of `--float`, else "undefined word".

**Compiling a reference** (`compile_ref()`) depends on the kind of word:

| Kind | Compiled as |
|---|---|
| constant | `I_LIT` |
| `VALUE` | `LIT addr @` |
| `CREATE` word | `LIT addr`, plus a call to its `DOES>` word if it has one |
| colon definition, `DEFER` | `I_CALL` |
| primitive | through `compile_prim()` |
| refused interpreter word | an error |

**Return stack.** `>R` and its relatives do not touch a real stack at this stage.
- `rpush()` gives each `>R` the next slot number of the definition (`I_RPUSH a`). `R>` and `R@` use the newest one, and `nslots` keeps the highest number used.
- `compile_prim()` expands `RDROP`, `DUP>R`, `2>R`, `2R>` and `2R@` into slot operations.
- `R>` or `R@` with nothing pushed in the same definition is an error.
- Where the slots end up (BC, a fixed cell, or a frame) is the back end's choice ([10.a](10a-z80.md)).

**Control flow.** A control-flow stack (`cf[]`, `cf_push()`/`cf_pop()`) holds the open structures: an origin (`IF`, `AHEAD`, `WHILE`, `OF`), a destination (`BEGIN`), a DO loop, or a `CASE`. Each entry records its label, the return-stack depth, and whether the path that reaches it is dead (after `EXIT`).
- At `THEN`, `ELSE` or `REPEAT` the depths of the paths that meet must match, unless one is dead. When the branches of an `IF` do their own `R>`, `rsplit` is set.
- With BREAK checks on, `emit_break()` puts an `I_BREAK` on each backward branch: `UNTIL` (only on the path that loops), `AGAIN`, `REPEAT`, `LOOP` and `+LOOP`.
- `OF` compiles `OVER = 0BRANCH DROP`.

**Loops.** `DO` and `?DO` take the next loop number (`nloops`) and two labels, start and exit. `I`, `J`, `K`, `LEAVE` and `UNLOOP` find their loop from the control-flow stack, skipping the loops discarded by `UNLOOP` since the last label.

**Defining words** (`special_run()`):

- `:` creates a `W_COLON` word and starts a `Def`. `;` checks that every structure is closed and the return stack balanced, and ends it with `I_EXIT`.
- `VARIABLE`, `2VARIABLE`, `CREATE` and `BUFFER:` make a `W_CREATE` word whose value is the data-space address `dsym + HERE`, and allot a cell, two cells, 0 or n bytes.
- `VALUE` and `2VALUE` store their initial value in the data space.
- `DEFER` lays down a stub: the processor's jump (`Cpu.defer_op`: `jp`, C3h, on the Z80) followed by the xt of `UNDEF`. `IS`, `ACTION-OF`, `DEFER!` and `DEFER@` address the xt after the jump's opcode: at stub + 1, or + 2 on the 68000 ([4.5](04-runtime-model.md#45-execution-tokens-defer-catch)).
- `DOES>` creates a hidden colon word named `<word>~does`, compiles `I_DOES` and `EXIT` into the defining word, and goes on compiling into the new word. When the defining word runs, `I_DOES` attaches the new word to the last `CREATE` word.

**`IMMEDIATE` and `POSTPONE`.** `IMMEDIATE` marks the latest word. What `POSTPONE` compiles depends on the word it is given:
- an immediate compiler word: `I_SPECIAL`, to run it later;
- an immediate word: `I_CALL`;
- any other word: `I_COMPILE`, to compile a reference to it later.

`[COMPILE]` and `COMPILE,` are handled the same way.

**Strings.** `."`, `S"`, `C"` and `ABORT"` make a string symbol (`sym_str()`) and compile `I_SLIT`; `C"` adds the length byte. `ABORT"` compiles a test of `(CATCHING)` and `THROW -2`.

**The prelude.** `main()` first compiles a few lines it writes itself, the constants that say what the program is compiled for (`CPU-Z80`… for the `cpu` in use, `TARGET-…` for each platform, `/CELL`, `BIG-ENDIAN`, `PKFORTH`), so that the prelude's files can test them with `[IF]` too. It compiles the files embedded from `lib/` before the user's program, with `c->in_prelude` set, so their words get `from_prelude`. Then it compiles the target's own prelude, `platform_lib()` (`lib/targets/<name>/prelude.fs`), if it has one. Then `float_mode_start()` (`compile.c`) sets up the float format of `--float`: with `f32` nothing more (its words are in `lib/prelude.fs`); with `f64` it compiles `lib/float/f64.fs`, which redefines every float word for double precision, in Forth; with `f32-stack` and `f64-stack` it then compiles `lib/float/float-stack.fs`, which redefines each float word over the float stack (a word is hidden until its `;`, so the new `F<` calls the one before it), laid out as the data stack is, and then the arithmetic: `float-stack-f32.fs`, whose `F+` is `(FSP) (FS+)`, a primitive that computes in place on the float stack, and whose comparisons are `(FSCMP)`'s, which reads the two top floats there (`rt/CPU/fstack.asm`, `rt/CPU/fcmp.asm`: on the eZ80 and the 68000 it points the data stack's register at the float stack and calls the data stack's routine; on the Z80 and the LH5801 it loads the floats where those routines take them), or `float-stack-f64.fs`, the data stack's words between `(F2>)` and `(>F)`; and it sets `c->fstk`, from which on float literals, `FCONSTANT` and `FLITERAL` push with `(>F)`; with `bcd` it gives the primitives of BASIC's numbers their `F` names (the table `bcd_alias`), compiles the target's `lib/targets/<name>/bcd.fs` (the form of a number, `STR$`…), then `lib/float/bcd.fs` for the rest (`F.`, `>FLOAT`, `REPRESENT`, `F>D`…). Last, `main()` writes the constants of `--float` (`/FLOAT`, from `1 FLOATS`, `FLOAT-STACK`, `FLOAT-F32`, `FLOAT-F64`, `FLOAT-BCD`). A prelude word costs nothing unless the program uses it: like every word, it is emitted only if it is reachable.

**Conditional compilation.** `[IF]` pops its flag from the evaluator's stack; when it is false, `skip_cond()` reads words, counting nested `[IF]`s and passing over `\` and `( )` comments, up to the `[ELSE]` or `[THEN]` that matches. `c->nifs` counts the `[IF]`s still open, so that a missing `[THEN]` is reported at the end, at its `[IF]`. `[DEFINED]` looks the name up as the compiler does, and a machine word that the platform's modules do not provide counts as undefined (`word_defined()`).

**BASIC's parsing words** (`--target g850`). `B@`, `B!`, `DIM` and `BERASE` are compiler words (`S_BFETCH`, `S_BSTORE`, `S_DIM`, `S_BERASE` in `special_run()`), because they read the word after them:
- With `--float bcd`, a float literal is converted at compile time by `bcd_parse()` into the 8 bytes of a BASIC number, in the form of the target's BASIC (`basic` in `src/platform.h`), kept as a string symbol, and compiled as its address followed by the primitive that pushes it on the float stack.
- `basic_name()` reads a BASIC name (`A`, `AB$`, `C()`, `M(,)`, `S$()*20`). A fixed variable `A` to `Z` becomes its address (78C8h − 8 × n); another name is compiled as its two name bytes, for the primitives that find it in BASIC's table at run time (`(BVR)`, `(BVW)`, `(BA1)`, `(BA2)`).
- `emit_bprim()` puts the number of the parsing word in the `b` field of the `I_PRIM`, so that the analyser's error names `B@` rather than the internal primitive.

<a id="target-prelude-words"></a>**Words of another target's prelude.** When a word is undefined, `undefined()` (`compile.c`) asks `platforms_defining()` (`platform.c`) whether another target's prelude defines it: it looks for a defining word (`:` `CONSTANT` `VALUE` `CREATE`…) followed by that name, ignoring case. If one does, the error is `LINE is only available with --target g850` instead of `undefined word LINE`.

## 11.7 The compile-time evaluator

`src/front/eval.c` runs Forth on the host while the program is compiled: code outside definitions, `IMMEDIATE` words, defining words with `CREATE … DOES>`, and the whole program with `--run`.

- **Cells are `Value`s**, so addresses stay symbolic. Arithmetic follows what an address allows:
  - an address plus a number is an address;
  - the difference of two addresses in the same area is a number;
  - adding two addresses, or comparing addresses of different areas, is an error;
  - `num()` refuses an address where a number is needed.
- **Two memories.** `mem_ptr()` sends each access to one of three places:
  - the data space (`Program.dmem`), for an address of `dsym`. This is what `,`, `ALLOT`, `VARIABLE`… build, emitted later as the program's data;
  - a scratch RAM (`c->hram`), for a plain number: banks of 64 KB, made when first used (`hram_at()`). It is not emitted; only `--run` and `--dump` look at it;
  - a string, read-only.
- **Relocations.** When `!` stores an address in the data space, `eval_store()` records its symbol in `dreloc`, and `@` gives it back. The back end then writes that cell as a label expression (`defw w_foo`). `C!` over such a cell clears the record.
- **`BASE`** is the symbolic `rt_base`. Its accesses are redirected to `c->base`, which the lexer uses.
- **Primitives.** `eval_prim()` is one switch, with a case for each primitive that has `PF_COMPILE_OK`, plus the compile-time-only ones (`HERE`, `ALLOT`, `,`, `C,`).
  - Output (`EMIT`, `TYPE`) goes to stderr, or to stdout with `--run`.
  - Any other primitive ends in `too_early()`: "not available at compile time", or the machine-word messages of [11.5](#machine-words-internals).
- **Definitions.** `run_def()` interprets the ops of a `Def`.
  - Each call has its own return slots and loop states. Label positions are found on demand, and calls nest at most 2000 deep.
  - It also runs the compile-time ops: `I_DOES`, `I_COMPILE`, `I_COMPLIT` and `I_SPECIAL`.
  - `c->loc` follows each op, so an error points at the right place in the source.
- **`CATCH` and `THROW`** use `setjmp`/`longjmp`. A `CATCH` frame saves the data-stack depth; an uncaught `THROW` is an error.
- **Floats** are computed by `src/fmath.c` ([11.8](#118-floating-point-at-compile-time)), which gives the machine's bits. `>FLOAT`, `REPRESENT` and the comparisons are the prelude's, run like any other Forth.

## 11.8 Floating point at compile time

pkforth's IEEE floats, single and double precision ([6](06-float.md)), have one right result for every operation, so the compiler and the machines agree to the bit without sharing code: the compiler has its own implementation in C, and each processor its float runtime in assembly: `rt/z80/fmath_*.asm`, the same in ADL mode for the eZ80 (`rt/ez80/fmath_*.asm`, its 16-bit additions with the `.sil` suffix, and `fop.asm`), `rt/m68k/f*.asm` and `rt/lh5801/f*.asm`. The 68000's and the LH5801's work alike: a 32-bit significand with a sticky bit, one routine that rounds and packs, multiplication by shift and add (by `mulu` on the 68000), restoring division.

- **`src/fmath.c`** is IEEE arithmetic with integers only, whatever the host's floats are:
  - `f32_add()`, `f32_sub()`, `f32_mul()`, `f32_div()`: the exact result with 64-bit integers, then `roundpack()`, which rounds to the nearest (ties to even) and makes the subnormal numbers, the infinities and the zeros. A NaN operand gives the canonical NaN, 7FC00000h, as the runtimes do;
  - `f32_trunc()`, `f32_floor()`, `f32_round()` (ties to even), `f32_from_i64()`, `f32_to_i64()` (a double of the cell width: 32, 48 or 64 bits; false for a float outside it, for `F>D`'s -11);
  - `f32_scale10()`: `F.SCALE` ([5.15](05-words.md#515-internal-names)), the core of `REPRESENT`: \|r\| × 10^n rounded to an integer. A number of 36 bytes, m × 2^(e+n+152), is multiplied or divided by 125 and 5, then rounded at 2^152. Each processor's `rt/CPU/fscale.asm` does the same, the 68000 on words (by 5^6, the most `divu` takes), the LH5801 and the 6502 on the bytes that can change the result;
  - `fmath_atof()`: a literal, as the prelude's `>FLOAT` reads it. The first 9 significant digits make n, and n × 10^e is rounded once, with big integers (n × 5^e, or a quotient by 5^-e and a sticky bit, then the power of 2);
  - `fmath_atod()`: a literal of `--float f64`, as `lib/float/f64.fs`'s `>FLOAT` reads it: the same with the first 19 significant digits, rounded to double precision (`roundpack64()`). `f64_cell()` gives its four cells.
- **Users:**
  - the lexer: float literals, through `do_number()`;
  - the evaluator: the float primitives, `F.SCALE` among them. the comparison, `(FCMP)`, with `f32_cmp()` in `src/front/eval.c`. `>FLOAT`, `REPRESENT` and `F.` are Forth in the prelude, which the evaluator runs like the machine. Double precision is all Forth (`lib/float/f64.fs`), run alike;
  - the optimiser: folding, through `foldf()`. Only `F>D` can throw: when it would, it is not folded, so it throws at run time.
- **Checked** by `tests/fmath/fmath_check.py` against the host's own IEEE arithmetic and `strtof()`, on random operands of every kind (`f64_add()` `f64_sub()` `f64_mul()` `f64_div()` `f64_cmp()` against its doubles), and `f32_scale10()` against Python's exact fractions; `fmath_atod()` by `tests/f64ops.py`, with Python's exact fractions ([12.5](12-testing-the-compiler.md#125-floating-point)).

**Double precision** (`--float f64`, `lib/float/f64.fs`, `f64-ops.fs`, `f64-words.fs`) is Forth, the same on every processor but the 68000's `F+` `F-` `F*` `F/` and `(CMP)`: a float's four cells are taken apart into a record of 16-bit limbs (the significand M, normalized with its top bit set, its exponent, sign and kind), the operation works on the limbs, and `(PACK)` rounds to the nearest (ties to even) and makes the subnormal numbers, the infinities and the zeros, as `roundpack64()` does. The loops over limbs are primitives (`src/ir/prims.h`: `(N+)` `(N-)` `(N*S)` `(N*+)` `(N*-)` `(NSHL)` `(NSHR)` `(NCMP)` `(N/S)` `(CLZ)`), a routine of each processor (`rt/CPU/f64limb.asm`) and of the evaluator; on the Z80 they take their operands off the data stack, so the back end makes no leaf of a word that calls one (`rt_pops()` in `src/z80/z80_gen.c`). The rest is Forth, where `(L>)`, `(>D)` and `(L+)` hide the cell width (a constant test of `(C16)`, which the optimiser removes, picks the code). `F/` and the decimal conversions divide by limbs (Knuth's algorithm D, `(KD)`); `>FLOAT` and `REPRESENT` work on big integers of up to 72 limbs. On a processor whose `Cpu` has `f64_native` (the 68000), `float_mode_start()` in `src/front/compile.c` loads no `f64-ops.fs`: it gives the names `F+` `F-` `F*` `F/` `(CMP)` to the primitives `(F64+)` `(F64-)` `(F64*)` `(F64/)` `(F64CMP)` (`f64_alias`), which its back end compiles to calls of `rt/m68k/f64.asm` and the evaluator runs with `f64_add()` `f64_sub()` `f64_mul()` `f64_div()` `f64_cmp()` in `src/fmath.c`.

## 11.9 The analyser

`analyze()` (`src/analyze/callgraph.c`) finds what the entry word needs. What it keeps and leaves out, and why, is in [9.3](09-optimisations.md#93-dead-code-removal); here are its parts.

- **Data areas** (`build_areas()`): the data space cut at the address of each word that owns data (`CREATE`, `VARIABLE`, `VALUE`, `DEFER`…).
- **Reachability.** A work list starts from the entry word. Walking a word (`walk_word()`) marks:
  - the words it calls;
  - the symbols of its literals (`mark_sym()`): an xt marks its word as reachable and `xt_taken`, a data address the area that holds it. The own address of a `CREATE` word or a `VALUE` marks its area only (`mark_sym_at()` with `exact`): the front end tags that literal with its word (`compile_addr()`, `Ir.w`);
  - inside a reachable area, every address stored in it (`dreloc`);
  - `uses_indirect` (`EXECUTE`, `CATCH`, a `DEFER`) and `uses_rstack`.
- **Execution-token bodies** (`synth()`). A word whose xt is taken but that is not a colon definition gets a one-op body: `LIT` or the primitive, then `EXIT`. Primitives that touch the return stack, or that exist only at compile time, cannot be executed this way: that is an error.
- **Checks.** Some errors can only be found here, because they depend on what is reachable:
  - a compile-time-only primitive in compiled code;
  - a machine word the target does not have ([11.5](#machine-words-internals));
  - a reachable word that contains compile-time ops: it uses `DOES>`, `POSTPONE` or a defining word, so it cannot run on the machine.
- **Recursion** (Tarjan's algorithm, `strongconnect()`) sets `recursive` on the words of a cycle of the call graph. `EXECUTE`, `CATCH` and a `DEFER` call count as calls to every word whose xt is taken. A recursive word needs the memory return stack, so the program does too.
- **The result** (`Analysis`) lists the reachable words that need code, in definition order, and the data areas.

**Stack effects** (`stack_effects()`, `src/analyze/stackfx.c`, run by the Z80 back end) fill each word's `fx_*` fields: the lowest depth, the depth at the exits, whether it looks at the stack by position, and whether it can throw. It is a fixed point over all the words; [9.9](09-optimisations.md#99-stack-effects) describes it, and the Z80 back end uses it to choose a word's class ([10.a](10a-z80.md)).

## 11.10 The optimiser

`optimize()` (`src/analyze/opt.c`) changes the IR in place. What each optimisation does, and its limits, is in [9.4–9.8](09-optimisations.md#94-inlining). It takes the reachable words in definition order and, for each:

1. `simplify()`: `peephole()` and `flow()` until neither changes anything;
2. inlining: each call that `can_inline()` accepts is replaced by a copy of the callee's body (`inline_at()`; the slots are shifted by `rdepth_at()`);
3. `simplify()` again;
4. `fold_calls()`, which runs pure calls with `pure_run()`, then `simplify()` if anything was folded.

- **Costs.** `prim_cost()` and `ir_cost()` estimate the bytes of each op, and `def_cost()` adds them up; `main()` passes the size limit of inlining.
- **`peephole()`**: `fold1()` and `fold2()` for operations on literals, `foldf()` for float operations, and the rewritings of [9.6](09-optimisations.md#96-ir-rewriting).
- **`flow()`**: the control-flow cleaning of [9.7](09-optimisations.md#97-control-flow).
- **`compact()`** removes the `I_NOP`s and widens the `ecol` of the op before, so that `--comments code` still shows the source of folded words.

The back ends have their own, processor-specific optimisations ([11.12](#1112-the-back-ends), [chapter 10](10-processor-optimisations.md)).

## 11.11 The shared generator

What does not depend on the processor is in `src/gen/` (`gen.h`), for every back end:
- `Gen`, the state of the output, which a back end's own state starts with, and `AsmSyntax`, the back end's directives (`defb`, `defw`, `defm`; the 68000's `dc.b`, `dc.l`; the LH5801's `db`, `dw`; the 6502's `.byte`, `.word`; the 6809's `fcb`, `fdb`), the runtime names its start code defines, its `falls_through()`, and the directive that aligns data, if the processor needs one (the 68000's `even`, before each data area, after the strings and after each runtime module);
- the output (`output.c`): instruction and label lines, labels, source comments, data and strings;
- the runtime linker (`runtime.c`);
- analyses of the IR (`loops.c`):
  - `below_is_flag()`;
  - the strength reduction of loops: `ptr_use()`, `ptr_loop()`, `guard_ptr_loops()`, and `ptr_loops()`, which also rewrites the IR of the loops it accepts, so that a back end only sees a loop on an address with a step;
  - what a loop body does with the stack (`body_reach()`, `loop_labels()`);
  - `held_to()`, the last op at which a `>R` value is still needed: a jump back to between the `>R` and its last use, from further on, puts it later. A back end that keeps such a value in a register asks it;
- the order of a word's code (`shape_code()`, called on every word unless `--no-opt`): the test of a `WHILE` loop at its end, and a jump to the end of the word after a call turned into the end itself;
- the items of the virtual stack (`vstack.c`): `vs[]`, `refs()`, `vpush_reg()` and the like;
- the engine of the optimising generator (`vgen.c`).

**The engine** (`vgen.c`). The ideas of the virtual stack ([10.2](10-processor-optimisations.md#102-the-virtual-stack)) do not depend on the processor, only their instructions do. A back end gives the engine its `VOps` (`gen.h`): its registers for items, in order of preference, the register of the TOS and of a label's second item, and how to push, pop, move and exchange registers, load a constant, turn a condition into -1/0, test the top for zero, jump, call, and whether a call can be a tail call. The engine then provides:
- the moves of the virtual stack: `vg_fill()`, `vg_spill_bottom()`, `vg_materialize()`, `vg_to_reg()`, `vg_own()`, `vg_own_any()`, `vg_get_free()`, `vg_flush()`;
- the stack layouts at labels (`vg_to_label()`, [10.4](10-processor-optimisations.md#104-registers-at-labels)). A `Layout` is a number of items in registers and the register of each, or, at a label that a single jump reaches (`ll.single`), the items as they are at the jump. `vops->free_layouts` tells whether a label that is no loop's start takes the registers where the first path has the items;
- before a call, a return, or a `2@` that takes the stack as a call does (`vops->own_2fetch` 0), the items below an operation's operands sent to memory first (`spill_early()`);
- constant folding (`vg_fold()`) and the stack operations, which only move items (`vg_stackop()`), and the tests of doubles (`vg_dtest()`);
- the walk over a word's IR (`vg_body()`), with the comments and notes of each op. It generates the ops that are the same on every processor (literals, calls, labels, branches, `0BRANCH`, `EXIT`, the BREAK test) and leaves the others to the back end (`vops->ir`): the primitives, which it specialises on the items' forms, and the loops and `>R`, whose cells and registers are its own.

**Registers outside the stack.** A loop's index, or a `>R` value, in a register is reserved (`g->reserved`): the engine never gives it to an item, and never changes it. An item may still *be* that register, for the time until an operation uses it: `I` then costs nothing. The engine copies such an item before it changes it, as it does for a register that two items share. The 6502 numbers `zi0`–`zi2` and `zs0`, `zs1` after its stack's registers for this.

Where a processor's moves set the flags (the 68000's `move`), the engine says when they must not: `g->flags_live` is above 0 between a comparison and its branch, and while a condition becomes a value. In a loop that is entered at its test (`ll.late`), nothing should be loaded between the test and the jump back: where loads set the flags they would be lost, and on the Z80 the item would be pushed again in the body. So a back end can generate the word again while `g->late_again` says so, and the loop's start then takes no more items than the test has at hand (`g->late_k`). A back end may also ask to see each IR op before the engine generates it (`vops->op_start`): the eZ80 forgets there that IY holds the frame's base, after a call or at a label, and the LH5801, before a word's first op, makes the labels that `LOOP` branches back to keep only the TOS in a register (`ll.force1`), so that X, its only pointer, is free for the loop.

**Labels** (`output.c`).
- `mangle()` turns a Forth name into a label: letters and digits in lowercase, and punctuation spelled out from a table (`!` store, `@` fetch, `>` to, from or gt depending on where it is, and `x2A` and the like for the rest).
- `unique_label()` adds the prefix (`w_` for words, `v_` for data areas, `s_` for strings) and a `_2` suffix on a clash.
- Labels inside a word are `w_name__N` (from the IR) and `w_name__kN` (made by the back end). A word's fixed cells are `w_name__ret`, `__rN` (`>R`), and `__iN` and `__lN` (loop index and limit).
- `gen_val_expr()` writes a `Value` as `label+offset`.

**Data.** `gen_data()` emits the reachable data areas, with the address of a label wherever `dreloc` records one. `gen_strings()` emits the strings the program uses. There are no sections: the data and the cells come after the code.

**Comments** ([3.4.1](03-how-a-program-is-compiled.md#341-source-comments)).
- Each word starts with `; ---- name (file:line)`, and its class on the Z80 (`[keep]`).
- `gen_source_comment()` keeps each source line, and `gen_source_flush()` prints it when code follows. Each op has the inlined word that it comes from (`Ir.in`, set by `inline_at()`), and the flush opens and closes the blocks of the inlined words from it.
- With `--comments code`, `gen_code_note()` puts the exact Forth words above the code they became.
- A comment never starts with `; @` followed by a letter, because the kit's test runner reads that as a directive.

**Runtime linking** (`gen_runtime()`, `runtime.c`) is done routine by routine ([10.8](10-processor-optimisations.md#108-the-runtime-routines)).
- `cut_module()` cuts each module, the processor's (`cpu_rt()`, `rt/<cpu>/`) then the platform's (`platform_rt()`), into pieces: one per label at the start of a line, with the comment lines just above it. What comes before the first piece is the module's header: its comments and `equ` lines.
- `falls_through()` (the back end's, in `AsmSyntax`) marks a piece whose last instruction is not an unconditional return or jump: execution may run into the next piece. A piece that ends with data is marked too, to be safe.
- `scan_rt()` collects every `rt_` name the generated code uses, outside comments.
- Each name is looked up among the pieces' labels. Its piece is included and scanned in turn, together with the pieces it runs into, until nothing new is needed.
- A name that no piece defines is an error ("no runtime module of target z80 provides …").
- The modules that have an included piece are written in table order, each under `; ---- name`: the header, then the included pieces in their order in the module. Leaving pieces out only brings the others closer, so every short jump stays in range.
- The `;! needs:` line of a module is documentation only: what is linked comes from the `rt_` names in the code.

## 11.12 The back ends

Each processor has its back end in `src/<cpu>/`, in three parts on top of `src/gen/` ([10.1](10-processor-optimisations.md#101-the-engine-and-the-back-ends)): `CPU_gen.c` (the runtime model, words and the program, the engine's `VOps`, the IR ops that are its own, the peephole pass), `CPU_opt.c` (the specialised code of the primitives on the virtual stack; `z80_arith.c` and `z80_mem.c` on the Z80) and `CPU_prim.c` (`gen_prim()`, the generic code of every primitive, for the canonical stack; the HD61700 has the two in one file, on the virtual stack). Its only export is a `Target` (`src/target.h`: `target_z80`, `target_ez80`, `target_m68k`, `target_lh5801`, `target_6502`, `target_8086`, `target_hd61700`, `target_6809`), which the `Cpu` names; its `generate()` writes the program as one assembly file. The state of the generator is one struct (`G` on the Z80, `E` on the eZ80, `M` on the 68000, `L` on the LH5801, `S` on the 6502, `I` on the 8086, `H` on the HD61700, `N` on the 6809), passed to every function, which starts with a `Gen`. The runtime model each follows is in [4.a–4.h](04-runtime-model.md), and what each does to the code in [10.a–10.h](10-processor-optimisations.md).

**Order of the output.** Every `generate()` works in this order:
1. it generates each reachable word, in order, into a buffer (the Z80 first computes the stack effects);
2. then the data (`gen_data()`, `gen_strings()`);
3. then the fixed cells of the words (return addresses, `>R` cells and loop parameters), on the Z80, the LH5801 and the 6502;
4. then the runtime modules (`gen_runtime()`).

It writes the header last but prints it first: the banner and the origin; `forth_start`, which saves the caller's stack pointer, runs the platform's start lines, sets `rt_sp0` (and the memory return stack and the float stack if the code uses them), then calls the entry word; and `rt_exit`, which restores the stack pointer, runs the platform's exit lines, and returns.

**A word** (`gen_word()`, in each back end). It makes the register choices for loops and `>R`, has the engine generate each IR op (`vg_body()`), writes the prologue and epilogue, and runs the processor's peephole pass. A primitive first goes to the specialised code (`v_prim()` on the Z80), which works on the items where they are; when that cannot handle it, the engine's `vg_flush()` brings the stack to the canonical state (TOS in its register, the rest in memory) and `gen_prim()` emits the generic code, or a call to a runtime routine where the work is long.

### The Z80 back end

`src/z80/`: `z80_gen.c` (the runtime model, a word's cells, prologue and epilogue, word classes, the program's start code), `z80_vstack.c` (`z80_vops`, and `pair_hl()`), `z80_ir.c` (the IR ops left to the back end: primitives with `v_prim()`, DO loops in BC, `I`, `>R`, `R@`, `R>`, tail calls), `z80_arith.c` and `z80_mem.c` (the specialised code), `z80_prim.c` (`gen_prim()`) and `z80_peep.c` (the passes over the assembly). Its engine code was the Z80's, with its instructions replaced by calls of `z80_vops`, so that the Z80's output did not change by a byte when it moved.

**A word** (`gen_word()`):
1. It chooses the word's class ([4.a.3](04a-z80.md#4a3-how-calls-are-compiled)): **rstack** if it is recursive; **keep** if its stack effect allows it (known, balanced, no peeking, cannot throw); otherwise **static** for now.
2. It makes the register choices for loops and `>R` (below), then the engine generates each IR op. Exits and tail calls are written as markers, because their code depends on the final class. Steps 1 to 4 are `gen_code()`, which can run several times: a loop whose index could go to BC is first generated both ways, and keeps its index in memory only when that turn is estimated to cost at least 2 % fewer T-states (`trial_cost()`, `lines_loop_cost()`, `tstates()`). Only the final run's code is kept.
3. It looks at the code it made (`scan_body()`). A static word that makes no call becomes **ix**, or **leaf** if it does not touch the stack either. `expand_body()` then replaces the markers with that class's prologue, epilogue and tail calls (`prologue()`, `epilogue()`).
4. It runs the assembly peephole (`peephole_asm()`), then `use_djnz()`, then, with `--size`, `use_jr()`; both measure distances with `max_size()`, an upper bound per instruction, so a `jr` is never out of range.
5. It adds the word's fixed cells that the final code still names (`gen_names_label()`).

**The virtual stack** holds up to 12 items, each a register (HL, DE, BC), a constant `Value`, or a condition in the flags (only on top). `v_prim()` has handlers for the common primitives: `v_add()`, `v_logic()`, `v_star()`, `v_compare()`, `v_fetch()`, `v_store()`, `v_plus_store()`, `v_emit()`, `v_type()`, `v_unary()`; `v_logic_test()` fuses `AND` or `OR` with a branch, and `v_cfetch_test()` fuses `C@ n =` and similar tests. The helpers that move items are the engine's (`vg_free_reg()`… in `vgen.c`, called through macros of `z80.h`).

**Loops and `>R`.** `bc_loop_ok()` keeps the index of an innermost loop in BC when its body makes no call, has no other loop, and uses only primitives that leave BC alone (`bc_safe_prim()`); such a loop that never reads `I` counts down (`gen_countdown_do()`). `choose_rslots()` keeps a `>R` value in BC under the same kind of conditions. Otherwise the cells are fixed cells, or frame cells in a recursive word.

**Floats.** By default the float words are inline: the operands go into BCDE and BCDE' (`exx`), the `rt_m_` routine is called, `F>D`'s carry jumps to `rt_fdrange` (`ferr.asm`), and the result is pushed back. With `--size`, each is a call to a shared stub (`fop_*.asm`, `fop2.asm`). `FNEGATE` and `FABS` are always a few inline instructions.

**`EXECUTE`, `CATCH`, `THROW`, BREAK.** `EXECUTE` and `CATCH` call `rt_exec_de` and `rt_catch`, with the xt in DE. `THROW` is `ld a,h / or l / jp nz,rt_throw`. `I_BREAK` copies the platform's BREAK lines (`plat->brk`). A `DEFER`'s data is labelled with the word's own label, so its xt is its stub.

What these choices do to the code, with examples, is in [10.a](10a-z80.md).

### The eZ80, 68000, LH5801, 6502, 8086, HD61700 and 6809 back ends

Each has the same parts, smaller, and no word classes: every word keeps its return address on the return stack, with a frame for its `>R` cells and loops.
- **eZ80** (`src/ez80/`, [4.b](04b-ez80.md), [10.b](10b-ez80.md)): the TOS in HL, the rest at IX, the return stack at SP, items in HL, DE and BC (`ez80_vops`). The index of an innermost loop whose body calls no word goes in BC, or its address in IY. IY holds the frame's base until a label or a call; a word whose code uses no cell of its frame is generated again without one. Its peephole pass removes the push and pop of the TOS left between pieces of generic code; `ez80_peep.c` then moves IX less often, and picks `jr` and `djnz`.
- **68000** (`src/m68k/`, [4.c](04c-m68k.md), [10.c](10c-m68k.md)): the TOS in D7, the rest at A6, the return stack at SP, items in D7 to D2 (`m68k_vops`). A loop's index stays in a data register and its limit, or its address, in an address register when its body makes no call; so does a `>R` value (`choose_rregs()`). Branches have no size: the assembler makes them short. Calls and addresses are absolute, and a machine that moves the program relocates them.
- **LH5801** (`src/lh5801/`, [4.d](04d-lh5801.md), [10.d](10d-lh5801.md)): the TOS in Y, the rest at U (growing up), the return stack at S, items in Y and X (`lh_vops`). X is also the only pointer, so an operation that needs it first moves the items out of it. A word that is not recursive keeps its `>R` cells and loop parameters in fixed cells. The peephole passes are in `lh5801_peep.c`.
- **6502** (`src/m6502/`, [4.e](04e-6502.md), [10.e](10e-6502.md)): the TOS in zr0, a pair of zero-page bytes, the rest in two arrays of bytes indexed by X, the return stack at S, items in zr0 to zr5 (`s_vops`). The registers are memory to the 6502, so operations work on them in place, a byte at a time through A, and a loop whose body calls no word keeps its index in the zero page. A word that is not recursive keeps its `>R` cells and loop parameters in fixed cells, a recursive one in a frame at `zfp`. The pushes and pops are pseudo-instructions until a first peephole pass has removed the pairs; a second one removes loads of what A holds.
- **8086** (`src/i86/`, [4.f](04f-8086.md), [10.f](10f-8086.md)): the TOS in BX, the rest at SI, the return stack at SP, items in BX, CX, DX and DI (`i86_vops`). The code and the data are written in two sections of the assembly, which `--model tiny` puts in one segment and `small` in two; a `DEFER` is a cell in the data, called through memory. `is186()` tells which level the code is for. The pushes and pops are pseudo-instructions until the peephole pass.
- **HD61700** (`src/hd61700/`, [4.g](04g-hd61700.md), [10.g](10g-hd61700.md)): the TOS in `$0`, the rest at US, the return stack at SS, items in `$0` to `$10` (`h_vops`). A word's `>R` cells and loop parameters are in registers that calls keep, and in a frame when there are more than five. A word is generated as if it called nothing, and again if it does. `keep_constants()` (`hd61700_peep.c`) then gives the registers left to the constants of the word's loops.
- **6809** (`src/m6809/`, [4.h](04h-6809.md), [10.h](10h-6809.md)): the TOS in D, the rest at U, the return stack at S, items in D, X and Y (`m6809_vops`). `make_word()` writes a word's code as lines, through the peephole passes; `gen_word()` calls it with each choice of `N` changed in turn (`want`, `no_hold`, `keep_copies`, `copy_over`) and keeps what `m6809_cost()` finds cheapest. `Gen.lay_want` gives the engine the layout to try at a loop's start, and `VOps.mem_operands` tells it that an operation can take the data stack's cells where they are.

## 11.13 Platforms and runtime modules

**Platforms** (`src/platform.c`). A `Platform` is what depends on the machine a program runs on:

| Field | What it is |
|---|---|
| `name`, `desc` | the `--target` name and its line in `--target help` |
| `cpu` | its processor (`src/cpu.h`): the cell size and the back end |
| `include` | an asm file to include, or NULL (always NULL today: the modules define what they use) |
| `head` | asm lines right after the origin: the header the machine's loader wants, or the first code to run; NULL for none |
| `org` | the default load address |
| `pad`, `tib` | the addresses of `PAD` and `TIB`; 0 puts them in the program, as the runtime's `rt_pad` and `rt_tib` (for a machine that loads programs anywhere) |
| `start`, `exit` | asm lines at start-up (set the data stack) and before returning to the caller |
| `brk` | asm lines of the BREAK test, calling `rt_break` when pressed; NULL if the machine has none (as `--no-break`) |
| `model`, `one_segment` | 8086 family: the memory model by default, and whether it is the only one |
| `ret` | the instruction that returns to the caller, NULL for the processor's usual one |
| `room` | bytes needed after the program (a `.z1`'s `CLEAR` line, a `.bas`'s) |
| `like` | the platform whose modules and prelude it uses, NULL for its own |

`platforms[]` lists them; the first is the default. `platform_find()` looks one up by name. A platform's files are found by name among the embedded ones, so they need no field and no registration:

| Function | Files |
|---|---|
| `cpu_rt(cpu)` | `rt/<cpu>/*.asm`: the processor's shared modules |
| `platform_rt(pl)` | `rt/<cpu>/targets/<name>/*.asm`: the machine's own modules |
| `platform_playground()` | `rt/<cpu>/playground/*.asm`: the modules of `--playground`, none without it |
| `platform_lib(pl)` | `lib/targets/<name>/prelude.fs`: the machine's own prelude, or NULL |

`module_provides()`, `platform_provides()` and `platforms_providing()` read the modules' `;! provides:` lines; the analyser, the evaluator and the back end use them. `platforms_defining()` reads the preludes.

**Runtime modules** (`rt/<cpu>/*.asm`, `rt/<cpu>/targets/<name>/*.asm`) are in the syntax of the processor's maker, which pkforth's assembler takes ([chapter 13](13-the-assembler.md)): Zilog's for the Z80 (z88dk takes them too) and the eZ80 (with `dw24`), Motorola's for the 68000 and the 6809, TASM's for the LH5801 and the 6502, NASM's for the 8086, HD61's for the HD61700. Each one starts with:

```
;! provides: rt_catch rt_throw rt_handler
;! needs: rt_exec_de rt_rp rt_uncaught
```

- The linker reads `provides`: the routines and cells other code may use.
- `needs` documents what the module uses. The linker finds that by itself, from the `rt_` names in the text.
- All modules end up in one file, so every label starts with `rt_` and must be unique across all of them. The float modules use `rt_m_`.
- Only the routines a program uses are written ([11.11](#1111-the-shared-generator)), so a module may hold many. Each label starts a piece that can be left out, so:
  - an address computed from a label (`rt_b_stub + 3`) must stay inside that label's piece, up to the next label;
  - lines between `;! speed` and `;! end` are for the default code, those between `;! size` and `;! end` for `--size` (`module_text()`, `runtime.c`): two versions of a routine, of which a program gets one;
  - code that runs into the next label must not end with a return or an unconditional jump (the linker then takes both).
- Routines take their arguments in registers, and a comment says which registers they keep. On the Z80, most keep IX, which holds return addresses ([4.a.1](04a-z80.md#4a1-registers-and-stacks)); a PC-G850 routine that calls the ROM saves IX around the call unless the ROM is known to keep it (`CIRCLE` and `PAINT` change it).
- On the PC-G850, ROM addresses are `equ`s in the module that uses them. Since all modules share one file, an `equ` name may appear in one module only; another module uses the number (`call 0BB6Bh` for FARCALL). The kit checks each name and value against `Sharp-PC-G850VS/inc/g850.inc`.

**Embedded files.** The modules and the preludes are compiled into pkforth, so it is one program with nothing to install. The build gives `tools/embed.c` every file of `rt/*/`, `rt/*/targets/*/`, `lib/`, `lib/float/` and `lib/targets/*/`, by its path from `pkforth/`. It groups them by folder into `src/embedded.c`: an array of `EmbeddedFile { name, text }` per folder, sorted by name, and `embedded_dirs[]`, the folders (`EmbeddedDir { dir, files, n }`), declared in `src/target.h`. `embedded_dir("rt/z80")` gives a folder's files (an empty folder if there is none), `embedded_file(dir, name)` one file. A new processor or machine only adds files: nothing is registered in the `Makefile`, `build.py` or `target.h`.

Why the files stay inside the program, rather than beside it or in one program per processor: see [the introduction](00-introduction.md#one-program-nothing-to-install).

## 11.14 Building

- **`Makefile`**: `make` builds `tools/embed`, then `src/embedded.c`, then `pkforth`, with `-std=c99 -O2 -Wall -Wextra -pedantic`. `make tools/z80sim`, `tools/ez80sim`, `tools/m68ksim`, `tools/lh5801sim`, `tools/m6502sim`, `tools/m6809sim`, `tools/i86sim` and `tools/z1sim` build the test machines (`m68ksim` and `lh5801sim` from the cores in `tools/ext/`); `make test` and `make check` build them all and run `check.py`.
- **`build.py`** does the same with Python and any C compiler: `$CC`, `cc`, `gcc`, `clang`, or `cl`, which it finds through Visual Studio's `vswhere` on Windows. It rebuilds only what is out of date. The test scripts call its `ensure_pkforth()` and `ensure_z80sim()`, `ensure_ez80sim()`, `ensure_m68ksim()`, `ensure_lh5801sim()`, `ensure_m6502sim()`, `ensure_m6809sim()`, `ensure_i86sim()` or `ensure_z1sim()`, so they always run the current compiler and emulators.
- **Without either**, the three commands at the top of the `Makefile` build pkforth.

## 11.15 Errors

| Where | What it finds | How |
|---|---|---|
| Lexer and front end | undefined words (or words of another target's prelude), bad syntax, unbalanced structures, `R>` without `>R`, refused interpreter words in a definition | `diag_error()` at the word; `diag_fatal()` when it cannot go on |
| Evaluator | anything wrong while running code at compile time: a stack underflow, an address used as a number, an uncaught `THROW`, a word that cannot run at compile time | `diag_fatal()` at the word being run |
| Analyser | compile-time words in reachable code, machine words the target lacks, words that cannot be executed through an xt | `diag_error()` at the use |
| Back end | a primitive with no code in this back end yet, a runtime routine no module provides | `diag_error()` |


When a stage reports errors, `main()` stops before the next one. So the analyser never sees a program with front-end errors, and the back end never sees one that failed the analyser's checks.

## 11.16 Extending pkforth

**A word written in Forth.** Add it to `lib/prelude.fs`. It is compiled before every program and costs nothing unless used. Document it in [chapter 5](05-words.md) with an example; `tests/doc_examples.py` runs the example.

**A primitive**, when a word needs its own code (for speed, size, or access to registers):

1. a `PRIM` line in `PRIM_LIST` (`src/ir/prims.h`), with its stack effect and flags;
2. its case in `eval_prim()` (`src/front/eval.c`), if it can run at compile time (`PF_COMPILE_OK`);
3. its generic code in each back end's `gen_prim()`: `src/z80/z80_prim.c`, `src/ez80/ez80_prim.c`, `src/m68k/m68k_prim.c`, `src/lh5801/lh5801_prim.c`, `src/m6502/m6502_prim.c`, `src/m6809/m6809_prim.c` and `src/i86/i86_prim.c` (a back end without it reports "not implemented in the … back end yet"). Where it is worth it, a specialised version on the virtual stack: `v_prim()` (`src/z80/z80_ir.c`) and `z80_arith.c` or `z80_mem.c` on the Z80, `CPU_opt.c` on the others. A long routine goes in a runtime module of each processor;
4. if it can throw, the flag `PF_THROWS` (16); if the optimiser can fold it, a case in `fold1()` or `fold2()`; its size in `prim_cost()`;
5. a test in `tests/`, and its entry in chapter 5.

**A machine word.** Add it as a primitive with flag 8 (`PF_MACHINE`), plus 16 (`PF_THROWS`) if it can throw, and no evaluator case, plus:
- an `MCALL(word, "routine")` line in `MACHINE_LIST`, and the routine, following the `MCALL` convention (Z80, eZ80 and 8086 only, [11.5](#machine-words-internals)), in the modules of each target that has it. (Or a `NEED` line and the word's own code in `gen_prim()`.) A word with more arguments, or easier in Forth, goes in `lib/targets/<name>/prelude.fs` on top of such words;
- its entry in the chapter of that platform's words ([8.a-1](08a-1-g850-words.md) for the PC-G850VS), in its summary table; for the PC-G850VS, the examples there are run on rt850, not z80sim;
- a test that runs on the machine's emulator: for the PC-G850VS, in the kit, `Sharp-PC-G850VS/forth/tests/`, which runs on rt850.

**A compiler word** (one that parses, or acts at compile time): an `SP` line in `SPECIAL_LIST` (`src/front/compile.h`) and its case in `special_run()` (`src/front/compile.c`).

**A runtime module.** A file in `rt/z80/`, `rt/ez80/`, `rt/m68k/`, `rt/lh5801/`, `rt/6502/`, `rt/8086/`, `rt/hd61700/` or `rt/6809/` (or in a target's folder) with a `;! provides:` line. `make` and `build.py` embed every `.asm` file of those folders; there is nothing else to register.

**A Z80, eZ80, 68000, LH5801, 6502, 6809, 8086 or HD61700 machine** ([8](08-platforms.md#85-adding-a-platform)). It takes:
- an entry in `platforms[]` (`src/platform.c`);
- a folder `rt/<cpu>/targets/<name>/` with at least `rt_emit`, plus its BREAK test and the routines of its machine words if it has them;
- optionally its own prelude, `lib/targets/<name>/prelude.fs`.

The build embeds the new files by itself. The front end, the analyser and the back end need no change. To test it, a stand-in in the processor's emulator, as for the TI-84 Plus CE, the TI-92 Plus, the PC-1500, the Commodore 64 and DOS ([12.1](12-testing-the-compiler.md#121-the-machines)).

**Another processor.** It takes a new back end next to `src/z80/`, `src/ez80/`, `src/m68k/`, `src/lh5801/`, `src/m6502/`, `src/i86/`, `src/hd61700/` and `src/m6809/`, on top of `src/gen/` (its output, labels, comments, data, runtime linker, loop analyses and virtual-stack items), with:
- a `Cpu` in `src/cpu.c` (and in `cpus[]`): its cell width, byte order, alignment, data-space size and `DEFER` code ([11.3](#113-foundations));
- its own `Target` (`src/target.h`), named by that `Cpu`;
- its own `rt/<cpu>/` modules, found by the `Cpu`'s name;
- platforms for its machines, each naming the `Cpu`, with their modules in `rt/<cpu>/targets/<name>/`.
- its instructions in the assembler, `src/asm/<cpu>asm.c`, an `AsmCpu` that `asm_cpu_for()` finds by the `Cpu`'s name ([chapter 13](13-the-assembler.md)).

Before its back end exists, the front end can already be tested at its cell width: the test CPUs `eval24` and `eval32` run the tests in the evaluator ([12.3](12-testing-the-compiler.md#123-other-cell-widths)).

The front end, the IR, the evaluator, the analyser and the optimiser stay as they are: they take the cell size, byte order and alignment from the `Cpu`. Only `prim_cost()` is a Z80 estimate. The eZ80's, the 68000's, the LH5801's, the 6502's and the 6809's show a back end on the engine: its `VOps`, its specialised primitives, and its loops; the LH5801's is the smallest, and the 6502's and the 6809's the newest, written for this engine from the start. Each has its float runtime in `rt/CPU/`, which `tests/fops.py` checks operation by operation, and needs an emulator for its tests, plugged into `tests/machine.py` ([12.1](12-testing-the-compiler.md#121-the-machines)).
 A new processor needs its instructions in the assembler too: a file next to `src/asm/z80asm.c`, `m68kasm.c`, `lh5801asm.c`, `m6502asm.c`, `m6809asm.c` and `i86asm.c`, in the syntax of the processor's maker ([chapter 13](13-the-assembler.md)). A processor with few registers, such as the LH5801 (two for the stack), still gains from the engine: constants and conditions need no register, and most words stay runtime calls. A processor whose registers are too narrow for a cell, such as the 6502, can give the engine registers in memory, where its instructions reach them quickly.
