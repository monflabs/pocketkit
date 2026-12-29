# 10. Processor optimisations

What the back ends do with the IR that [chapter 9](09-optimisations.md) produced, once the target-independent optimisations (inlining, folding, dead code, pure calls run at compile time) are done. Each processor has its own back end (`src/z80/`, `src/ez80/`, `src/m68k/`, `src/lh5801/`, `src/m6502/`, `src/i86/`, `src/hd61700/`, `src/m6809/`), and all eight are built on one engine (`src/gen/`). This chapter describes what they share: the engine, and the ideas it puts to work on every processor. Each processor then has a page of its own:

| Page | Back end | Cells | What it adds |
|---|---|---|---|
| [10.a Z80](10a-z80.md) | `src/z80/` | 16 bits | five word classes, byte-wise arithmetic and comparisons, loops on BC that count down or run on an address, `>R` in BC, redundant loads, `djnz` and `jr` |
| [10.b eZ80](10b-ez80.md) | `src/ez80/` | 24 bits | the Z80's instructions at 24 bits, a loop index in BC or IY, loops that count down or run on an address in IY, multiplication by `mlt`, the frame's base kept across labels |
| [10.c 68000](10c-m68k.md) | `src/m68k/` | 32 bits | six data registers for the stack, three at a loop's start, three loop indexes in registers and their limits in address registers, loops that end with `dbf` or run on an address, `>R` in an address register, shifts for `*` `/` `MOD` |
| [10.d LH5801](10d-lh5801.md) | `src/lh5801/` | 16 bits | two registers, byte-wise arithmetic through A, static cells for words that are not recursive, loops that count down or run on an address in X, flags kept across the moves that need A |
| [10.e 6502](10e-6502.md) | `src/m6502/` | 16 bits | six registers in the zero page, operations in place, three loop indexes in the zero page, four items at a loop's start, loops that count their turns or run on an address, `>R` in the zero page, shifts for `*` `/` `MOD` |
| [10.f 8086 and 80186](10f-8086.md) | `src/i86/` | 16 bits | operations on memory, address arithmetic in the operand, a loop index in DI, or a count, or an address, two levels of instructions |
| [10.g HD61700](10g-hd61700.md) | `src/hd61700/` | 16 bits | many registers: `>R` cells and loops in registers that calls keep, cells that share a register, constants of loops kept in registers, pushes and pops of up to 4 cells at once |
| [10.h 6809](10h-6809.md) | `src/m6809/` | 16 bits | operands in memory, at an offset from either stack or an address, a word compiled in several ways and the cheapest kept, a loop index, a count or an address in Y, `>R` in Y, `MUL` for constants |

The runtime model that the code follows (where the TOS, the data stack and the return stack are) is in [chapter 4](04-runtime-model.md), with a page for each processor.

## 10.1 The engine and the back ends

A back end gives the engine its instructions, and the engine decides when to use them:

