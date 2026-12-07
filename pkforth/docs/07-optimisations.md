# 7. Optimisations

The optimisations run in three layers. Each one can be checked in the output.

## 7.1 Dead-code removal

- **Words:** only words reachable from the entry word are compiled. That includes words reached through an xt in a table built at compile time.
- **Data:** data areas are kept only if something reachable refers to them, or a pointer inside other kept data does.
- **Cells:** a static return-address slot, `>R` cell or loop index/limit cell is emitted only if the final code still names it. Cells replaced by BC ([7.6](#76-loops-and-the-return-stack)) cost no memory.
- **Runtime modules** (`rt/z80/*.asm`, plus the target's `rt/<name>/*.asm`) are linked by name. Each module lists in its header what it provides and what it needs, and a module is included only if the generated code calls one of its routines.

## 7.2 Inlining

A call to a colon definition is replaced by the word's body:
- when the body's estimated size is **32 bytes or less**, or
- when the word is **called only once** and its xt is never taken (up to 400 bytes).

Recursive words, and words containing compile-time constructs, are not inlined. Words used only through inlining disappear from the output. Inlining happens before the other IR optimisations, so constants passed in as arguments fold into the body:

```forth
: CLAMP0 ( n -- n' ) DUP 0< IF DROP 0 THEN ;
: MAIN -5 CLAMP0 . ;
```
```
        push    hl
        ld      hl, 0           ; -5 CLAMP0 folded to 0
        call    w_dot
```

## 7.3 IR optimisations (target-independent)

`src/analyze/opt.c` repeats these until nothing changes:

- **Constant folding** of every primitive that has literal operands, for example `3 4 +` → `7`, `$FF00 8 RSHIFT` → `255`, `5 0<` → `0`. Division by a literal 0 is not folded, so it still fails at run time.
- **Address arithmetic:** an address is a label plus an offset, so `BUF 10 +`, `BUF CELL+` or `X 1+` fold into one constant `BUF+10`. Subtracting a number works too; two addresses are never added.
- **Algebraic identities:** `0 +`, `0 -`, `0 OR`, `0 XOR`, `0 LSHIFT`, `0 RSHIFT`, `1 *`, `1 /` and `-1 AND` are removed. `DUP +` becomes `2*`, `2 *` becomes `2*`, and `1 +` becomes `1+`.
- **Stack shuffles:**
  - `LIT DROP`, `DUP DROP`, `OVER DROP`, `SWAP SWAP`, `ROT ROT ROT`, `INVERT INVERT` and `NEGATE NEGATE` are removed.
  - `SWAP DROP` becomes `NIP`, and `ROT ROT` becomes `-ROT`.
  - `LIT x DUP` becomes `LIT x LIT x`.
  - `LIT a LIT b SWAP` becomes `LIT b LIT a`.
- **Flags:** `0= 0=` becomes `0<>`, and `0<>` just before `IF`, `WHILE` or `UNTIL` is removed, since the branch already tests for non-zero.
- **Added constants merge:** `1+ 1+ 1+`, `CELL+ 2+` and `5 + 3 -` become one addition (`LIT 3 +`, `LIT 4 +`, `LIT 2 +`), or disappear when they cancel.
- **Static branches:** `IF` on a constant keeps one branch. An address counts as true, since it is never 0.
- **Dead code** after `EXIT`, after an unconditional branch or after `LEAVE` is removed, along with jumps to the next instruction and labels nothing uses.

**Pure calls run at compile time.** A call whose inputs are all literals is executed by the compiler when the called word turns out to be *pure*, and the call is replaced by its results. Pure means the word computes only on the stack, using:
- arithmetic, logic and comparisons,
- stack shuffles, `>R` and `R>`,
- branches and `DO` loops,
- calls to other pure words, including recursion.

Anything else (memory, output, `EXECUTE`, `THROW`, addresses) makes the attempt fail, and the call stays. A step limit stops endless loops. This is the same idea as Mecrisp's *foldable* words, except that nothing needs to be declared:

```forth
: CUBE ( n -- n ) DUP DUP * * ;
: POLY ( n -- n ) DUP CUBE SWAP 3 * + 7 - 1+ 1+ 1+ ;
: FACT ( n -- n! ) DUP 2 < IF DROP 1 EXIT THEN DUP 1- RECURSE * ;
: MAIN 3 POLY . 5 FACT . ;
```
```
        push    hl
        ld      hl, 32          ; 3 POLY
        call    w_dot
        push    hl
        ld      hl, 120         ; 5 FACT
        call    w_dot
```

`POLY`, `CUBE` and `FACT` are not emitted at all. Without other callers, the recursive `FACT` and its memory return stack disappear from the program.

## 7.4 Virtual stack (direct compilation)

The Z80 back end does not push every value. It keeps a model of the top of the stack where each item is one of:
- **a register:** HL, DE or BC; two items can share one register after `DUP`,
- **a constant:** a number or a label plus an offset,
- **a condition:** a comparison result still in the CPU flags, possible only on top of the stack.

Primitives operate on this model and emit only the instructions they really need. Stack shuffles (`SWAP`, `ROT`, `OVER`, `NIP`, `TUCK`, `2DUP`, …) usually emit nothing: only the model changes. Values go to memory only where needed:
- before a call to another Forth word, where the stack is put into its standard form (TOS in HL, the rest on SP),
- when all three registers are in use.

At labels, the stack keeps up to two items in registers ([7.7](#77-registers-across-branches-and-loops)). The model is used for:

| Forth | Code |
|---|---|
| `X @ 1+ X !` | `ld de,(v_x)` / `inc de` / `ld (v_x),de` |
| `n +` with a small n | `inc hl` (×n), or `ld de,n` / `add hl,de` |
| `CONST !` / `CONST @` | `ld (addr),hl` / `ld hl,(addr)` |
| `a b AND` with a constant | per-byte `and`, skipping bytes that are 00h or FFh |
| `256 *`, `2*` | `ld h,l` / `ld l,0`; `add hl,hl` |
| `'*' EMIT` | `ld a,42` / `call rt_emit` (no stack traffic) |
| `S" text" TYPE` | `ld de,s_N` / `ld bc,len` / `call rt_type` |
| `LIT @ LIT !` | through a free register; HL is not disturbed |
| `addr C@`, `addr C!` with a constant address | `ld a,(addr)`; `ld (addr),a`, with `ld a,n` for a constant byte |
| `@`, `C@`, `!`, `C!` with the address in a register | `ld a,(hl)` / `inc hl` / …; `ld (hl),n` for a constant byte |
| `n VAR +!` with a constant address | for -3 ≤ n ≤ 3: load into a free register, `inc`/`dec` it n times, store it back; otherwise `ld de,(v_var)` / `add hl,de` / `ld (v_var),hl` |
| `1+` `1-` `2+` `2-` `CELL+` `CHAR+` | `inc`/`dec` of whichever register holds the item, or folded into a constant |
| `2/`, `NEGATE`, `INVERT`, `ABS` | in place, in whichever register holds the item (`sra`/`rr`, `cpl`, `sub`/`sbc`) |
| `n *` with n = 2, 4, 8, 16, 32 or 256 | 1 to 5 × `add hl,hl`, or `ld h,l` / `ld l,0` |
| `CR` `SPACE` `PAGE` | `ld a,0Ah` (or `' '`, `0Ch`) / `call rt_emit`, without flushing the virtual stack |
| `PAD` `TIB` | constants (7B00h, 7C00h on `g850`; FB00h, FC00h on `z80`), so `PAD 2 +` folds |

Constants are folded a second time here, for values that only become constant after inlining. A fast path either finishes or leaves the model untouched, and the generic code then takes over. Every primitive has a generic version written for the standard stack form, so any combination is handled correctly.

**Byte-wise add and subtract.** `+` and `-` normally go through HL (`add hl,rr`, `sbc hl,rr`). When HL holds another item, neither operand is in HL and no register is free, the sum is computed in A, byte by byte, into the register of the first operand (`ld a,c` / `sub e` / `ld c,a` / `ld a,b` / `sbc a,d` / `ld b,a`). This avoids moving HL out of the way with `push`/`pop`. The second operand can also be a constant or an address (`(v_flags) & 255`, `(v_flags) >> 8`).

## 7.5 Compare and branch

A comparison followed by `IF`, `WHILE` or `UNTIL` does not build a -1/0 flag. It sets the CPU flags and branches on them:

```forth
: CLAMP0 ( n -- n' ) DUP 0< IF DROP 0 THEN ;
```
```
w_clamp0:                       ; [leaf]
        bit     7, h
        jp      z, w_clamp0__0
        ld      hl, 0
w_clamp0__0:
        ret
```

- `0=`, `0<>` and `D0=` before a branch become `ld a,h` / `or l`.
- `0<` becomes `bit 7,h`.
- `=` and `<>` with a constant compare the bytes directly.
- Signed `<` and `>` flip the sign bit and use one `sbc`.
- `0= IF` reverses the branch, and `INVERT` on a condition is free.
- **Byte tests after `C@`:** a byte fetched by `C@` is tested in A, without building a 16-bit value. This works for `C@ n =`, `<>`, `<`, `>`, `U<` and `U>` with 0 ≤ n ≤ 255, and for `C@ 0=`, `C@ 0<>` and `C@ IF`:

  ```forth
  : ISX ( -- ) C C@ 'X' = IF 7 EMIT THEN ;
  ```
  ```
  w_isx:                          ; [leaf]
          ld      a, (v_c)
          cp      88
          jp      nz, w_isx__0
          ld      a, 7
          call    rt_emit
  w_isx__0:
          ret
  ```

A condition that has to become a real value (`<` followed by `.`) is turned into -1 or 0 only at that point.

**Comparisons on bytes in A.** A comparison with a constant, or between two values that are both in registers, does not use `sbc hl`, so no register changes and no copy is needed (`2DUP >` keeps both values where they are):

```
        ld      a, l            ; x < 8190 (signed)
        sub     254
        ld      a, h
        sbc     a, 31
        jp      po, k           ; no overflow: the sign is right
        xor     80h             ; overflow: flip it
k:      jp      p, ...          ; not less
```

When the low byte of the constant is 0, only the high bytes are compared. `x > n` is tested as not `x < n+1`, and unsigned comparisons branch on the carry. **`OR` and `AND` of two flags** followed by `IF` do not build a 16-bit flag: the two flags are combined in A (`or h` / `or l`, or the same with `and`) and the branch tests Z.

## 7.6 Loops and the return stack

- **Constant limit:** with `10 0 DO`, the limit is not stored. The end test compares against the immediate value.
- **Index in memory:** when the index cannot stay in BC, `LOOP` still uses only A and BC: `ld bc,(index)` / `inc bc` / `ld (index),bc`, then a compare with the immediate limit or with the limit cell. The virtual stack keeps its registers across the loop ([7.7](#77-registers-across-branches-and-loops)).
- **Index in BC:** an innermost loop whose body calls no Forth word, and uses only primitives that leave BC alone, keeps `I` in BC. Then `LOOP` is `inc bc` plus the end test, and `I` is `ld d,b` / `ld e,c`. The loop cells that are no longer used are not emitted.
- **Counting down:** when such a loop never reads `I`, BC holds the number of iterations left instead of the index. `DO` computes `limit - index` once, and `LOOP` becomes `dec bc` / `ld a,b` / `or c` / `jp nz`. With a constant count of 1 to 256, only B is used, and `LOOP` is `djnz` (2 bytes, 13 T-states, 8 on exit), or `dec b` / `jp nz` (4 bytes, 14 T-states) when the body may be too long for `djnz` ([7.9](#79-assembly-peephole)). `?DO` skips the loop when the count is 0.
- **`>R` values in BC:** a value put on the return stack with `>R`, and used by `R@` and `R>` only through code that calls no Forth word and leaves BC alone, stays in BC instead of a memory cell.

```forth
: STARS ( n -- ) 0 ?DO '*' EMIT LOOP ;
: T4 100 0 DO '*' EMIT LOOP ;
```
```
w_stars:                        ; [ix]
        pop     ix
        ld      b, h            ; BC = n - 0
        ld      c, l
        pop     hl
        ld      a, b            ; ?DO: skip when the count is 0
        or      c
        jp      z, w_stars__1
w_stars__0:
        ld      a, 42
        call    rt_emit          ; keeps BC, DE, HL
        in      a, (1Fh)         ; BREAK test
        add     a, a
        call    c, rt_break
        dec     bc
        ld      a, b
        or      c
        jp      nz, w_stars__0
w_stars__1:
        jp      (ix)

w_t4:                           ; [leaf]
        ld      b, 100
w_t4__0:
        ld      a, 42
        call    rt_emit
        ...                     ; BREAK test
        djnz    w_t4__0
        ret
```

## 7.7 Registers across branches and loops

Forth control structures join paths: at `THEN`, both branches of an `IF` meet, and at `BEGIN`, the loop returns to its start. The back end does not force the stack into its standard form there. Each label has a **layout**, fixed by the first path that reaches it:
- **one cell:** TOS in HL, the rest in memory, or
- **two cells:** TOS in HL, the next item in DE, the rest in memory, or
- **no cell:** the whole stack in memory, HL free.

Every other path to that label is made to match, using only `ld`, `ex`, `push` and `pop`, so the flags of a conditional jump are not disturbed. A loop start takes the two-cell layout when the loop body uses the item under the TOS, and calls no Forth word. The compiler checks this with a stack-depth pass over the loop body. The second item then stays in DE for the whole loop, instead of being pushed and popped on every iteration. `Mecrisp-Across` does the same kind of register allocation across control structures.

```forth
: COUNTUP ( a n -- a+n 0 ) BEGIN DUP WHILE SWAP 1+ SWAP 1- REPEAT ;
```
```
w_countup:                      ; [ix]
        pop     ix
        pop     de              ; a in DE, n in HL, for the whole loop
w_countup__0:
        ld      a, h
        or      l
        jp      z, w_countup__1
        inc     de              ; SWAP 1+ SWAP
        dec     hl              ; 1-
        jp      w_countup__0    ; (with --no-break)
w_countup__1:
        push    de
        jp      (ix)
```

BC is never part of a layout, because it may hold a loop counter or a `>R` value. For a loop start, the same depth pass picks the layout from what the body reaches: the item under the TOS gives two cells, only the TOS gives one cell, and nothing below the loop's own items gives no cell, so a value left under a `DO` loop is not reloaded on every iteration. A forward label first reached with nothing in registers also takes the no-cell layout. Loops whose body calls a word, and loops ending in `+LOOP`, keep the one-cell layout.

## 7.8 Calls

- **Cheapest entry and exit:** each word gets the cheapest class that works for it ([4.3](04-runtime-model.md#43-how-calls-are-compiled)). Most small words become **leaf** words with a plain `ret`.
- **BREAK checks** only on backward branches (`LOOP`, `+LOOP`, `REPEAT`, `AGAIN`, and the jump back of `UNTIL`), not on every call ([4.7](04-runtime-model.md#47-break)); `--no-break` removes them.
- **Tail calls:** `CALL w EXIT` becomes `jp w` in a leaf word, or `push ix` / `jp w` in an ix word, so a final call does not grow the stack.
- **Register-based runtime:** runtime routines take their arguments in registers and keep IX, so calling them needs no stack frame:
  - `rt_mul`: HL×DE.
  - `rt_umdiv`: HL:BC / DE.
  - `rt_type`: DE = address, BC = length.
  - `rt_emit`: character in A; keeps BC, DE and HL.

## 7.9 Assembly peephole

The last pass works on the text of each word's code:

| Pattern | Result |
|---|---|
| `push rr` / `pop rr` | removed |
| `push rr` / `pop ss` | `ld` of the two halves |
| `ex de,hl` / `ex de,hl` | removed |
| `jp L` followed by `L:` | the jump is removed |
| `jp cc,L` / `ret` / `L:` | `ret` with the opposite condition (`jp p,L` / `ret` becomes `ret m`) |
| `ld (X),rr` / `ld rr,(X)` | the reload is removed |
| `ld b,h` / `ld c,l` / `ld h,b` / `ld l,c` (any two register pairs) | the copy back is removed |
| `jp L`, `jp z/nz/c/nc,L` (only with `--size`) | `jr`, under the same rule as `djnz`: the target must be a label of the same word, at most 126 bytes back or 127 bytes ahead, using upper-bound sizes. `jp p/m/pe/po` and jumps to other words stay `jp` |
| `dec b` / `jp nz,L` | `djnz L`, when the code from `L` is certainly within reach. Each instruction is counted at an upper bound of its size (4 bytes unless it is known to be shorter), and the total must be at most 126 bytes. The Z flag is not needed after the loop, because its exit label is also reached by `LEAVE` and `?DO` |

## 7.10 What is not optimised yet

- By default, branches of the Forth control structures use `jp`, because a taken `jr` costs 12 T-states against 10 for `jp`. `--size` turns them into `jr` where possible, saving 1 byte per jump. On the test programs this saves 196 bytes out of 23267 (0.8 %): most of a binary is runtime routines and data, which already use `jr` where it pays.
- `UM/MOD`, `/` and similar words go through the stack form, without a register fast path.
- Values are not kept in registers across a call; at labels, at most two (HL and DE).
- Loops with `+LOOP`, nested loops, and loops containing calls keep their index in memory.
- A value read by `R@` or `I` is copied into a register even when only its low byte is needed (`I EMIT`).
- The `LOOP` end test compares a zero high byte with `cp 0` instead of the shorter `or a`.
