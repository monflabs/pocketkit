# 11. Optimisations

pkforth's optimisations come in two layers, each with its own chapter:
- **This chapter** is the target-independent layer (`src/analyze/`). It works on the program itself, before any machine code exists: which words and data are kept, inlining, constant folding, rewriting the intermediate code, running pure words at compile time, and computing stack effects. It is the same for every target, and a back end for another processor would get it for free.
- **[Chapter 12](12-processor-optimisations.md)** is the code generators: the engine they share (which values stay in registers, comparisons left in the flags, tail calls), then a page for each processor ([Z80](12a-z80.md), [eZ80](12b-ez80.md), [68000](12c-m68k.md), [LH5801](12d-lh5801.md)): how calls are compiled, how comparisons and loops become its instructions, and its passes on the assembly text.

**Where the techniques come from.** Forth is a stack machine, like the Java virtual machine's bytecode or .NET's, and compiling it to registers is the problem the compilers of these virtual machines solve. pkforth uses their techniques:

| Technique | In stack-VM compilers | In pkforth |
|---|---|---|
| Simulating the stack at compile time | JIT compilers run the bytecode's operand stack abstractly, so that stack slots become registers and pushes and pops disappear; native-code Forth compilers keep the top stack items in registers the same way | the virtual stack of the back end ([12.a.3](12a-z80.md#12a3-virtual-stack)) |
| Knowing each method's stack use | the JVM's verifier computes the stack depth at every instruction | the stack effect of every word ([11.9](#119-stack-effects)), which chooses how each word handles its return address and allows tail calls |
| Inlining and constant folding | JITs inline small methods and propagate constants through them | [11.4](#114-inlining) and [11.5](#115-constant-folding) |
| Rewriting instruction sequences | peephole rewriting of frequent bytecode sequences into one operation | IR rewriting ([11.6](#116-ir-rewriting)), compare-and-branch ([12.a.4](12a-z80.md#12a4-compare-and-branch)) |
| Loop optimisation | counted loops in registers, strength reduction of the induction variable | loop counters in BC, loops over tables that run on the address ([12.a.6](12a-z80.md#12a6-loops-and-the-return-stack)) |
| Redundant load elimination | a field or local read twice is loaded once | reloads of what a register holds are removed ([12.a.10](12a-z80.md#12a10-assembly-peephole)) |

The difference is that pkforth compiles ahead of time and sees the whole program. A JIT inlines and specialises on what it has seen so far, and must keep guards and a way back for code loaded later or a call target that changes. pkforth knows every word and every caller: it removes what is never called ([11.3](#113-dead-code-removal)), inlines with no guard, and runs at compile time what depends only on constants ([11.8](#118-pure-calls-run-at-compile-time)). What it cannot use is a JIT's knowledge of the running program (the values actually seen, the hot paths); the benchmarks on the machine ([10.3 PC-G850VS performance](platforms/g850-performance.md)) stand in for it.

All the examples below are real output of pkforth 0.8.0. They were compiled with `--comments none` to keep them short; most use `--target z80`, and those that show BREAK checks use `--target g850`.

## 11.1 The stages, and how to watch them

| Stage | Where | What it does to the program |
|---|---|---|
| Front end | `src/front/` | Compiles each definition into IR, and runs the code outside definitions at once, in the evaluator ([11.2](#112-compile-time-execution)) |
| Reachability | `src/analyze/callgraph.c` | Keeps only what the entry word can reach ([11.3](#113-dead-code-removal)) |
| IR optimiser | `src/analyze/opt.c` | Inlining, folding, rewriting, pure calls ([11.4](#114-inlining) to [11.8](#118-pure-calls-run-at-compile-time)) |
| Reachability again | `src/analyze/callgraph.c` | Drops the words that are no longer called after inlining |
| Stack effects | `src/analyze/stackfx.c` | What each word does to the data stack, whether it can throw ([11.9](#119-stack-effects)) |
| Z80 back end | `src/z80/` | Code generation with a virtual stack, word classes, loops in registers, assembly peephole ([12](12-processor-optimisations.md)) |
| Linking | `src/gen/runtime.c` | Includes only the runtime routines the code uses, routine by routine ([12.a.9](12a-z80.md#12a9-runtime-routines-and-linking)) |

How to see what happened:
- `--dump-ir` prints the optimised IR of every word that is kept. `--no-opt --dump-ir` prints it before optimisation.
- `--no-opt` turns off the IR optimiser (this chapter, except reachability and stack effects). The back end still does everything in [chapter 12](12-processor-optimisations.md).
- In the output, each word's header shows its class: `; ---- CLAMP0   (o3.fs:2)   [keep]` ([12.a.1](12a-z80.md#12a1-word-classes)).
- `--comments code` writes, above each piece of code, the Forth words it came from ([8.1](08-reading-the-output.md#81-source-comments)). Words folded away show up next to the code that used their result.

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
    LIT     data+76
    PRIM    @
    LIT     3
    PRIM    +
    LIT     data+76
    PRIM    !
    LIT     25
    CALL    .
    LIT     12
    CALL    .
    EXIT
```

`BUMP`, `SQ` and `AREA` were inlined; `5 SQ` and `3 4 AREA` were computed; `1+ 1+ 1+` became one `3 +`. The three words are no longer in the output at all. The back end then turns `X @ 3 + X !` into `ld de,(v_x)` / `inc de` / `inc de` / `inc de` / `ld (v_x),de`.

## 11.2 Compile-time execution

The code outside definitions does not go into the program: the front end runs it at once, in the compiler's evaluator ([3.1](03-how-a-program-is-compiled.md#31-compile-time-and-run-time)). So a table built with a loop at the top level, a `CONSTANT` computed from other constants, or `[ ... ] LITERAL` inside a definition costs nothing at run time: the program only gets the results, as data or as literals.

```forth
: SQUARES, ( n -- ) 0 DO I DUP * , LOOP ;
CREATE SQUARES  16 SQUARES,
: MAIN  SQUARES 6 CELLS + @ . ;
```
Prints `36`.

`SQUARES,` runs at compile time and is never used by the program, so it is not compiled ([11.3](#113-dead-code-removal)). `SQUARES` holds the 16 values as data (`defb 0, 0, 1, 0, 4, 0, 9, 0` …), and `MAIN` reads the seventh one with a single `ld de,(v_squares+12)`.

## 11.3 Dead-code removal

`analyze()` (`callgraph.c`) walks the program from the entry word (`MAIN`, `--entry`, or the last colon definition). Only what it reaches is compiled.

**Words.** A word is reached when a reached word calls it, or when a reached word or a kept data area uses its address (its xt, through `'`, `[']` or a table of xts built at compile time). A word whose xt is taken but that is not a colon definition (a constant, a variable, a value, a primitive) gets a small body made for it (`synth()`), so that `EXECUTE` can call it: `' BASE` becomes a body `BASE EXIT` (the primitive, then `EXIT`), and `' X` of a `VARIABLE` X a body `LIT X EXIT`. Primitives that touch the return stack, and compile-time-only words, cannot be executed through an xt; taking theirs is an error.

**Data.** The data space is cut into **areas**: one starts at the data of each `CREATE`, `VARIABLE`, `VALUE` or `DEFER`, and ends where the next one starts. The data allotted before the first of them is anonymous, and always kept. An area is kept when kept code or kept data uses an address inside it, and only then:
- **Pointers in data.** Every cell that the compiler knows holds an address (it was stored with `,` from an address, at compile time) is followed: a table of strings or of xts keeps what it points to.
- **One past the end.** A computed address on the boundary between two areas also keeps the area that ends there, because `HOLD-AREA 40 +` (the end of a buffer) is a normal way to point at a buffer.
- **A word's own address is exact.** The address that a `CREATE` word, a `VARIABLE` or a `VALUE` gives (and the one `TO` stores into) is the start of that word's own area, so it keeps that area only, even though it is also the end of the area before. With `CREATE A 100 ALLOT  CREATE B 2 ALLOT  : MAIN B @ . ;`, A's 100 bytes are left out; with `: TOP T 4 + ;`, T is kept (`tests/data_areas.fs` checks both). Once the optimiser has folded such an address with a number, the rule above applies again.

**Recursion.** `strongconnect()` finds the cycles of the call graph (Tarjan's algorithm). A word in a cycle is *recursive*: it is never inlined, and the back end gives it a return-stack frame if it needs one ([12.a.1](12a-z80.md#12a1-word-classes)). `EXECUTE`, `CATCH` and calls to a `DEFER` word count as calls to every word whose xt is taken, so a word that can come back to itself through an xt is recursive too.

**What else is left out:**
- the memory return stack `rt_rp` and its setup, when no word is recursive and the program does not use `CATCH`;
- `rt_base` (the `BASE` variable) when nothing reads it;
- runtime modules no code calls ([12.a.9](12a-z80.md#12a9-runtime-routines-and-linking));
- the static cells of a word (return address, `>R` cells, loop index and limit) that the final code never names ([12.a.6](12a-z80.md#12a6-loops-and-the-return-stack)).

After the IR optimiser, the walk is done again from scratch (`analyze_reset()`): the words that were inlined everywhere, and the data only they used, disappear.

## 11.4 Inlining

`optimize()` (`opt.c`) goes through the kept words in the order they were defined, so the words a definition calls have usually been optimised already; their size is measured on the optimised body. In each word, a call is replaced by the body of the called word when:
- the called word is a colon definition, not the word itself, and not recursive;
- it contains no compile-time construct (`DOES>`, `POSTPONE`, `COMPILE,`, a defining word); and
- its estimated size is **at most 32 bytes**, or it is **called only once** in the whole program, its xt is never taken, and its estimated size is at most 400 bytes.

Each word can inline at most 200 calls (a guard against blow-up), and the inlined code is examined again, so a word inlined into another brings its own small callees with it.

**The size estimate** is the sum of a cost for each IR op. It is rough on purpose: it only has to rank words.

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

**Why it matters.** Beyond saving the call and return (17 + 10 T-states, plus the class's entry and exit code), inlining puts the callee's code next to the caller's literals. Everything in the rest of this chapter then applies to it:

```forth
: CLAMP0 ( n -- n' ) DUP 0< IF DROP 0 THEN ;
: MAIN  -5 CLAMP0 .  7 CLAMP0 . ;
```
Prints `0 7`.

`-5 CLAMP0` folds to `0` and `7 CLAMP0` to `7`: `-5 0<` is a constant, so the `IF` takes one branch ([11.7](#117-control-flow)), and no code of `CLAMP0` is left.

## 11.5 Constant folding

A primitive whose operands are literals is replaced by its result (`fold1()`, `fold2()`):

| Operands | Primitives folded |
|---|---|
| two numbers | `+` `-` `*` `AND` `OR` `XOR` `LSHIFT` `RSHIFT` `=` `<>` `<` `>` `U<` `U>` `MAX` `MIN` `UMAX` `UMIN` `/` `MOD` |
| one number | `NEGATE` `INVERT` `ABS` `2*` `CELLS` `2/` `0=` `0<>` `0<` `0>` |
| a number or an address | `1+` `1-` `2+` `2-` `CELL+` `CHAR+` `CHARS` `ALIGNED` |

- **Arithmetic** is done on 16-bit cells, as on the machine: `32767 1+` folds to -32768. `/` and `MOD` round toward zero, as pkforth does at run time. A division by a literal 0 is not folded, so it fails at run time as it should.
- **Shifts** of 16 or more give 0, as on the machine.
- **Addresses.** An address is a symbol plus an offset, so `BUF 10 +`, `BUF CELL+`, `X 1+` and `BUF 10 + 3 -` all fold into one constant `BUF+n`. An address plus a number, or minus a number, folds; two addresses are never added, and a number minus an address is not folded.

**Floats.** A float word on literal floats is folded too (`foldf()`): `F+` `F-` `F*` `F/` `FTRUNC` `FLOOR` `FROUND` `FNEGATE` `FABS` `D>F` `F>D`. The result is computed by the compiler's IEEE arithmetic ([13.8](13-inside-the-compiler.md#138-floating-point-at-compile-time)), so it is the bit pattern the machine would compute: `1E 3E F/` becomes the two cells of 0.3333333, and `1E 0E F/` those of infinity. Only `F>D` can fail: on a float that does not fit in a double it is not folded, and stays to raise -11 at run time.

## 11.6 IR rewriting

`peephole()` (`opt.c`) rewrites short sequences of IR ops. Together with folding and the control-flow pass ([11.7](#117-control-flow)), it runs again and again until nothing changes (at most 50 rounds), before inlining, after it, and after pure calls ([11.8](#118-pure-calls-run-at-compile-time)).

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
| `DUP +`, `2 *` | `2*` | `add hl,hl` |
| `0= 0=` | `0<>` | |
| `0<>` before `IF`, `WHILE` or `UNTIL` | nothing | the branch already tests for non-zero |

These patterns are common after inlining: a word that ends with `SWAP` called before one that starts with `SWAP`, a `DUP` whose copy the next word drops, a word that adds 1 called on `CELL+`.

## 11.7 Control flow

`flow()` (`opt.c`) cleans the branches:
- **Static branches.** `IF`, `WHILE` or `UNTIL` on a literal keeps only the branch that runs: a non-zero number, or an address (never 0), removes the test; a 0 turns it into a jump.
- **Unreachable code** after an unconditional jump, an `EXIT` or a `LEAVE`, up to the next label, is removed.
- **A jump to the next instruction** (with only labels in between) is removed.
- **Labels** that no jump or loop uses are removed.
- A word always ends with `EXIT`.

Fewer labels matter beyond the bytes saved: at a label the back end may keep only two stack items in registers ([12.a.5](12a-z80.md#12a5-registers-across-branches-and-loops)), so a label that disappears lets the virtual stack run on.

## 11.8 Pure calls run at compile time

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
- the primitives that can be folded ([11.5](#115-constant-folding)), floats included;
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

## 11.9 Stack effects

`stack_effects()` (`stackfx.c`) computes, for every kept word:
- **min**: how deep below its entry it reaches on the data stack (-1: it takes one item of its caller);
- **net**: how the depth changes from entry to exit;
- **peek**: whether it, or a word it calls, looks at the stack by position (`DEPTH`, `PICK`, `SP@`, `SP!`, `CLEAR`);
- **throw**: whether it, or a word it calls, can throw (`THROW`, a BREAK check, a primitive flagged `PF_THROWS` such as `D>S` or `F/`).

It is a fixed point over all words. A word starts as *not known*; a call to a word not known yet cuts the path, as if it did not return. When all paths that end agree, the effect is *known*; a later round may only confirm it (or find a deeper min through a recursive path). The effect becomes *unknown* when something does not add up: a primitive with a variable effect (`?DUP` outside `?DUP IF`, `PICK`, `EXECUTE`, `CATCH`), two paths that meet with different depths, exits with different depths, or no settling after 50 rounds. `?DUP IF` is understood: the branch is taken with 0 consumed, the other path has the copy.

Nothing is changed here. The Z80 back end uses the result to choose the cheapest way to handle the return address ([12.a.1](12a-z80.md#12a1-word-classes)) and to allow tail calls in such words ([12.a.2](12a-z80.md#12a2-tail-calls)). Another back end would use it the same way.

## 11.10 What is not optimised yet

- No common-subexpression elimination, and no value numbering: `X @ … X @` reads X twice.
- Words with `DOES>` bodies, and `DEFER` words, are never inlined.
- Pure calls need literal inputs: `X @ CUBE` is a real call even when X is never changed.

What the back ends do not do yet is in [12.9](12-processor-optimisations.md#129-what-is-not-optimised-yet) and on each processor's page.
