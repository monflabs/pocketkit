# 3. How a program is compiled

## 3.1 Compile time and run time

pkforth reads the source the way a Forth system would, from top to bottom:

- **Inside a definition** (`:` … `;`), words are compiled.
- **Outside a definition**, words are executed immediately by the compiler's evaluator.
  - The evaluator simulates the target's memory, with its cells and byte order.
  - This is where constants are computed, tables are built with `CREATE`, `,`, `C,` and `ALLOT`, `DOES>` words are defined, and your own `IMMEDIATE` words run.

```forth
: FILL-SQUARES 16 0 DO I I * , LOOP ;
CREATE SQUARES FILL-SQUARES          \ runs at compile time: 16 cells of data
1 2 + CONSTANT THREE                 \ computed at compile time
: MAIN SQUARES 5 CELLS + @ . ;       \ only this runs on the machine
```
Prints `25`.

After the whole source has been read, the **entry word** becomes the root of the program. Everything that can be reached from it is compiled to the target processor's code:
- words that are called,
- words whose execution token is taken with `'` or `[']`,
- `CREATE`/`VARIABLE`/`VALUE` data that is referenced, including addresses stored inside other data,
- the runtime modules that this code calls.

Anything that cannot be reached is not emitted. That includes the words of the prelude and the compile-time helper words, such as `FILL-SQUARES` above.

The data space built at compile time is copied into the output as data lines (`defb`, `dc.b` or `.byte`, by processor), with labels for every word that owns data. Pointers inside it, such as an address stored with `,` or an xt stored in a table, become symbolic references to labels, not fixed numbers, so the program can be placed at any `--org`.

## 3.2 Compile-time-only words

These words need the interpreter or the compile-time data space. They work outside definitions and inside `[ ... ]`. Using them in a word that runs on the machine is a compile error:

- `HERE` `ALLOT` `,` `C,` `ALIGN` `>BODY`, plus the defining words `:` `CREATE` `VARIABLE` `CONSTANT` `VALUE` `DEFER` `BUFFER:` when they are executed rather than compiled.
- `DOES>` and `POSTPONE`, when they appear in a word that is reachable from the entry word. Inside an `IMMEDIATE` word, or a defining word used only at compile time, they work normally.
- Interpreter words, which are rejected everywhere in compiled code:

  `EVALUATE` `INTERPRET` `REPL` `QUIT` `FIND` `FIND-WORD` `WORDS` `NUMBER` `PARSE` `PARSE-NAME` `PARSE-WORD` `WORD` `REFILL` `SOURCE` `>IN` `STATE` `FORGET` `MARKER` `ANEW` `:NONAME` `TEXT` `SKIPS` `NFA,` `CFA,` `CFA:,` `HIDE` `REVEAL` `LASTXT` `SEE` `DUMP` `?COMP` `?SYS` `FENCE` `CONTEXT` `CURRENT` `DEFINITIONS` `VOCABULARY` `FORTH` `UNUSED` `NAME>` `>NAME` `L>NAME` `NAME>STRING` `2,`

  At the moment the compile-time evaluator does not implement them either, so they cannot be used at the top level.

`HERE` can still be used to build a constant address: `[ HERE ] LITERAL`.

The error names the word and the reason. These come from three programs, `: MAIN HERE . ;`, `: MAIN S" 1" EVALUATE ;` and `: MK CREATE , DOES> @ ; : MAIN 5 MK ;`:

```
prog.fs:1:8: error: HERE is only available at compile time (outside definitions)
prog.fs:1:14: error: EVALUATE is an interpreter word: not available in compiled code
prog.fs:1:6: error: MK uses compile-time words (DOES>, POSTPONE, defining words) and cannot run on the machine
```

## 3.3 The prelude

Some Forth850 words are themselves written in Forth. They live in `lib/prelude.fs`, which is compiled before your program, followed by the platform's own prelude (`lib/targets/NAME/prelude.fs`, if it has one) and the float words of `--float` (`lib/float/`, [chapter 6](06-float.md)). Like everything else, a prelude word reaches the output only if the program uses it.

## 3.4 Reading the output

A generated file has these parts, in order:

