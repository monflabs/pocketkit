# 7. Reading the output

A generated file has these parts, in order:

1. **Header:** three comment lines (the version of pkforth, the entry word, the target), then `org`. The file includes nothing: the ROM addresses a target needs are defined in its runtime modules.
2. **Start-up and exit code** (`forth_start`, `rt_exit`), and the cells `rt_bsp`, `rt_sp0`, and `rt_rp` and `rt_bp` when they are used ([4.1](04-runtime-model.md#41-registers-and-stacks)).
3. **The words**, the entry word last. Each word starts with `; ---- NAME   (file:line)   [class]`; the classes are in [4.3](04-runtime-model.md#43-how-calls-are-compiled). Source comments follow the `--comments` option ([7.1](#71-source-comments)).
4. **`; ======== data`:** the data space built at compile time, with a label for each owning word.
5. **String literals** (`s_N`) and **static cells**: return addresses, `>R` cells and loop cells.
6. **`; ======== runtime library`:** the runtime routines that are used, copied with their comments, under a `; ---- module.asm` line for each module they come from. A module's routines that the program does not use are left out.
7. **`forth_end:`**

The labels follow these patterns:

| Label | Meaning |
|---|---|
| `w_name` | A word. Symbols in the name are spelled out: `.` → `w_dot`, `HOLD-AREA` → `v_hold_minus_area` |
| `w_name__N`, `w_name__kN` | Internal labels |
| `w_name__ret`, `__r0`, `__i0`, `__l0` | Static return address, `>R` cell, loop index, loop limit |
| `v_name` | Data owned by a `CREATE`, `VARIABLE`, `VALUE` or `BUFFER:` word |
| `s_N` | A string literal |
| `rt_…` | Runtime routines |

A long name is cut: a label is at most 64 characters (32 on the LH5801 and the PC-1500, TASM's limit), with `_2`, `_3`… when two names would give the same label.

The output assembles on its own: pkforth assembles it when `-o` names a `.bin` ([chapter 14](14-the-assembler.md)), and the Z80's also assembles with `z88dk-z80asm -b file.asm`. Each processor's output is in its maker's syntax, so that its usual tools and editors take it. For the PC-G850VS, `pocket build` also makes the `.hex` and `.txt` files to load.

## 7.1 Source comments

`--comments` chooses how much of the Forth source is copied into the asm. It changes only comment lines: the instructions are identical in all three modes.

- **`none`**: no source comments. The `; ---- NAME` header of each word stays.
- **`lines`** (the default): each source line appears once, as `; LINE  text`, above the first code it generates. When code from another line is inlined, that line's header appears as well.
- **`code`**: in addition, each piece of code is preceded by the exact Forth words that generated it, on a line starting with `;` and indented to the instruction column. Here is the end of `MAIN` of the [quick start](01-quick-start.md)'s `squares.fs`, compiled with `--comments code` for the default target:

```forth
: SQUARE ( n -- n*n ) DUP * ;
VARIABLE TOTAL
: MAIN ... CR ." SUM " TOTAL @ . ;
```
```
; 5  CR ." SUM " TOTAL @ . ;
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

How to read the `code` comments:

- **Delayed code.** Words that produce no code on their own are shown with the code that finally uses them. A literal or a variable address waits in the virtual stack ([11.3](11-z80-optimisations.md#113-virtual-stack)), so `3 STARS` appears as one comment above `push hl` / `ld hl,3` / `call w_stars`.
- **Folded words.** Words removed by constant folding or by a peephole stay in the comment of the word they were folded into. For example, `3 4 + .` appears above `ld hl,7` / `call w_dot`.
- **Inlined words.** Inlined words show the words of their own body, under their own line header. For example, `DUP * ;` from `SQUARE` appears inside `MAIN`. Words from different places that end up in one piece of code are separated by `|`.
- **Parsing words.** A parsing word is shown with what it parsed: `." SUM "`, `['] FOO`, `[CHAR] x`, `TO X`.
- **Repeats.** A word that produces several pieces of code, such as `LOOP` (the BREAK test, then the loop end), is printed once.
- **Removed code.** Code later removed by the assembly peephole can leave a comment with nothing under it.
