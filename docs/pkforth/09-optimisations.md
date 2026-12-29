# 9. Optimisations

pkforth's optimisations come in two layers, each with its own chapter:
- **This chapter** is the target-independent layer (`src/analyze/`). It works on the program itself, before any machine code exists: which words and data are kept, inlining, constant folding, rewriting the intermediate code, running pure words at compile time, and computing stack effects. It is the same for every target, and a back end for another processor would get it for free.
- **[Chapter 10](10-processor-optimisations.md)** is the code generators: the engine they share (which values stay in registers, comparisons left in the flags, tail calls), then a page for each processor ([Z80](10a-z80.md), [eZ80](10b-ez80.md), [68000](10c-m68k.md), [LH5801](10d-lh5801.md), [6502](10e-6502.md), [8086](10f-8086.md), [HD61700](10g-hd61700.md), [6809](10h-6809.md)): how calls are compiled, how comparisons and loops become its instructions, and its passes on the assembly text.

**Where the techniques come from.** Forth is a stack machine, like the Java virtual machine's bytecode or .NET's, and compiling it to registers is the problem the compilers of these virtual machines solve. pkforth uses their techniques:

| Technique | In stack-VM compilers | In pkforth |
|---|---|---|
| Simulating the stack at compile time | JIT compilers run the bytecode's operand stack abstractly, so that stack slots become registers and pushes and pops disappear; native-code Forth compilers keep the top stack items in registers the same way | the virtual stack of the back ends ([10.2](10-processor-optimisations.md#102-the-virtual-stack)) |
| Knowing each method's stack use | the JVM's verifier computes the stack depth at every instruction | the stack effect of every word ([9.9](#99-stack-effects)), which chooses how each word handles its return address and allows tail calls |
| Inlining and constant folding | JITs inline small methods and propagate constants through them | [9.4](#94-inlining) and [9.5](#95-constant-folding) |
| Rewriting instruction sequences | peephole rewriting of frequent bytecode sequences into one operation | IR rewriting ([9.6](#96-ir-rewriting)), comparisons left in the flags ([10.3](10-processor-optimisations.md#103-comparisons-in-the-flags)) |
| Loop optimisation | counted loops in registers, strength reduction of the induction variable | loop counters in registers (BC on the Z80), loops over tables that run on the address ([chapter 10](10-processor-optimisations.md) and each processor's page) |
| Redundant load elimination | a field or local read twice is loaded once | reloads of what a register holds are removed (the Z80's assembly passes, [10.a](10a-z80.md)) |

The difference is that pkforth compiles ahead of time and sees the whole program. A JIT inlines and specialises on what it has seen so far, and must keep guards and a way back for code loaded later or a call target that changes. pkforth knows every word and every caller: it removes what is never called ([9.3](#93-dead-code-removal)), inlines with no guard, and runs at compile time what depends only on constants ([9.8](#98-pure-calls-run-at-compile-time)). What it cannot use is a JIT's knowledge of the running program (the values actually seen, the hot paths); the benchmarks on the machine ([8.a-2 PC-G850VS performance](08a-2-g850-performance.md)) stand in for it.

This chapter works on the IR, so it is the same on every processor, but the code its examples show is the Z80's: they are real output of pkforth 0.9.0, compiled with `--target z80 --comments none`. The other processors' code for the same ideas is in their pages of chapter 10.

## 9.1 The stages, and how to watch them

| Stage | Where | What it does to the program |
|---|---|---|
| Front end | `src/front/` | Compiles each definition into IR, and runs the code outside definitions at once, in the evaluator ([9.2](#92-compile-time-execution)) |
| Reachability | `src/analyze/callgraph.c` | Keeps only what the entry word can reach ([9.3](#93-dead-code-removal)) |
| IR optimiser | `src/analyze/opt.c` | Inlining, folding, rewriting, pure calls ([9.4](#94-inlining) to [9.8](#98-pure-calls-run-at-compile-time)) |
| Reachability again | `src/analyze/callgraph.c` | Drops the words that are no longer called after inlining |
| Stack effects | `src/analyze/stackfx.c` | What each word does to the data stack, whether it can throw ([9.9](#99-stack-effects)) |
| Back end | `src/<cpu>/`, on `src/gen/` | Code generation with a virtual stack, loops in registers, the processor's assembly passes ([10](10-processor-optimisations.md)) |
| Linking | `src/gen/runtime.c` | Includes only the runtime routines the code uses, routine by routine ([10.8](10-processor-optimisations.md#108-the-runtime-routines)) |

How to see what happened:
- `--dump-ir` prints the optimised IR of every word that is kept. `--no-opt --dump-ir` prints it before optimisation.
- `--no-opt` turns off the IR optimiser (this chapter, except reachability and stack effects). The back end still does everything in [chapter 10](10-processor-optimisations.md).
- In the Z80's output, each word's header shows its class: `; ---- CLAMP0   (o3.fs)   [keep]` ([10.a](10a-z80.md)).
- `--comments code` writes, above each piece of code, the Forth words it came from ([3.4.1](03-how-a-program-is-compiled.md#341-source-comments)). Words folded away show up next to the code that used their result.

An example of this chapter's passes on their own. This program:

```forth
VARIABLE X
: BUMP ( -- ) X @ 1+ 1+ 1+ X ! ;
: SQ ( n -- n2 ) DUP * ;
: AREA ( w h -- a ) * ;
: MAIN  BUMP 5 SQ . 3 4 AREA . ;
```
Prints `25 12`.

has this IR for `MAIN` with `--no-opt`:

```
    CALL    BUMP
    LIT     5
    CALL    SQ
    CALL    .
    LIT     3
    LIT     4
    CALL    AREA
    CALL    .
    EXIT
```

and this one after the optimiser:

```
    LIT     data+188
    PRIM    @
    LIT     3
    PRIM    +
    LIT     data+188
    PRIM    !
    LIT     25
    CALL    .
    LIT     12
    CALL    .
    EXIT
```

`BUMP`, `SQ` and `AREA` were inlined; `5 SQ` and `3 4 AREA` were computed; `1+ 1+ 1+` became one `3 +`. The three words are no longer in the output at all. The back end then turns `X @ 3 + X !` into `ld de,(v_x)` / `inc de` / `inc de` / `inc de` / `ld (v_x),de`.

## 9.2 Compile-time execution

The code outside definitions does not go into the program: the front end runs it at once, in the compiler's evaluator ([3.1](03-how-a-program-is-compiled.md#31-compile-time-and-run-time)). So a table built with a loop at the top level, a `CONSTANT` computed from other constants, or `[ ... ] LITERAL` inside a definition costs nothing at run time: the program only gets the results, as data or as literals.

```forth
: SQUARES, ( n -- ) 0 DO I DUP * , LOOP ;
CREATE SQUARES  16 SQUARES,
: MAIN  SQUARES 6 CELLS + @ . ;
```
Prints `36`.

`SQUARES,` runs at compile time and is never used by the program, so it is not compiled ([9.3](#93-dead-code-removal)). `SQUARES` holds the 16 values as data (`defb 0, 0, 1, 0, 4, 0, 9, 0` …), and `MAIN` reads the seventh one with a single `ld de,(v_squares+12)`.

## 9.3 Dead-code removal

`analyze()` (`callgraph.c`) walks the program from the entry word (`MAIN`, `--entry`, or the last colon definition). Only what it reaches is compiled.

**Words.** A word is reached when a reached word calls it, or when a reached word or a kept data area uses its address (its xt, through `'`, `[']` or a table of xts built at compile time). A word whose xt is taken but that is not a colon definition (a constant, a variable, a value, a primitive) gets a small body made for it (`synth()`), so that `EXECUTE` can call it: `' BASE` becomes a body `BASE EXIT` (the primitive, then `EXIT`), and `' X` of a `VARIABLE` X a body `LIT X EXIT`. Primitives that touch the return stack, and compile-time-only words, cannot be executed through an xt; taking theirs is an error.

**Data.** The data space is cut into **areas**: one starts at the data of each `CREATE`, `VARIABLE`, `VALUE` or `DEFER`, and ends where the next one starts. The data allotted before the first of them is anonymous, and always kept. An area is kept when kept code or kept data uses an address inside it, and only then:
- **Pointers in data.** Every cell that the compiler knows holds an address (it was stored with `,` from an address, at compile time) is followed: a table of strings or of xts keeps what it points to.
- **One past the end.** A computed address on the boundary between two areas also keeps the area that ends there, because `HOLD-AREA 40 +` (the end of a buffer) is a normal way to point at a buffer.
- **A word's own address is exact.** The address that a `CREATE` word, a `VARIABLE` or a `VALUE` gives (and the one `TO` stores into) is the start of that word's own area, so it keeps that area only, even though it is also the end of the area before. With `CREATE A 100 ALLOT  CREATE B 2 ALLOT  : MAIN B @ . ;`, A's 100 bytes are left out; with `: TOP T 4 + ;`, T is kept (`tests/data_areas.fs` checks both). Once the optimiser has folded such an address with a number, the rule above applies again.

**Recursion.** `strongconnect()` finds the cycles of the call graph (Tarjan's algorithm). A word in a cycle is *recursive*: it is never inlined, and the back end gives it a return-stack frame if it needs one ([10.5](10-processor-optimisations.md#105-calls-frames-and-tail-calls)). `EXECUTE`, `CATCH` and calls to a `DEFER` word count as calls to every word whose xt is taken, so a word that can come back to itself through an xt is recursive too.

**What else is left out:**
- the memory return stack `rt_rp` and its setup, when no word is recursive and the program does not use `CATCH`;
- `rt_base` (the `BASE` variable) when nothing reads it, or when nothing can change it ([9.5](#95-constant-folding));
- the start code of what the program does not use: `rt_sp0` without `DEPTH` or `CLEAR`, and on the 6502 the frames' pointer `zfp` when no word is recursive;
- runtime routines no code calls ([10.8](10-processor-optimisations.md#108-the-runtime-routines));
- the static cells of a word (return address, `>R` cells, loop index and limit) that the final code never names.

After the IR optimiser, the walk is done again from scratch (`analyze_reset()`): the words that were inlined everywhere, and the data only they used, disappear.

## 9.4 Inlining

`optimize()` (`opt.c`) goes through the kept words in the order they were defined, so the words a definition calls have usually been optimised already; their size is measured on the optimised body. In each word, a call is replaced by the body of the called word when:
- the called word is a colon definition, not the word itself, and not recursive;
- it contains no compile-time construct (`DOES>`, `POSTPONE`, `COMPILE,`, a defining word); and
- its estimated size is **at most 32 bytes**, or it is **called only once** in the whole program, its xt is never taken, and its estimated size is at most 400 bytes.

On the Z80 and the LH5801, a word that has `>R` cells or loops is not inlined into a recursive word: its cells would move from static cells to the recursive word's frame, which these processors reach slowly (`slow_frames` in `src/cpu.c`). On the other processors a frame costs little, and the inlined word gains more than it loses.

Each word can inline at most 200 calls (a guard against blow-up), and the inlined code is examined again, so a word inlined into another brings its own small callees with it.

**The size estimate** is the sum of a cost for each IR op: the bytes of the Z80's code, used for every processor. It is rough on purpose: it only has to rank words.

| IR op | Bytes |
|---|---|
| `DUP` `DROP` `SWAP` `NIP` `1+` `1-` `2*` `CELLS` `CHAR+` `CHARS` `ALIGNED` | 1 |
| `OVER` `TUCK` `+` `2+` `2-` `CELL+` `2/` `C@` `C!` `2DROP` `FABS` | 2 |
| literal, call, `BRANCH`, `LEAVE` | 3 |
| `ROT` `-ROT` `2DUP` `@` `!` `-` `0=` `0<` `0<>` `EMIT` `CR` `SPACE`, `I`, `>R` `R>` `R@` | 4 |
| `0BRANCH` | 5 |
| `FNEGATE` | 4 |
| string literal, BREAK check | 6 |
| every other primitive or op | 8 |
| `FTRUNC` `FLOOR` `FROUND` `D>F` | 9 |
| `DO` | 10 |
| `F>D` | 12 |
| `F+` `F-` `F*` `F/` | 13 |
| `LOOP` `+LOOP` | 14 |

**How a body is inlined** (`inline_at()`):
- its labels and loop numbers are renumbered after the caller's;
- an `EXIT` in the middle becomes a jump to a label placed after the inlined code, and the final `EXIT` disappears;
- its `>R` cells are shifted by the number of cells the caller has on the return stack at that point (`rdepth_at()` follows the paths, because the branches of an `IF` may each do their own `R>`).

**Why it matters.** Beyond saving the call and return (on the Z80, 17 + 10 T-states, plus the class's entry and exit code), inlining puts the callee's code next to the caller's literals. Everything in the rest of this chapter then applies to it:

```forth
: CLAMP0 ( n -- n' ) DUP 0< IF DROP 0 THEN ;
: MAIN  -5 CLAMP0 .  7 CLAMP0 . ;
```
Prints `0 7`.

`-5 CLAMP0` folds to `0` and `7 CLAMP0` to `7`: `-5 0<` is a constant, so the `IF` takes one branch ([9.7](#97-control-flow)), and no code of `CLAMP0` is left.

## 9.5 Constant folding

A primitive whose operands are literals is replaced by its result (`fold1()`, `fold2()`):

| Operands | Primitives folded |
|---|---|
| two numbers | `+` `-` `*` `AND` `OR` `XOR` `LSHIFT` `RSHIFT` `=` `<>` `<` `>` `U<` `U>` `MAX` `MIN` `UMAX` `UMIN` `/` `MOD` |
| one number | `NEGATE` `INVERT` `ABS` `2*` `CELLS` `2/` `0=` `0<>` `0<` `0>` |
| a number or an address | `1+` `1-` `2+` `2-` `CELL+` `CHAR+` `CHARS` `ALIGNED` |

- **Arithmetic** is done at the target's cell width, as on the machine: with 16-bit cells, `32767 1+` folds to -32768. `/` and `MOD` round toward zero, as pkforth does at run time. A division by a literal 0 is not folded, so it fails at run time as it should.
- **Shifts** by the cell width or more give 0, as on the machine.
- **Addresses.** An address is a symbol plus an offset, so `BUF 10 +`, `BUF CELL+`, `X 1+` and `BUF 10 + 3 -` all fold into one constant `BUF+n`. An address plus a number, or minus a number, folds; two addresses are never added, and a number minus an address is not folded.

**`BASE`.** `BASE` is 10 when a program starts. When the kept code only reads it, with `BASE @`, and its address is nowhere else (no `BASE !`, `HEX` or `DECIMAL`, no `' BASE`, no `rt_base` in a `CODE` word), `BASE @` is the constant 10 (`fold_base()`). `.` then divides by 10 and needs no letters for its digits ([9.6](#96-ir-rewriting)), and `rt_base` is left out.

**Floats.** A float word on literal floats is folded too (`foldf()`): `F+` `F-` `F*` `F/` `FTRUNC` `FLOOR` `FROUND` `FNEGATE` `FABS` `D>F` `F>D`. The result is computed by the compiler's IEEE arithmetic ([11.8](11-inside-the-compiler.md#118-floating-point-at-compile-time)), so it is the bit pattern the machine would compute: `1E 3E F/` becomes the two cells of 0.3333333, and `1E 0E F/` those of infinity. Only `F>D` can fail: on a float that does not fit in a double it is not folded, and stays to raise -11 at run time.

## 9.6 IR rewriting

`peephole()` (`opt.c`) rewrites short sequences of IR ops. Together with folding and the control-flow pass ([9.7](#97-control-flow)), it runs again and again until nothing changes (at most 50 rounds), before inlining, after it, and after pure calls ([9.8](#98-pure-calls-run-at-compile-time)).

| Sequence | Becomes | Why |
|---|---|---|
| `0 +` `0 -` `0 OR` `0 XOR` `0 LSHIFT` `0 RSHIFT` `1 *` `1 /` `-1 AND` | nothing | identities |
| `1+ 1+`, `CELL+ 2+`, `5 + 3 -`, `1- 1+` … (any two additions of constants in a row) | one `n +`, or nothing when they cancel | the back end then emits one `add` or a few `inc` |
| `LIT x DUP` | `LIT x LIT x` | a constant is free to repeat |
| `LIT a LIT b SWAP` | `LIT b LIT a` | |
| `LIT x DROP`, `DUP DROP`, `OVER DROP` | nothing | |
| `SWAP SWAP`, `ROT ROT ROT`, `INVERT INVERT`, `NEGATE NEGATE` | nothing | |
| `SWAP DROP` | `NIP` | one op instead of two |
| `ROT ROT` | `-ROT` | |
| `DUP +`, `2 *` | `2*` | one shift or addition (`add hl,hl` on the Z80) |
| `0= 0=` | `0<>` | |
| `0<>` before `IF`, `WHILE` or `UNTIL` | nothing | the branch already tests for non-zero |
| `LIT n UM/MOD SWAP DUP LIT k >`, k at least n − 1 | `LIT n UM/MOD SWAP 0` | the remainder is below n: a decimal digit is never above 9 |

These patterns are common after inlining: a word that ends with `SWAP` called before one that starts with `SWAP`, a `DUP` whose copy the next word drops, a word that adds 1 called on `CELL+`.

## 9.7 Control flow

`flow()` (`opt.c`) cleans the branches:
- **Static branches.** `IF`, `WHILE` or `UNTIL` on a literal keeps only the branch that runs: a non-zero number, or an address (never 0), removes the test; a 0 turns it into a jump.
- **Unreachable code** after an unconditional jump, an `EXIT` or a `LEAVE`, up to the next label, is removed.
- **A jump to the next instruction** (with only labels in between) is removed.
- **Labels** that no jump or loop uses are removed.
- A word always ends with `EXIT`.

Fewer labels matter beyond the bytes saved: at a label the back end may keep only a few stack items in registers ([10.4](10-processor-optimisations.md#104-registers-at-labels)), so a label that disappears lets the virtual stack run on.

## 9.8 Pure calls run at compile time

A call preceded by literals is run by the compiler when the called word turns out to be **pure**: it computes only on the stack. The literals and the call are then replaced by the results (`fold_call()`):

```forth
: CUBE ( n -- n ) DUP DUP * * ;
: POLY ( n -- n ) DUP CUBE SWAP 3 * + 7 - 1+ 1+ 1+ ;
: FACT ( n -- n! ) DUP 2 < IF DROP 1 EXIT THEN DUP 1- RECURSE * ;
: MAIN  3 POLY .  5 FACT . ;
```
Prints `32 120`.
```
        push    hl
        ld      hl, 32          ; 3 POLY
        call    w_dot
        push    hl
        ld      hl, 120         ; 5 FACT
        call    w_dot
```

`POLY`, `CUBE` and `FACT` are not in the output. `FACT` is recursive, so it cannot be inlined, but it can be run: without other callers, it and its memory return stack disappear.

**What counts as pure.** The word is run by a small interpreter (`pure_run()`) that knows:
- literal numbers (not addresses);
- the primitives that can be folded ([9.5](#95-constant-folding)), floats included;
- the stack shuffles `DUP` `DROP` `SWAP` `OVER` `NIP` `TUCK` `ROT` `-ROT` `?DUP` `2DUP` `2DROP` `2SWAP` `2OVER`, and `WITHIN`;
- `IF`, `ELSE`, `BEGIN` loops, `DO` … `LOOP` and `+LOOP` with `I` and `LEAVE`, `EXIT`;
- `>R`, `R@` and `R>`;
- calls to other words, by the same rules, recursion included.

Anything else makes the attempt fail, and the call stays as it was: memory (`@`, `!`, a variable), output, `EXECUTE`, `THROW`, an address. Nothing needs to be declared: this is the idea of Mecrisp's *foldable* words, found automatically.

**Limits:**

| Limit | Value |
|---|---|
| literals taken as inputs | the last 8 before the call |
| results | 8 |
| stack depth while running | 64 cells |
| steps | 200,000 (stops endless loops) |
| call depth | 40 |
| `>R` cells and `DO` loops per word | 16 each |

The call does not need to use all the literals before it: those it never touches stay in the code. `1 2 3 SQ` keeps `LIT 1 LIT 2` and becomes `LIT 1 LIT 2 LIT 9`.

Pure calls are tried after inlining, then the IR is cleaned again. So a word too big to inline but pure, called with constants, still costs nothing.

## 9.9 Stack effects

`stack_effects()` (`stackfx.c`) computes, for every kept word:
- **min**: how deep below its entry it reaches on the data stack (-1: it takes one item of its caller);
- **net**: how the depth changes from entry to exit;
- **peek**: whether it, or a word it calls, looks at the stack by position (`DEPTH`, `PICK`, `SP@`, `SP!`, `CLEAR`);
- **throw**: whether it, or a word it calls, can throw (`THROW`, a BREAK check, a primitive flagged `PF_THROWS` such as `D>S` or `F/`).

It is a fixed point over all words. A word starts as *not known*; a call to a word not known yet cuts the path, as if it did not return. When all paths that end agree, the effect is *known*; a later round may only confirm it (or find a deeper min through a recursive path). The effect becomes *unknown* when something does not add up: a primitive with a variable effect (`?DUP` outside `?DUP IF`, `PICK`, `EXECUTE`, `CATCH`), two paths that meet with different depths, exits with different depths, or no settling after 50 rounds. `?DUP IF` is understood: the branch is taken with 0 consumed, the other path has the copy.

Nothing is changed here. Only the Z80 back end uses the result today: it chooses the cheapest way to handle each word's return address (its word classes, [10.a](10a-z80.md)) and allows tail calls in such words. The other back ends do not use it.


## 9.10 What is not optimised yet

- No common-subexpression elimination, and no value numbering: `X @ … X @` reads X twice.
- Words with `DOES>` bodies, and `DEFER` words, are never inlined.
- Pure calls need literal inputs: `X @ CUBE` is a real call even when X is never changed.

What the back ends do not do yet is in [10.9](10-processor-optimisations.md#109-what-is-not-optimised-yet) and on each processor's page.