1. **Header:** a few comment lines (the version of pkforth and the syntax, the registers of the stacks and the entry word, the target), then the processor's directives and `org`. The file includes nothing: the ROM addresses a target needs are defined in its runtime modules.
2. **Start-up and exit code** (`forth_start`, `rt_exit`), and the cells `rt_bsp` and `rt_sp0`, and the processor's others when they are used ([4.1](04-runtime-model.md#41-registers-and-stacks)).
3. **The words**, the entry word last. Each word starts with `; ---- NAME   (file)`, or `(pkforth's library)` for a word that pkforth defines, followed on the Z80 by its class, such as `[leaf]` ([4.a.3](04a-z80.md#4a3-how-calls-are-compiled)). Source comments follow the `--comments` option ([3.4.1](#341-source-comments)).
4. **`; ======== data`:** the data space built at compile time, with a label for each owning word.
5. **String literals** (`s_N`) and, on the Z80, the LH5801 and the 6502, the **static cells** of the words that are not recursive: return addresses (Z80), `>R` cells and loop cells.
6. **`; ======== runtime library`:** the runtime routines that are used, copied with their comments, under a `; ---- module.asm` line for each module they come from. A module's routines that the program does not use are left out.
7. **`forth_end:`**

The labels follow these patterns:

| Label | Meaning |
|---|---|
| `w_name` | A word. Symbols in the name are spelled out: `.` → `w_dot`, `HOLD-AREA` → `v_hold_minus_area` |
| `w_name__N`, `w_name__kN` | Internal labels |
| `w_name__ret`, `__r0`, `__i0`, `__l0` | On the Z80: static return address, `>R` cell, loop index, loop limit |
| `w_name__f` | On the LH5801 and the 6502: the static `>R` cells and loop cells of a word |
| `d_name` | On the 8086: the cell of a `DEFER` word, the address of its action |
| `v_name` | Data owned by a `CREATE`, `VARIABLE`, `VALUE` or `BUFFER:` word |
| `s_N` | A string literal |
| `rt_…` | Runtime routines |

A long name is cut: a label is at most 64 characters (32 on the LH5801 and the 6502, TASM's limit), with `_2`, `_3`… when two names would give the same label.

The output assembles on its own: pkforth assembles it when `-o` names a `.bin`, `.prg`, `.8xp`, `.9xz`, `.com` or `.z1` ([chapter 13](13-the-assembler.md)), and the Z80's also assembles with `z88dk-z80asm -b file.asm`. Each processor's output is in its maker's syntax, so that its usual tools and editors take it. For the PC-G850VS, `pocket build` also makes the `.hex` and `.txt` files to load.

### 3.4.1 Source comments

`--comments` chooses how much of the Forth source is copied into the asm. It changes only comment lines: the instructions are identical in all three modes.

- **`none`**: no source comments. The `; ---- NAME` header of each word stays.
- **`lines`** (the default): each source line appears as a comment above the first code it generates, and each word that is inlined is marked, as shown below.
- **`code`**: in addition, each piece of code is preceded by the exact Forth words that generated it, on a line starting with `;` and indented to the instruction column. Here is the end of `MAIN` of the [quick start](01-quick-start.md)'s `squares.fs`, compiled with `--comments code` for the default target:

```forth
: SQUARE ( n -- n*n ) DUP * ;
VARIABLE TOTAL
: MAIN ... CR ." SUM " TOTAL @ . ;
```
```
; CR ." SUM " TOTAL @ . ;
;       CR
        ld      a, 0Ah
        call    rt_emit
;       ." SUM "
        ld      bc, 4
        ld      de, s_2
        call    rt_type
;       TOTAL @
        ld      de, (v_total)
;       . ;
        push    hl
        ex      de, hl
        call    w_dot
        ld      ix, (w_main__ret)
        jp      (ix)
```

**Inlined words.** A small word, or one called once, is copied into its caller instead of being called ([9.4](09-optimisations.md)). Its code is then between `>>> Begin Inlining word: NAME` and `<<< End Inlining: NAME`, with where the word comes from: a source file, or pkforth's own library. In this program, `3 0 DO I 1+ . LOOP` inlines `.`, which inlines `(.)`:

```
; 3 0 DO  I 1+ .  LOOP CR ;
        ...                             the loop's start, I and 1+
; >>> Begin Inlining word: .   (pkforth's library)
; | : . DUP ABS (.) ;
        ...                             DUP and ABS
; | >>> Begin Inlining word: (.)   (pkforth's library)
; | | : (.) ( n u -- )
; | | [ HOLD-AREA (HOLD-SIZE) + 1- ] LITERAL BL OVER C! SWAP
        ...                             the digits
; | <<< End Inlining: (.)
; <<< End Inlining: .
; 3 0 DO  I 1+ .  LOOP CR ;   (continued)
        ...                             LOOP
```

- Each bar `|` is one inlined word around the code.
- The first line behind the bars is the word's definition, often with its stack effect.
- `(continued)` marks a line already shown, when the code comes back to it after an inlined word.
- An inlined word that gives no code, such as a constant folded into its user, has no block.
- A value computed before a word may be loaded inside its block, where it is first needed.

How to read the `code` comments:

- **Delayed code.** Words that produce no code on their own are shown with the code that finally uses them. A literal or a variable address waits in the virtual stack ([10.2](10-processor-optimisations.md#102-the-virtual-stack)), so `3 STARS` appears as one comment above `push hl` / `ld hl,3` / `call w_stars`.
- **Folded words.** Words removed by constant folding or by a peephole stay in the comment of the word they were folded into. For example, `3 4 + .` appears above `ld hl,7` / `call w_dot`.
- **Inlined words.** Inlined words show the words of their own body, behind the bars of their block. Words from different places that end up in one piece of code are separated by `|`.
- **Parsing words.** A parsing word is shown with what it parsed: `." SUM "`, `['] FOO`, `[CHAR] x`, `TO X`.
- **Repeats.** A word that produces several pieces of code, such as `LOOP` on the PC-G850 (the BREAK test, then the loop end), is printed once.
- **Removed code.** Code later removed by the assembly peephole can leave a comment, or a block of an inlined word, with nothing under it.
