# 12. Processor optimisations

What the back ends do with the IR that [chapter 11](11-optimisations.md) produced, once the target-independent optimisations (inlining, folding, dead code, pure calls run at compile time) are done. Each processor has its own back end (`src/z80/`, `src/ez80/`, `src/m68k/`, `src/lh5801/`), and all four are built on one engine (`src/gen/`). This chapter describes what they share: the engine, and the ideas it puts to work on every processor. Each processor then has a page of its own:

| Page | Back end | Cells | What it adds |
|---|---|---|---|
| [12.a Z80](12a-z80.md) | `src/z80/` | 16 bits | five word classes, loops on BC that count down or run on an address, `>R` in BC, redundant loads, `djnz` and `jr` |
| [12.b eZ80](12b-ez80.md) | `src/ez80/` | 24 bits | the Z80's registers at 24 bits, the data stack at IX, a loop index in BC, the frame's base kept across labels |
| [12.c 68000](12c-m68k.md) | `src/m68k/` | 32 bits | six data registers for the stack, three at a loop's start, three loop indexes in registers, shifts for `*` `/` `MOD` |
| [12.d LH5801](12d-lh5801.md) | `src/lh5801/` | 16 bits | two registers, byte-wise arithmetic through A, static cells for words that are not recursive, flags kept across the moves that need A |

The runtime model that the code follows (where the TOS, the data stack and the return stack are) is each platform's ([chapter 4](04-runtime-model.md) for the Z80, and the processors' pages of [chapter 10](10-platforms.md)).

## 12.1 The engine and the back ends

A back end gives the engine its instructions, and the engine decides when to use them:

- **`src/gen/vgen.c`**, the engine: the virtual stack ([12.2](#122-the-virtual-stack)), the layouts at labels ([12.4](#124-registers-at-labels)), constant folding on the items it holds, the stack shuffles, and the walk over a word's IR. It calls the processor's operations through a table (`VOps`): push and pop a register, load a constant, move or exchange two registers, turn a condition into -1 or 0, jump, call.
- **`src/gen/loops.c`**: analyses of the IR that any back end can use: how deep a loop's body reaches into the stack, whether a value is certainly a flag (`below_is_flag()`), and which `DO` loops could run on an address.
- **`src/gen/runtime.c`**: the runtime routines, linked one by one ([12.8](#128-the-runtime-routines)). **`src/gen/output.c`**: the assembly text, labels from Forth names, data and strings.
- **The back end**, in three parts:
  - `CPU_gen.c`: the runtime model, the code of a word (prologue, epilogue, frame), the IR ops that are its own (`DO` loops, `I`, `>R` `R@` `R>`), and the peephole pass;
  - `CPU_opt.c` (`z80_arith.c`, `z80_mem.c`… on the Z80): the **fast path** of each primitive on the virtual stack, with its operands where they are;
  - `CPU_prim.c`: the **generic code** of each primitive, for the standard form of the stack. Every primitive has one, so a fast path only has to cover the common cases.

## 12.2 The virtual stack

The back end does not push every value. It keeps a model of the top of the data stack, up to 12 items, each one:
- **a register**; after `DUP` or `OVER` two items can be the same register;
- **a constant**: a number, or a symbol plus an offset (an address);
- **a condition**: a comparison's result that exists only in the flags, always the top item ([12.3](#123-comparisons-in-the-flags)).

The rest of the stack is in memory. The **standard form** is the TOS in its register and everything else in memory: the state at the start of a word, after a call, and before a primitive with no fast path.

| | Z80 | eZ80 | 68000 | LH5801 |
|---|---|---|---|---|
| The TOS | HL | HL | D7 | Y |
| The model's registers | HL DE BC | HL DE BC | D7 D6 D5 D4 D3 D2 | Y X |
| The rest of the data stack | at SP | at IX | at A6 | at U, growing up |

**Moving between the model and memory:**
- **Spill:** when a register is needed and none is free, the bottom item of the model is pushed.
- **Fill:** when an operation needs more items than the model holds, they are popped into free registers.
- **Flush:** the model is brought to the standard form, before a call and before a primitive's generic code.

Each primitive's **fast path** (`v_prim()`) either does the whole job on the model or gives up without changing anything; the generic code then takes over. The stack shuffles (`SWAP` `OVER` `ROT` `-ROT` `NIP` `TUCK` `DUP` `DROP` `2DUP` `2DROP`) usually emit nothing: only the model changes. Constants are folded a second time here, for values that only become constant after inlining. A constant address is used as one: `X @ 1+ X !` is a load from `X`, an increment and a store on every processor.

**Runtime calls without a flush.** `EMIT` `CR` `SPACE` `PAGE` call `rt_emit`, which keeps the registers the stack is in (every register, on the eZ80 and the 68000; BC, DE and HL on the Z80; X, Y and U on the LH5801), so the model stays as it is around the call.

## 12.3 Comparisons in the flags

A comparison does not build a -1/0 flag unless one is needed. It leaves a **condition** on the model, which `IF`, `WHILE` and `UNTIL` turn into one conditional jump. `0=` and `INVERT` of a condition invert it, at no cost; `DROP` of one costs nothing. Only when the value is needed (`<` then `.` or `!`) is the condition made -1 or 0. A `C@` followed by a test of a byte (`C@ 'X' =`, `C@ IF`) tests the byte without making a cell of it, on the Z80, the eZ80 and the LH5801.

The four processors do not have the same flags, so "less than" costs each a different sequence:

| | Z80 | eZ80 | 68000 | LH5801 |
|---|---|---|---|---|
| `=` `<>` | byte compares in A, or `sbc hl,rr` | `sbc hl,rr` / `add hl,rr`, which leaves HL as it was | `cmp`, `tst` | byte compares (`CPI XL,n`) |
| `U<` `U>` | the carry of a byte-wise subtraction in A | the carry of `sbc` | `cmp`, then `bcs`… | the carry of a byte-wise subtraction |
| `<` `>` | the subtraction, then `jp po` / `xor 80h` for the overflow: the sign flag | `add hl,hl` moves the sign into C, and `ccf` corrects an overflow | `cmp`, then `blt`… | no sign flag: `SHL` moves the sign into C, after `EAI 80h` on an overflow |
| The flags across moves | `ld`, `push`, `pop`, `ex` keep them | the same, and `lea` | a move sets them: `movem` and `exg` do not, and other moves save them in D0 (`move sr,d0` / `move d0,ccr`) | `LDA` changes Z: `TTA` / `PSH A` … `POP A` / `ATT` around it |

**Flags combined before `IF`.** On the Z80 and the 68000, `OR` and `AND` of two flags before an `IF` do not build a cell either: when the first operand is certainly a flag (`below_is_flag()`), the condition jumps directly, or is set into a byte (`Scc` on the 68000) and combined with the other's low byte.

## 12.4 Registers at labels

Forth's control structures join paths: at `THEN` both branches of an `IF` meet, and at `BEGIN` the loop comes back to its start. The model cannot be different on the two paths, so each label has a **layout**, fixed by the first path that reaches it: the whole stack in memory (k = 0), the TOS in its register (k = 1), or the TOS and the next item in registers (k = 2). Every other path to the label is made to match before it jumps, with moves that keep the flags of a conditional jump ([12.3](#123-comparisons-in-the-flags)).

The engine chooses the layout (`vg_to_label()`): for a loop's start, a pass over the body (`body_reach()`) finds how deep it reaches below the items it found there, so that an item it uses on every turn stays in a register for the whole loop instead of being pushed and popped each time; a loop whose body calls a word keeps only the TOS. The second register is DE on the Z80 and the eZ80, D6 on the 68000, X on the LH5801. A processor with more registers can give the engine a third and more (`VOps.more`): the 68000 has D2, used at the start of a loop whose body uses three items and at the labels inside it ([12.c.4](12c-m68k.md#12c4-labels-flags-and-the-peephole-pass)). The LH5801's X is also its only pointer, so the labels that its `LOOP` branches back to keep only the TOS when the loop's cells are in a frame.

The same loop, `BEGIN DUP WHILE SWAP 1+ SWAP 1- REPEAT`, keeps its two items in registers on every processor ([12.6](#126-side-by-side)).

## 12.5 Calls, frames and tail calls

A Forth word is a subroutine: `call`, `jsr` or `SJP`. Its return address goes on the processor's stack, which is the data stack on the Z80 and the return stack on the others:

- **Z80.** The data stack is SP, so the return address lies under the word's items. Each word gets the cheapest of five ways to deal with it: leave it there (keep), not touch SP (leaf), pop it into IX (ix), keep it in a static cell (static), or a frame on a memory return stack (rstack) ([12.a.1](12a-z80.md#12a1-word-classes)). Its `>R` cells and loop parameters are static cells, or in that frame.
- **eZ80, 68000, LH5801.** The data stack has a register of its own (IX, A6, U), and the return stack is SP (S on the LH5801). A word with `>R` cells or `DO` loops reserves a **frame** there, at a fixed offset from SP while the word runs; a word without them has no prologue and no epilogue at all. The LH5801, which has no indexed addressing, gives a word that is not recursive static cells instead, as the Z80 does ([12.d.1](12d-lh5801.md#12d1-words-and-their-frame)).

**Tail calls.** A call followed by the end of the word (`CALL w EXIT`) becomes a jump, so the called word returns directly to the caller: on the eZ80, the 68000 and the LH5801 in every word that has no frame to free (`tail_ok()`), on the Z80 in its keep, leaf and ix words ([12.a.2](12a-z80.md#12a2-tail-calls)).

## 12.6 Side by side

What each back end does, beyond the engine:

| | Z80 | eZ80 | 68000 | LH5801 |
|---|---|---|---|---|
| `+` `-` with a small constant | `inc`/`dec` up to 4 | `inc`/`dec` up to 4 | `addq`/`subq` up to 8 | `INC`/`DEC` up to 3 |
| `AND` `OR` `XOR` | byte by byte in A, skipping the bytes a constant leaves alone | a routine, but `AND` with a byte mask (the eZ80 cannot reach a register's top byte) | one instruction | byte by byte, only the bytes a constant changes |
| `*` by a constant of at most 4 bits set, `/` `MOD` `/MOD` by a power of two | shifts and adds, in place | a routine | shifts and adds, in place | a routine |
| A `DO` loop's index in a register | BC, in an innermost loop whose body leaves BC alone, when that is cheaper | BC, in an innermost loop whose body calls no word | D5, D4, D3: three nested loops whose bodies call no word | no: in static cells, or the frame of a recursive word |
| Items in registers at a loop's start | 2 | 2 | 3 | 2 (1 with a frame) |
| A constant limit | in the code | in the code | in the code | in the code |
| Loops counting down (`djnz`), loops over tables on an address, `>R` in BC | yes ([12.a.6](12a-z80.md#12a6-loops-and-the-return-stack)) | | | |
| Peephole | push/pop pairs, copies back, jumps, redundant loads, `djnz`, `jr` with `--size` ([12.a.10](12a-z80.md#12a10-assembly-peephole)) | the TOS pushed and popped, `ret cc` | the TOS pushed and popped, an operation with an immediate, `@` at a constant address, a `tst` that the instruction before made useless | a push and a pop, an `INC` undone by a `DEC` |

The same word on each processor (`--no-opt`, so that it is not inlined), a loop that keeps both its items in registers ([12.4](#124-registers-at-labels)):

```forth
: COUNTUP ( a n -- a+n 0 ) BEGIN DUP WHILE SWAP 1+ SWAP 1- REPEAT ;
```

| Z80 | eZ80 | 68000 | LH5801 |
|---|---|---|---|
| `pop ix`<br>`pop de`<br>**L0:** `ld a,h`<br>`or l`<br>`jp z,L1`<br>`inc de`<br>`dec hl`<br>`jp L0`<br>**L1:** `push de`<br>`jp (ix)` | `ld de,(ix+0)`<br>`lea ix,ix+3`<br>**L0:** `add hl,de`<br>`or a`<br>`sbc hl,de`<br>`jp z,L1`<br>`inc de`<br>`dec hl`<br>`jp L0`<br>**L1:** `lea ix,ix-3`<br>`ld (ix+0),de`<br>`ret` | `move.l (a6)+,d6`<br>**L0:** `tst.l d7`<br>`beq L1`<br>`addq.l #1,d6`<br>`subq.l #1,d7`<br>`bra L0`<br>**L1:** `move.l d6,-(a6)`<br>`rts` | `DEC U` / `LDE U`<br>`STA XL` / `LDA (U)` / `STA XH`<br>**L0:** `LDA YL`<br>`BZR K0`<br>`LDA YH`<br>**K0:** `BZS L1`<br>`INC X`<br>`DEC Y`<br>`BCH L0`<br>**L1:** `LDA XH` / `SIN U`<br>`LDA XL` / `SIN U`<br>`RTN` |

The benchmarks of [14](14-testing-the-compiler.md) (`python3 pkforth/tests/bench.py --target T`), in each simulator's cycles (T-states on the Z80) and the bytes of the program:

| Benchmark | Z80 | eZ80 | 68000 | LH5801 |
|---|---|---|---|---|
| `fib` | 2,265,743 (75 bytes) | 1,291,566 (116) | 2,167,196 (104) | 4,389,085 (130) |
| `nqueens` | 1,194,427 (245) | 775,967 (434) | 933,922 (322) | 2,183,553 (450) |
| `sieve` | 3,368,950 (8,339) | 1,702,856 (8,465) | 2,270,506 (8,374) | 6,814,690 (8,532) |
| `bubble` | 12,978,391 (968) | 6,559,709 (1,356) | 7,827,542 (1,506) | 30,022,211 (1,294) |

The cycles of different processors do not compare as times: each machine's clock decides that (the Z80 of the PC-G850VS runs at 8 MHz, the eZ80 of the TI-84 Plus CE at 48 MHz). They compare the code: the eZ80 and the 68000 take a third to a half fewer cycles than the Z80 on most of them, and the LH5801, which computes a byte at a time through A, about twice as many.

## 12.7 BREAK checks

On a platform with a BREAK key, the engine puts the platform's check on every backward jump: `LOOP`, `+LOOP`, `REPEAT`, `AGAIN`, and the jump back of `UNTIL`. Not on calls, and not on forward jumps: a program cannot loop without passing one, and straight code pays nothing. The check is the platform's text (`src/platform.c`); today only `--target g850` has one ([12.a.7](12a-z80.md#12a7-break-checks)), and `--no-break` removes it.

## 12.8 The runtime routines

**In registers.** The runtime routines (multiplication, division, `TYPE`, floating point…) take their arguments in registers, so calling one needs no stack frame, and often no flush ([12.2](#122-the-virtual-stack)). The conventions are each processor's: [12.a.9](12a-z80.md#12a9-runtime-routines-and-linking) for the Z80, and the headers of `rt/CPU/*.asm`. A float word is a call of its routine, inline ([6.4](06-float.md#64-where-the-code-is)).

**Linked routine by routine** (`gen_runtime()`, `src/gen/runtime.c`). The code is scanned for `rt_` names. Each module of `rt/CPU/` is cut at its labels, and a routine is included only when a name it defines is used, by the program or by a routine already included, until nothing new is needed. A routine that runs into the next one brings that one too (the back end's `falls_through()` tells). So a program that prints but never divides does not get the division.

## 12.9 What is not optimised yet

On every processor:
- Values are not kept in registers across a call: the model is flushed before it, and a variable read before a call and after it is loaded twice.
- At labels, at most two values stay in registers (three at a loop's start on the 68000).
- `UM/MOD`, `*/`, and `/` `MOD` `/MOD` by a variable go through the standard form and a routine.
- `+LOOP`'s index is in memory.

Each processor's page lists its own gaps; what the target-independent part does not do yet is in [11.10](11-optimisations.md#1110-what-is-not-optimised-yet).