- **`src/gen/vgen.c`**, the engine, and **`src/gen/vstack.c`**, the items of the model: the virtual stack ([10.2](#102-the-virtual-stack)), the layouts at labels ([10.4](#104-registers-at-labels)), constant folding on the items it holds, the stack shuffles, and the walk over a word's IR. It calls the processor's operations through a table (`VOps`): push and pop a register, load a constant, move or exchange two registers, turn a condition into -1 or 0, jump, call.
- **`src/gen/loops.c`**: analyses of the IR that any back end can use: how deep a loop's body reaches into the stack, whether a value is certainly a flag (`below_is_flag()`), which `DO` loops could run on an address, and how long a `>R` value must be held. `shape_code()` puts the test of a `WHILE` loop at its end ([10.4](#104-registers-at-labels)).
- **`src/gen/runtime.c`**: the runtime routines, linked one by one ([10.8](#108-the-runtime-routines)). **`src/gen/output.c`**: the assembly text, labels from Forth names, data and strings.
- **The back end**, in three parts:
  - `CPU_gen.c`: the runtime model, the code of a word (prologue, epilogue, frame), the IR ops that are its own (`DO` loops, `I`, `>R` `R@` `R>`), and the peephole pass (in a file of its own, `CPU_peep.c`, on most processors);
  - `CPU_opt.c` (on the Z80, `z80_ir.c` with `z80_arith.c` and `z80_mem.c`, and `z80_vstack.c` for its `VOps`): the **fast path** of each primitive on the virtual stack, with its operands where they are;
  - `CPU_prim.c`: the **generic code** of each primitive, for the standard form of the stack. Every primitive has one, so a fast path only has to cover the common cases.

## 10.2 The virtual stack

The back end does not push every value. It keeps a model of the top of the data stack, up to 12 items, each one:
- **a register**; after `DUP` or `OVER` two items can be the same register;
- **a constant**: a number, or a symbol plus an offset (an address);
- **a condition**: a comparison's result that exists only in the flags, always the top item ([10.3](#103-comparisons-in-the-flags)).

The rest of the stack is in memory. The **standard form** is the TOS in its register and everything else in memory: the state at the start of a word, after a call, and before a primitive with no fast path.

| | Z80 | eZ80 | 68000 | LH5801 | 6502 | 6809 | 8086 | HD61700 |
|---|---|---|---|---|---|---|---|---|
| The TOS | HL | HL | D7 | Y | zr0 | D | BX | `$0` |
| The model's registers | HL DE BC | HL DE BC | D7 D6 D5 D4 D3 D2 | Y X | zr0 to zr5, in the zero page | D X Y | BX CX DX DI | `$0` `$2` `$4` `$6` `$8` `$10` |
| The rest of the data stack | at SP | at IX | at A6 | at U, growing up | at X, in two arrays of bytes | at U | at SI | at US |

**Moving between the model and memory:**
- **Spill:** when a register is needed and none is free, the bottom item of the model is pushed.
- **Fill:** when an operation needs more items than the model holds, they are popped into free registers.
- **Flush:** the model is brought to the standard form, before a call and before a primitive's generic code.

Each primitive's **fast path** (`v_prim()`) either does the whole job on the model or gives up without changing anything; the generic code then takes over. The stack shuffles (`SWAP` `OVER` `ROT` `-ROT` `NIP` `TUCK` `DUP` `DROP` `2DUP` `2DROP`) usually emit nothing: only the model changes. (On the LH5801, which has two registers for items, `ROT` and `-ROT` of three items call a routine.) Constants are folded a second time here, for values that only become constant after inlining. A constant address is used as one: `X @ 1+ X !` is a load from `X`, an increment and a store on every processor.

**Runtime calls without a flush.** `EMIT` `CR` `SPACE` `PAGE` call `rt_emit`, which keeps the registers the stack is in ([4.6](04-runtime-model.md#46-output)), so the model stays as it is around the call. `TYPE` and `."` pass the address and the length in registers too (`rt_typer`, or `rt_type` on the Z80, the 6809 and the HD61700).

## 10.3 Comparisons in the flags

A comparison does not build a -1/0 flag unless one is needed. It leaves a **condition** on the model, which `IF`, `WHILE` and `UNTIL` turn into one conditional jump. `0=` and `INVERT` of a condition invert it, at no cost; `DROP` of one costs nothing. Only when the value is needed (`<` then `.` or `!`) is the condition made -1 or 0. A `C@` followed by a test of a byte (`C@ 'X' =`, `C@ IF`) tests the byte without making a cell of it, on the Z80, the eZ80, the LH5801, the 6502, the 6809, the 8086 and the HD61700.

The processors do not have the same flags, so "less than" costs each a different sequence:

| | Z80 | eZ80 | 68000 | LH5801 | 6502 | 6809 | 8086 | HD61700 |
|---|---|---|---|---|---|---|---|---|
| `=` `<>` | byte compares in A, or `sbc hl,rr` | `sbc hl,rr` / `add hl,rr`, which leaves HL as it was | `cmp`, `tst` | byte compares (`CPI XL,n`) | byte compares (`CMP`), `ORA` for zero | `subd`, `cmpd`, `cmpx` | `cmp`, `test` | `SBCW`, `ANCW` |
| `U<` `U>` | the carry of a byte-wise subtraction in A | the carry of `sbc` | `cmp`, then `bcs`… | the carry of a byte-wise subtraction | the carry of `CMP` then `SBC` | `cmpd`, then `blo`… | `cmp`, then `jb`… | `SBCW`, then `C` or `NC` |
| `<` `>` | the subtraction, then `jp po` / `xor 80h` for the overflow: the sign flag | `add hl,hl` moves the sign into C, and `ccf` corrects an overflow | `cmp`, then `blt`… | no sign flag: `SHL` moves the sign into C, after `EAI 80h` on an overflow | the subtraction's N, after `EOR #$80` on an overflow (`BVC`) | `cmpd`, then `blt`… | `cmp`, then `jl`… | the sign bits inverted (`XR $1,&H80`), then `SBCW` |
| The flags across moves | `ld`, `push`, `pop`, `ex` keep them | the same, and `lea` | a move sets them: `movem` and `exg` do not, and other moves save them in D0 (`move sr,d0` / `move d0,ccr`) | `LDA` changes Z: `TTA` / `PSH A` … `POP A` / `ATT` around it | `LDA` changes N and Z: `PHP` … `PLP` around it; C and V stay | `tfr`, `exg`, `pshu`, `pulu` keep them; a load changes all but C: `pshs cc` … `puls cc` around it | `mov`, `lea` and `xchg` keep them | loads, stores, `PHU` and `PPU` keep them |

**Flags combined before `IF`.** On the Z80, the 68000, the 6502 and the 6809, `OR` and `AND` of two flags before an `IF` do not build a cell either: when the first operand is certainly a flag (`below_is_flag()`), the condition jumps directly, or is set into a byte (`Scc` on the 68000) and combined with the other's low byte; on the 6502, it branches over a load of the other's low byte, and on the 6809 over a test of the other.

## 10.4 Registers at labels

Forth's control structures join paths: at `THEN` both branches of an `IF` meet, and at `BEGIN` the loop comes back to its start. The model cannot be different on the two paths, so each label has a **layout**, fixed by the first path that reaches it:
- **k = 0:** the whole stack in memory;
- **k = 1:** the TOS in its register, the rest in memory;
- **k = 2:** the TOS and the next item in registers, the rest in memory.

- **exact:** the items as they are, registers and constants, at a label that a single jump reaches, forwards, and no code falls into (the `ELSE` of an `IF`, or the end of a loop with one way out). Nothing needs to match there, so nothing moves.

On most processors, a label that is not a loop's start also takes the items in the registers where the first path has them, not in their usual ones (`VOps.free_layouts`): both branches of an `IF` often leave them in the same place. The Z80 and the HD61700 keep the usual registers there, which made shorter code.

Every other path to the label is made to match before it jumps, with moves that keep the flags of a conditional jump ([10.3](#103-comparisons-in-the-flags)). The second register is DE on the Z80 and the eZ80, D6 on the 68000, X on the LH5801 and the 6809, zr1 on the 6502, CX on the 8086, `$2` on the HD61700.

**Choosing the layout** (`vg_to_label()`, `src/gen/vgen.c`; the analyses are in `src/gen/loops.c`):
- For a **loop start** (a label reached again by a backward jump), a pass over the body (`body_reach()`) finds how deep it reaches below the items it found at the start:
  - it uses the item under the TOS: **k = 2**, so that item stays in a register for the whole loop instead of being pushed and popped on every turn;
  - it uses only the TOS: **k = 1**;
  - it uses nothing below its own items, and calls no word: **k = 0**. A value left under a `DO` loop is pushed once before the loop, and the body has all the registers.
- On the **6809**, a loop that calls no word is compiled with each of several layouts, and the cheapest stays ([10.h.4](10h-6809.md#10h4-choosing-by-cost)).
- A loop whose body **calls a word** (or exits the word), and the labels of **`+LOOP`**, use **k = 1**: with a call, k = 2 would cost a push and a pop of the second register on every turn.
- Other labels take the layout of the first path: k = 2 if it has two or more items in registers, else what it has (0 or 1).
- A label reached only by jumps (the code before it ends in a jump) takes the layout already fixed for it, or k = 1.

**The test of a loop at its end** (`shape_code()`, `src/gen/loops.c`). In `BEGIN test WHILE body REPEAT`, the code of the test is put after the body when it has no jump of its own, so that a turn has one jump, the conditional one, instead of two. The loop is entered by a jump to the test. `--no-opt` keeps the order of the source, as in `COUNTUP` below.

**Before a call**, and before a return, only the operands of the last operation stay in registers: the items below them must go to memory anyway, and going first leaves their registers free (`spill_early()`).

**More registers.** A processor with more registers can give the engine a third and more (`VOps.more`): the 68000 has D2, used at the start of a loop whose body uses three items and at the labels inside it that the first path reaches with three items in registers ([10.c.4](10c-m68k.md#10c4-labels-flags-and-the-peephole-pass)); the 6502 has zr2 and zr3, for three and four ([10.e.4](10e-6502.md#10e4-labels-flags-and-the-peephole-pass)); the 8086 has DX, for three; the HD61700 has `$4` and `$6`, for three and four. A back end can also force k = 1 at its own labels: the LH5801's X is also its only pointer, so the labels that a `LOOP` with its cells in a frame branches back to keep only the TOS ([10.d.4](10d-lh5801.md#10d4-labels-flags-and-the-peephole-pass)).

The same loop, `BEGIN DUP WHILE SWAP 1+ SWAP 1- REPEAT`, keeps its two items in registers on every processor ([10.6](#106-side-by-side)).

## 10.5 Calls, frames and tail calls

Where a word's return address, its `>R` cells and its loop parameters go is the runtime model ([4.3](04-runtime-model.md#43-how-calls-are-compiled), [4.4](04-runtime-model.md#44-return-stack-loop-parameters)): on the Z80, one of five word classes ([4.a.3](04a-z80.md#4a3-how-calls-are-compiled)); on the other processors, a frame on the return stack (on the 6502, at `zfp`), static cells on the LH5801 and the 6502, or registers that calls keep on the HD61700, and no prologue or epilogue for a word that needs neither.

**Tail calls.** A call followed by the end of the word (`CALL w EXIT`), or by a jump to it, becomes a jump, so the called word returns directly to the caller: on the eZ80, the 68000, the LH5801, the 6502, the 6809 and the 8086 in every word that has no frame to free (`tail_ok()`), on the HD61700 in every word, after its registers are taken back, on the Z80 in its keep, leaf and ix words ([10.a.1](10a-z80.md#10a1-words-and-their-class)).

## 10.6 Side by side

What each back end does, beyond the engine:

| | Z80 | eZ80 | 68000 | LH5801 | 6502 | 6809 | 8086 | HD61700 |
|---|---|---|---|---|---|---|---|---|
| `+` `-` with a small constant | `inc`/`dec` up to 4 | `inc`/`dec` up to 4 | `addq`/`subq` up to 8 | `INC`/`DEC` up to 3 | `INC`/`DEC` for 1, the low byte alone below 256, the high byte alone for a multiple of 256 | `addd` `subd`, `leax n,x` | `inc`/`dec` up to 2 | `ADW`/`SBW` with `$30` up to 2, the low byte and its carry up to 255, the high byte alone for a multiple of 256 |
| `AND` `OR` `XOR` | byte by byte in A, skipping the bytes a constant leaves alone | a routine in registers; the low bytes in A, with a constant that leaves the top byte alone (the eZ80 cannot reach a register's top byte) | one instruction | byte by byte, only the bytes a constant changes | byte by byte, only the bytes a constant changes | byte by byte, only the bytes a constant changes | one instruction, on a register or on memory | one instruction on registers; with a constant, only the bytes it changes |
| `*` by a constant of at most 4 bits set, `/` `MOD` `/MOD` by a power of two | shifts and adds, in place | shifts and adds, in place | shifts and adds, in place | `*`: a routine; division: shifts, in place, up to 256 | shifts and adds, in place (at most 3 additions) | `*` by any constant: shifts and adds, or `MUL`, in place; division: shifts, in place | shifts and adds, in place (at most 8), `imul` on the 80186; by any other constant, `MUL` and `IDIV` in place | shifts and adds, in place, by 1, 4 or 8 bits at once |
| A `DO` loop's index in a register | BC, in an innermost loop whose body leaves BC alone, when that is cheaper | BC, in an innermost loop whose body calls no word; IY when that body has a `BEGIN` loop | D5, D4, D3: three nested loops whose bodies call no word, their limits in A4, A3, A2 | no: in static cells, or the frame of a recursive word; an address in a table is in X | zi0, zi1, zi2 in the zero page: the innermost three nested loops whose bodies call no word | Y, in an innermost loop whose body calls no word | DI, in an innermost loop whose body calls no word | all loops, nested ones too, also when the body calls words: five cells in `$20` to `$29` (`$16` to `$19` first in a word that calls nothing) |
| Items in registers at a loop's start | 2 | 2 | 3 | 2 (1 with a frame) | 4 | 2, chosen by cost | 3 | 4 |
| A constant limit | in the code | in the code | in an address register, or the code | in the code | in the code | in the code | in the code | in a register, or the code |
| Loops that count their turns, loops over tables on an address, `>R` in a register | yes: `djnz` or `dec bc`, `>R` in BC ([10.a.3](10a-z80.md#10a3-loops)) | the loops, yes: `djnz` or `dec bc`, an address in IY ([10.b.3](10b-ez80.md#10b3-loops)); `>R` in the frame | yes: `dbf` or `subq`/`bne`, an address in A4 to A2, as `>R` ([10.c.3](10c-m68k.md#10c3-loops)) | the loops, yes: a count of bytes, an address in X ([10.d.3](10d-lh5801.md#10d3-loops)); `>R` in cells | yes: `INC`/`BNE` up to 0, two `>R` values in zs0 and zs1 ([10.e.3](10e-6502.md#10e3-loops), [10.e.1](10e-6502.md#10e1-words-and-their-frame)) | yes: `leay -1,y`/`bne`, an address in Y with `,y++`, `>R` in Y ([10.h.3](10h-6809.md#10h3-loops)) | the loops, yes: `dec di`/`jne`, an address in DI ([10.f.3](10f-8086.md#10f3-loops)); `>R` in the frame | yes, in registers that calls keep ([10.g.3](10g-hd61700.md#10g3-loops)) |
| Peephole | push/pop pairs, copies back, jumps, redundant loads, `djnz`, `jr` with `--size` ([10.a.4](10a-z80.md#10a4-labels-and-the-peephole-pass)) | the TOS pushed then popped, popped then pushed, pushed then popped into DE, `ret cc`, one change of IX for several pushes, a value kept on SP, a reload after a store, `jr` and `djnz` ([10.b.4](10b-ez80.md#10b4-labels-and-the-peephole-pass)) | the TOS pushed and popped, an operation with an immediate, `@` at a constant address, a `tst` that the instruction before made useless, `(an)+` | a push and a pop, an `INC` undone by a `DEC`, a register saved on S, redundant loads of A | push/pop pairs, an `INX` undone by a `DEX`, `PHP`/`PLP` and `PLP`/`PHP` pairs, a `CMP #0` after a load, redundant loads of A, jumps to the next line ([10.e.4](10e-6502.md#10e4-labels-flags-and-the-peephole-pass)) | pushes and pops in one instruction, a test that the instruction before made useless, redundant loads, `,y++`, `PSHS CC`/`PULS CC` ([10.h.5](10h-6809.md#10h5-flags-and-the-peephole-pass)) | the pushes and pops of a group around one change of SI, a `test` that the instruction before made useless, a move back ([10.f.4](10f-8086.md#10f4-labels-flags-and-the-peephole-pass)) | pushes and pops of up to 4 cells in one instruction, a test that the instruction before made useless, a move back, `RTN cc`, a jump inside the operation before it ([10.g.4](10g-hd61700.md#10g4-labels-flags-and-the-peephole-pass)) |

The same word on each processor (`--no-opt`, so that it is not inlined), a loop that keeps both its items in registers ([10.4](#104-registers-at-labels)):

```forth
: COUNTUP ( a n -- a+n 0 ) BEGIN DUP WHILE SWAP 1+ SWAP 1- REPEAT ;
```

| Z80 | eZ80 | 68000 | LH5801 | 6502 | 6809 | 8086 | HD61700 |
|---|---|---|---|---|---|---|---|
| `pop ix`<br>`pop de`<br>**L0:** `ld a,h`<br>`or l`<br>`jp z,L1`<br>`inc de`<br>`dec hl`<br>`jp L0`<br>**L1:** `push de`<br>`jp (ix)` | `ld de,(ix+0)`<br>`lea ix,ix+3`<br>**L0:** `add hl,de`<br>`or a`<br>`sbc hl,de`<br>`jr z,L1`<br>`inc de`<br>`dec hl`<br>`jr L0`<br>**L1:** `lea ix,ix-3`<br>`ld (ix+0),de`<br>`ret` | `move.l (a6)+,d6`<br>**L0:** `tst.l d7`<br>`beq L1`<br>`addq.l #1,d6`<br>`subq.l #1,d7`<br>`bra L0`<br>**L1:** `move.l d6,-(a6)`<br>`rts` | `DEC U` / `LDE U`<br>`STA XL` / `LDA (U)` / `STA XH`<br>**L0:** `LDA YL`<br>`BZR K0`<br>`LDA YH`<br>**K0:** `BZS L1`<br>`INC X`<br>`DEC Y`<br>`BCH L0`<br>**L1:** `LDA XH` / `SIN U`<br>`LDA XL` / `SIN U`<br>`RTN` | `lda rt_dlo,x` / `sta zr1`<br>`lda rt_dhi,x` / `sta zr1+1`<br>`inx`<br>**L0:** `lda zr0`<br>`ora zr0+1`<br>`beq L1`<br>`inc zr1`<br>`bne K0`<br>`inc zr1+1`<br>**K0:** `lda zr0`<br>`bne K1`<br>`dec zr0+1`<br>**K1:** `dec zr0`<br>`jmp L0`<br>**L1:** `dex`<br>`lda zr1` / `sta rt_dlo,x`<br>`lda zr1+1` / `sta rt_dhi,x`<br>`rts` | `pulu x`<br>**L0:** `subd #0`<br>`beq L1`<br>`leax 1,x`<br>`subd #1`<br>`bra L0`<br>**L1:** `pshu x`<br>`rts` | `mov cx,[si]`<br>`inc si` / `inc si`<br>**L0:** `test bx,bx`<br>`je L1`<br>`inc cx`<br>`dec bx`<br>`jmp L0`<br>**L1:** `dec si` / `dec si`<br>`mov [si],cx`<br>`ret` | `PPUW $2`<br>**L0:** `ANCW $0,$0`<br>`JR Z,L1`<br>`ADW $2,$30`<br>`SBW $0,$30,JR L0`<br>**L1:** `PHUW $3`<br>`RTN` |

The benchmarks of [12](12-testing-the-compiler.md) (`python3 pkforth/tests/bench.py --target T`), in each simulator's cycles (T-states on the Z80) and the bytes of the program:

| Benchmark | Z80 | eZ80 | 68000 | LH5801 | 6502 | 6809 | 8086 | HD61700 |
|---|---|---|---|---|---|---|---|---|
| `fib` | 2,178,183 (67 bytes) | 1,138,336 (100) | 2,123,416 (92) | 4,268,690 (118) | 2,046,786 (166) | 886,582 (60) | 1,893,567 (90) | 3,874,689 (84) |
| `nqueens` | 1,187,717 (239) | 639,135 (363) | 901,900 (310) | 2,082,532 (420) | 745,815 (492) | 425,751 (235) | 680,852 (233) | 1,574,909 (291) |
| `sieve` | 3,237,980 (8,333) | 1,345,020 (8,406) | 1,797,994 (8,342) | 6,383,838 (8,513) | 1,679,444 (8,527) | 1,343,684 (8,342) | 1,309,780 (8,342) | 3,556,638 (8,373) |
| `bubble` | 12,969,421 (959) | 4,747,563 (1,297) | 5,034,920 (1,466) | 25,564,914 (1,411) | 6,342,347 (1,307) | 2,250,592 (884) | 5,178,953 (794) | 11,557,048 (947) |

The cycles of different processors do not compare as times: each machine's clock decides that (the Z80 of the PC-G850VS runs at 8 MHz, the eZ80 of the TI-84 Plus CE at 48 MHz). They compare the code: the eZ80 takes 46 % (`nqueens`) to 63 % (`bubble`) fewer cycles than the Z80, the 68000 from 3 % (`fib`) to 61 % (`bubble`) fewer, the LH5801, which computes a byte at a time through A, about twice as many, the 6502, a byte at a time too but on registers in its zero page, from 6 % (`fib`) to 51 % (`bubble`) fewer, and the 8086, with 16-bit operations and rich addresses, 13 % (`fib`) to 60 % (`sieve` and `bubble`) fewer. The HD61700 takes from 11 % fewer (`bubble`) to 78 % more (`fib`). The 6809, with a 16-bit accumulator and operands in memory, takes 59 % (`fib` and `sieve`) to 83 % (`bubble`) fewer.

## 10.7 BREAK checks

On a platform with a BREAK key, the engine puts the platform's check on every backward jump: `LOOP`, `+LOOP`, `REPEAT`, `AGAIN`, and the jump back of `UNTIL`. Not on calls, and not on forward jumps: a program cannot loop without passing one, and straight code pays nothing. The check is the platform's text (`src/platform.c`); today `g850` ([8.a.6](08a-g850.md#8a6-break)), `c64` ([8.j.5](08j-c64.md#8j5-break)), `fx890p` and `z1gr` ([8.m.6](08m-fx890p.md#8m6-break)), and `fx870p` and `vx4` ([8.o.6](08o-fx870p.md#8o6-break)) have one, and `--no-break` removes it ([4.7](04-runtime-model.md#47-break)).

## 10.8 The runtime routines

**In registers.** The runtime routines (multiplication, division, `TYPE`, floating point…) take their arguments in registers, so calling one needs no stack frame, and often no flush ([10.2](#102-the-virtual-stack)). The conventions are each processor's: [10.a.2](10a-z80.md#10a2-the-primitives) for the Z80, [4.e.3](04e-6502.md#4e3-calls-and-cells) for the 6502, [4.f.3](04f-8086.md#4f3-calls-and-frames) for the 8086, [4.g.3](04g-hd61700.md#4g3-calls-and-frames) for the HD61700, [4.h.3](04h-6809.md#4h3-calls-and-frames) for the 6809, and the headers of `rt/CPU/*.asm`. A float word is a call of its routine, inline ([6.4](06-float.md#64-where-the-code-is)).

**Linked routine by routine** (`gen_runtime()`, `src/gen/runtime.c`). The code is scanned for `rt_` names. Each module of `rt/CPU/` is cut at its labels, and a routine is included only when a name it defines is used, by the program or by a routine already included, until nothing new is needed. A routine that runs into the next one brings that one too (the back end's `falls_through()` tells). So a program that uses `UM*` but not `M*` gets only `rt_umstar` from the Z80's `umstar.asm`, and a program that prints but never divides does not get the division. Compared with including whole modules, this saves from about 100 bytes on the kit's Forth applications to about 780 on those that use BASIC's numbers (PC-G850VS).

**For speed or for size.** The multiplication and the division of the eZ80 and the division of the 68000 have two versions of some of their code in the module, a fast one and, with `--size`, a short one ([11.13](11-inside-the-compiler.md#1113-platforms-and-runtime-modules)).

## 10.9 What is not optimised yet

On every processor:
- Values are not kept in registers across a call: the model is flushed before it, and a variable read before a call and after it is loaded twice.
- At a loop's start, at most two values stay in registers (three on the 68000 and the 8086, four on the 6502 and the HD61700), and always the same registers.
- `UM/MOD`, `*/`, and `/` `MOD` `/MOD` by a variable go through the standard form and a routine.
- `+LOOP`'s index is in memory, but on the 6809, the 8086 and the HD61700.

Each processor's page lists its own gaps; what the target-independent part does not do yet is in [9.10](09-optimisations.md#910-what-is-not-optimised-yet).
