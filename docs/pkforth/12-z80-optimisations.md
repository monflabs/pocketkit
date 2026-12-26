# 12. Z80 optimisations

What the Z80 back end (`src/z80/`, on top of `src/gen/`) does with the IR that [chapter 11](11-optimisations.md) produced, with techniques from the compilers of stack-based virtual machines ([where they come from](11-optimisations.md#11-optimisations)): how calls are compiled, which values stay in registers, how comparisons and loops become Z80 instructions, and a final pass on the assembly text. The virtual stack, the layouts at labels and the walk over a word's IR are the optimising engine (`src/gen/vgen.c`, [13.11](13-inside-the-compiler.md#1311-the-z80-back-end)), which the eZ80, 68000 and LH5801 back ends share with their own instructions: their pages ([eZ80](platforms/ez80.md#the-code), [68000](platforms/m68k.md#the-code), [LH5801](platforms/lh5801.md#the-code)) say what they do differently. [Chapter 11](11-optimisations.md) applies to every processor.

The runtime model behind it is in [chapter 4](04-runtime-model.md): TOS in HL, the rest of the data stack at SP, return addresses in IX, static cells or a memory return stack. The examples are real output of pkforth 0.8.0, compiled with `--comments none`; most use `--target z80`, and those that show BREAK checks use `--target g850`.

## 12.1 Word classes

A Forth word is entered with `call`, so its return address is on the data stack, under the items it was given. Each word gets the cheapest of five ways to deal with it:

| Class | When | Entry | Exit |
|---|---|---|---|
| **keep** | stack effect known, net 0, takes at most the TOS (min ≥ -1), no peek, cannot throw; if recursive, no `>R` cells and no loops | nothing | `ret` |
| **leaf** | uses only HL and A (no push or pop, no SP), calls no word | nothing | `ret` |
| **ix** | uses the data stack, calls no word | `pop ix` | `jp (ix)` |
| **static** | calls words, not recursive | `pop ix` / `ld (w__ret),ix` | `ld ix,(w__ret)` / `jp (ix)` |
| **rstack** | recursive, or re-entered through an xt, and not keep | a frame on the memory return stack `rt_rp` (7 instructions, 20 bytes) | 8 instructions, 21 bytes |

- **keep** is tried first, from the stack effect ([11.9](11-optimisations.md#119-stack-effects)). The return address stays where `call` put it; the word works on the items above it, and since it ends at the same depth, `ret` finds the address on top. It may call other words. It cannot throw, because `THROW` restores SP and finds the cells the xt changed at their places in memory ([4.5](04-runtime-model.md#45-execution-tokens-defer-catch)), and a return address in between would shift them.
- Otherwise a recursive word is **rstack**, with a frame of 2 bytes for the return address, 2 per `>R` cell and 4 per `DO` loop.
- Otherwise the class is chosen **after** the word's code is generated, by looking at it (`scan_body()`): a `call w_…`, `rt_exec_de` or `rt_catch` gives **static**; a `push`, `pop` or `sp` gives **ix**; otherwise **leaf**.

The same words, compiled with `--no-opt` so that they are not inlined:

```forth
: LEAFW ( n -- n' ) 2* 1+ ;
: IXW ( a b -- a+b a-b ) 2DUP + -ROT - ;
: KEEPW ( n -- n ) DUP . ;
: STATICW ( a b -- ) . . ;
: FIB ( n -- f ) DUP 2 < IF EXIT THEN DUP 1- RECURSE SWAP 2 - RECURSE + ;
```
```
; ---- LEAFW   [keep]                ; ---- STATICW   [static]
w_leafw:                             w_staticw:
        add     hl, hl                       pop     ix
        inc     hl                           ld      (w_staticw__ret), ix
        ret                                  call    w_dot
                                             call    w_dot
; ---- IXW   [ix]                            ld      ix, (w_staticw__ret)
w_ixw:                                       jp      (ix)
        pop     ix
        pop     de                   ; ---- FIB   [keep]
        ld      b, h                 w_fib:
        ld      c, l                         ld      a, l
        add     hl, de                       sub     2
        ld      a, e                         ld      a, h
        sub     c                            sbc     a, 0
        ld      e, a                         jp      po, w_fib__k0
        ld      a, d                         xor     80h
        sbc     a, b                 w_fib__k0:
        ld      d, a                         ret     m
        push    hl                   w_fib__0:
        ex      de, hl                       ld      d, h
        jp      (ix)                         ld      e, l
                                             dec     hl
; ---- KEEPW   [keep]                        push    de
w_keepw:                                     call    w_fib
        push    hl                           pop     de
        call    w_dot                        dec     de
        ret                                  dec     de
                                             push    hl
                                             ex      de, hl
                                             call    w_fib
                                             pop     de
                                             add     hl, de
                                             ret
```

`LEAFW` would be leaf, but keep comes first and costs the same. `KEEPW` calls `.` without saving its return address. `FIB` is recursive but keep: its return addresses simply pile up on the data stack, with no frame on `rt_rp`.

What each costs per call, besides the `call` (17 T-states, 3 bytes) and the body:

| Class | Bytes | T-states | Memory |
|---|---|---|---|
| keep, leaf | 1 | 10 | |
| ix | 4 | 22 | |
| static | 12 | 62 | a 2-byte cell |
| rstack | 41 | 237 | the frame on `rt_rp` |

## 12.2 Tail calls

A call followed by the end of the word (`CALL w EXIT`) becomes a jump, so the called word returns directly to the caller, and the stack does not grow:

| Class of the caller | Code |
|---|---|
| keep, leaf | `jp w` (only in keep when w's net effect is 0 and known: the return address must be on top when w returns) |
| ix | `push ix` / `jp w` |
| static | not a tail call: `call w`, then the exit |
| rstack | not a tail call: its frame must be freed after w returns |

When the tail call is the only call of a word, the word no longer counts as calling a word ([12.1](#121-word-classes)): it becomes ix or leaf instead of static. The `MAIN` of [11.8](11-optimisations.md#118-pure-calls-run-at-compile-time) ends with `jp w_both` for its last word.

## 12.3 Virtual stack

The back end does not push every value. It keeps a model of the top of the data stack, up to 12 items, each one:
- **a register**, HL, DE or BC; after `DUP` or `OVER` two items can be the same register;
- **a constant**: a number, or a symbol plus an offset (an address);
- **a condition**: a comparison result that exists only in the CPU flags (`z`, `nz`, `c`, `nc`, `m`, `p`), always the top item ([12.4](#124-compare-and-branch)).

The rest of the stack is in memory at SP. The **standard form** is the TOS in HL and everything else in memory: it is the state at the start of a word, after a call, and before a call or a primitive with no fast path.

**Moving between the model and memory:**
- **Spill:** when a register is needed and none is free, the bottom item of the model is pushed. A constant is pushed through a free register, or with `push hl` / `ld hl,n` / `ex (sp),hl`.
- **Fill:** when an operation needs more items than the model holds, they are popped into free registers (HL, then DE, then BC).
- **Flush:** the model is brought to the standard form, before a call and before a primitive's generic code.
- BC is reserved while it holds a loop index or a `>R` value ([12.6](#126-loops-and-the-return-stack)).

Each primitive has a **fast path** on the model (`v_prim()`), which either does the whole job or gives up without changing anything. Then the generic code, written for the standard form, takes over. So any combination of items is handled, and the fast paths only have to cover the common cases. Stack shuffles (`SWAP` `OVER` `ROT` `-ROT` `NIP` `TUCK` `DUP` `DROP` `2DUP` `2DROP`) usually emit nothing at all: only the model changes. Constants are folded a second time here, for values that only become constant after inlining ([chapter 11](11-optimisations.md) works on literals, the model also on the constants it holds).

| Forth | Code |
|---|---|
| `X @ 1+ X !` | `ld de,(v_x)` / `inc de` / `ld (v_x),de` |
| `n +`, `n -` with -4 ≤ n ≤ 4 | `inc`/`dec` of whichever register holds the item, or the constant changed |
| `n +` with another n | `ld rr,n` / `add hl,rr` |
| `CONST !` / `CONST @` | `ld (addr),hl` / `ld hl,(addr)` |
| `addr C@`, `addr C!` with a constant address | `ld a,(addr)`; `ld (addr),a`, with `ld a,n` for a constant byte |
| `@`, `C@`, `!`, `C!` with the address in a register | `ld a,(hl)` / `inc hl` / …; `ld (hl),n` for a constant byte |
| `n VAR +!` | a constant -3 ≤ n ≤ 3: `ld rr,(v_var)`, n × `inc`/`dec`, `ld (v_var),rr`; n in HL (`VAR +!` on the value the caller left): `ld de,(v_var)` / `add hl,de` / `ld (v_var),hl`; otherwise the generic code, which adds in memory byte by byte |
| `x n AND`, `OR`, `XOR` with a constant n | per byte, skipping bytes that change nothing (`AND FFh`, `OR 0`), and `ld r,0` or `ld r,0FFh` for the bytes that are fixed |
| `x y AND` | `ld a,l` / `and e` / `ld l,a` / `ld a,h` / `and d` / `ld h,a` |
| `2*`, `n *` with n a power of two | `add hl,hl` per doubling; 8 doublings are `ld h,l` / `ld l,0` |
| `n *` with another constant n of at most 4 bits set | shifts and adds, without `rt_mul`: n = m × 2^t with m odd; HL holds x and a free register a copy, each bit of m below its top one is `add hl,hl`, followed by `add hl,de` when it is set, then t doublings. `10 *` is `ld d,h` / `ld e,l` / `add hl,hl` / `add hl,hl` / `add hl,de` / `add hl,hl`. A loop doing `I 10000 - 10 *` takes 144 T-states per turn instead of 1,150 (`24 *`: 155, `146 *`: 199). Up to 16 bytes; with `--size`, only when it is no longer than the 6 bytes of the call |
| `n /`, `n MOD`, `n /MOD` with n = 2, 4, 8 … 256 | in place, in the item's register, without `rt_sdiv`. `/` rounds toward zero, so a negative dividend gets n−1 added before the shift: `bit 7,h` / `jr z` / `ld a,l` / `add a,n−1` / `ld l,a` / `jr nc` / `inc h`, then `sra h` / `rr l` per bit (for 256: the high byte moved down and its sign extended). `MOD` masks the low bits, then gives a negative dividend's non-zero remainder its sign (`sub n` / `ld h,0FFh`). `/MOD` copies the dividend to a free register and does both. A loop doing `I 10000 - 4 /` takes 155 T-states per turn instead of 1,697 (`MOD`: 175 instead of 1,689; `/MOD`: 257 instead of 1,729). Not with `--size`: 20 to 50 bytes instead of 7 |
| `2/`, `NEGATE`, `INVERT`, `ABS` | in place, in the item's register (`sra`/`rr`, `xor a`/`sub`/`sbc`, `cpl`) |
| `'*' EMIT` | `ld a,42` / `call rt_emit`; `rt_emit` keeps BC, DE and HL, so nothing is flushed |
| `CR` `SPACE` `PAGE` | `ld a,0Ah` (`' '`, `0Ch`) / `call rt_emit`, nothing flushed |
| `S" text" TYPE` | `ld de,s_N` / `ld bc,len` / `call rt_type`; HL is not disturbed |
| `PAD` `TIB` `BASE` | constants, so `PAD 2 +` folds |

**Byte-wise add and subtract.** `+` and `-` normally go through HL (`add hl,rr`; `or a` / `sbc hl,rr`). When HL holds another item, neither operand is in HL, and no register is free, the sum is computed in A, byte by byte, into the register of the first operand: `ld a,c` / `sub e` / `ld c,a` / `ld a,b` / `sbc a,d` / `ld b,a`. This avoids moving HL out of the way with `push` and `pop`. The second operand may also be a constant or an address (`(v_flags) & 255`, `(v_flags) >> 8`).

## 12.4 Compare and branch

A comparison does not build a -1/0 flag unless one is needed. It leaves a **condition** on the model, which `IF`, `WHILE` and `UNTIL` turn into one conditional jump:

```forth
: CLAMP0 ( n -- n' ) DUP 0< IF DROP 0 THEN ;
```
```
w_clamp0:                       ; [keep]
        bit     7, h
        jp      z, w_clamp0__0
        ld      hl, 0
w_clamp0__0:
        ret
```

How each comparison sets the flags:

| Comparison | Code | Condition for true |
|---|---|---|
| `0=`, `0<>` | `ld a,h` / `or l` | z, nz |
| `0<` | `bit 7,h` | nz |
| `D0=` | `ld a,h` / `or l` / `or d` / `or e` | z |
| `x n =`, `<>` | `ld a,l` / `cp lo` / `jr nz,k` / `ld a,h` / `cp hi` / `k:`; with n = 0, as `0=` | z, nz |
| `x y =`, `<>` | `or a` / `sbc hl,de` | z, nz |
| `x n U<`, `U>` | `ld a,l` / `sub lo` / `ld a,h` / `sbc a,hi`: no register changes | c, nc |
| `x n <`, `>` | the same, then `jp po,k` / `xor 80h` / `k:`, which puts "less" into the sign flag even when the subtraction overflows | m, p |
| `x y <`, `>`, `U<`, `U>` with both in registers | the same byte compare on the two registers | m or c |
| otherwise | `<` and `>`: the sign bits are flipped (`xor 80h`), then `or a` / `sbc hl,rr` | c |

- **Byte compares in A** change no register, so `2DUP <` or `DUP 10 <` need no copy. When the low byte of the constant is 0, only the high bytes are compared.
- `x > n` is tested as not `x < n+1`, so it also uses the immediate form. `x 32767 >` (signed) and `x 65535 U>` are never true: they fold to 0.
- When a sign bit must be flipped and one operand is a constant, the constant is flipped at compile time.
- **`0=` and `INVERT`** on a condition cost nothing: the condition is inverted. A `DROP` of a condition costs nothing either.
- **When a value is needed** (`<` followed by `.` or `!`), the condition becomes -1 or 0 only then: `sbc hl,hl` for a carry into HL, otherwise `ld rr,0` / `jr ncc,k` / `dec rr` / `k:`. The flags survive the spills this may need, which use only `push`, `ld` and `ex`.

**Byte tests after `C@`.** A byte fetched by `C@` and tested at once is tested in A, without building a 16-bit value: `C@ n =`, `<>`, `<`, `>`, `U<`, `U>` with 0 ≤ n ≤ 255 become `ld a,(addr)` / `cp n`; `C@ 0=`, `C@ 0<>` and `C@ IF` become `ld a,(addr)` / `or a`:

```forth
VARIABLE C
: ISX ( -- ) C C@ 'X' = IF 7 EMIT THEN ;
```
```
w_isx:                          ; [keep]
        ld      a, (v_c)
        cp      88
        jp      nz, w_isx__0
        ld      a, 7
        call    rt_emit
w_isx__0:
        ret
```

**`OR` and `AND` of flags** before `IF` do not build a 16-bit result either: only its truth is needed. `x y OR IF` is `ld a,xh` / `or xl` / `or yh` / `or yl`. With a condition in the flags as the second operand, the code depends on the first:
- when the first is certainly a flag, -1 or 0 (a comparison, `0`, `-1`, or `AND` `OR` `XOR` `INVERT` of flags, followed through the stack shuffles since the last label: `below_is_flag()`), its low byte goes to A, which leaves the flags alone, and the condition's flags jump directly (`v_flag_branch()`). `OR`: a true condition jumps over the test of A; `AND`: a false one jumps to the end. In nqueens, this makes the inner loop's `0= SWAP ABS XX YY - = OR IF` about 11 T-states shorter, and the benchmark 2.1 % faster;
- otherwise A gets FFh or 0 from the condition, then is combined with the other value.

In this example the first operand is a flag:

```forth
VARIABLE X  VARIABLE Y  VARIABLE FLAGS
: BOTH ( -- ) X @ 0= Y @ 0< OR IF 1 FLAGS +! THEN ;
```
```
w_both:                         ; [keep]
        ld      de, (v_x)
        ld      a, d
        or      e
        ld      de, 0
        jr      nz, w_both__k0
        dec     de              ; DE = X @ 0=
w_both__k0:
        ld      bc, (v_y)
        bit     7, b            ; Y @ 0< in the flags
        ld      a, e            ; X @ 0= in A
        jp      nz, w_both__k1  ; Y @ 0< true: the IF is taken
        or      a
        jp      z, w_both__0    ; X @ 0= false too: skip it
w_both__k1:
        ld      de, (v_flags)
        inc     de
        ld      (v_flags), de
w_both__0:
        ret
```

(`AND` of two plain values is not handled this way, because `1 2 AND` is 0 although both are true.)

**A comparison whose value is used.** In this `MAIN` (with the `X` of the example above), `X @ 8190 <` is printed. `SMALL?` is inlined; the comparison is done in A, then the condition becomes a value in DE. (`.` is called twice, so it stays a call.)

```forth
: SMALL? ( n -- f ) 8190 < ;
: MAIN  X @ SMALL? .  X @ . ;
```
```
        ld      de, (v_x)
        ld      a, e
        sub     254             ; 8190 = 1FFEh
        ld      a, d
        sbc     a, 31
        jp      po, w_main__k0
        xor     80h
w_main__k0:
        ld      de, 0
        jp      p, w_main__k1
        dec     de
w_main__k1:
        push    hl
        ex      de, hl
        call    w_dot
```

## 12.5 Registers across branches and loops

Forth control structures join paths: at `THEN` both branches of an `IF` meet, and at `BEGIN` the loop comes back to its start. The model cannot be different on the two paths, so each label has a **layout**, fixed by the first path that reaches it:
- **k = 0:** the whole stack in memory, HL free;
- **k = 1:** the TOS in HL, the rest in memory;
- **k = 2:** the TOS in HL, the next item in DE, the rest in memory.

Every other path to the label is made to match before it jumps, using only `ld`, `ex`, `push` and `pop`, so the flags of a conditional jump survive.

**Choosing the layout** (`vg_to_label()`, `src/gen/vgen.c`):
- For a **loop start** (a label reached again by a backward jump), a depth pass over the body (`body_reach()`) finds how deep the body reaches below the items it found at the start:
  - it uses the item under the TOS: **k = 2**, so that item stays in DE for the whole loop instead of being pushed and popped on every turn;
  - it uses only the TOS: **k = 1**;
  - it uses nothing below its own items: **k = 0**. A value left under a `DO` loop is pushed once before the loop, and the body has all the registers.
- A loop whose body **calls a word** (or exits the word), and the labels of **`+LOOP`**, use **k = 1**: with a call, k = 2 would cost a `push de` / `pop de` on every turn.
- Other labels take the layout of the first path: k = 2 if it has two or more items in registers, else what it has (0 or 1).
- A label reached only by jumps (the code before it ends in a jump) takes the layout already fixed for it, or k = 1.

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
        in      a, (1Fh)        ; BREAK check (--target g850)
        add     a, a
        call    c, rt_break
        jp      w_countup__0
w_countup__1:
        push    de
        jp      (ix)
```

BC is never part of a layout, because it may hold a loop counter or a `>R` value. `Mecrisp-Across` does the same kind of register allocation across control structures.

## 12.6 Loops and the return stack

**`DO` loops.** In the general case, the index and the limit are stored in two cells: static cells next to the word (`w_x__i0`, `w_x__l0`), or the frame on `rt_rp` in an rstack word. `LOOP` then uses only A and BC: `ld bc,(index)` / `inc bc` / `ld (index),bc`, then a compare of C and B with the limit. The model keeps its registers across the loop ([12.5](#125-registers-across-branches-and-loops)). The faster forms:

- **Constant limit.** With `10 0 DO`, the limit is not stored: `LOOP` compares with the immediate value (`ld a,c` / `cp 10` / `jp nz` / `ld a,b` / `or a` / `jp nz`: a zero byte is tested with `or a`, 1 byte and 3 T-states less than `cp 0`, here and in every equality test with a constant).
- **Index in BC.** In an innermost loop whose body has no call, no other loop and no `+LOOP`, and uses only primitives that leave BC alone, the index lives in BC: `LOOP` is `inc bc` plus the end test, and `I` is a copy of BC into a free register (`ld d,b` / `ld e,c`). The primitives that leave BC alone are the stack shuffles (`ROT` has a second version for these loops that does not use BC: 67 T-states instead of 61), arithmetic and logic (multiplication and division only by a literal their fast path takes, [12.3](#123-virtual-stack), which does not use BC), comparisons, `@` `C@` `!` `C!` `+!` `2@` `2!`, `?DUP` `2OVER` `WITHIN` `LSHIFT` `RSHIFT`, `EMIT` `CR` `SPACE` `PAGE`, `MAX` `MIN`, `ON` `OFF` `COUNT` `S>D` `D0=` `D0<`, the cursor words, `PICK` `DEPTH` `PAD` `TIB` `BASE`, `FABS` `FNEGATE`, and `*` by a variable (its `rt_mul` call is put between `push bc` and `pop bc`).
  - **Only when it is cheaper.** With the index in BC, only HL and DE are left for the stack, so a body that needs three registers pushes and pops on every turn, and that can cost more than the memory accesses saved. Each loop that could keep its index in BC is therefore compiled both ways, and keeps the index in memory only when that turn is estimated at least 2 % cheaper, from its instructions (`gen_word()`, `loop_cost()`). The estimate is rough (it counts both sides of an `IF`), so a near tie keeps BC, which also saves the memory cells. In the Game of Life example, the loop of `NEXT-ROW` keeps its index in memory for this reason.
- **Counting down.** When such a loop never reads `I`, BC holds the number of turns left instead: `DO` computes `limit - index` once (byte by byte in A), and `LOOP` is `dec bc` / `ld a,b` / `or c` / `jp nz`. With a constant count of 1 to 256, only B is used, and `LOOP` is `djnz` (2 bytes, 13 T-states, 8 on the last turn), or `dec b` / `jp nz` when the body may be too long for `djnz` ([12.10](#1210-assembly-peephole)).
- **`?DO`** compares the index and the limit byte by byte, or tests the count for 0 in a counting-down loop. With two equal constants, the loop is skipped at compile time and not emitted.
- **`+LOOP`** works on the index with a bias of 8000h, so that the crossing of the boundary between limit-1 and limit, in either direction, is the overflow flag of one `adc hl,de` (`jp po` loops again). Its index stays in memory.

```forth
: STARS ( n -- ) 0 ?DO '*' EMIT LOOP ;
: T4 100 0 DO '*' EMIT LOOP ;
```
```
w_stars:                        ; [ix]
        pop     ix
        ld      b, h            ; BC = n - 0
        ld      c, l
        ld      a, b            ; ?DO: skip when the count is 0
        or      c
        jp      z, w_stars__1
w_stars__0:
        ld      a, 42
        call    rt_emit         ; keeps BC, DE, HL
        in      a, (1Fh)        ; BREAK check
        add     a, a
        call    c, rt_break
        dec     bc
        ld      a, b
        or      c
        jp      nz, w_stars__0
w_stars__1:
        pop     hl
        jp      (ix)

w_t4:                           ; [ix]
        pop     ix
        ld      b, 100
        push    hl              ; the caller's TOS, out of the way once (k = 0)
w_t4__0:
        ld      a, 42
        call    rt_emit
        in      a, (1Fh)
        add     a, a
        call    c, rt_break
        djnz    w_t4__0
w_t4__1:
        pop     hl
        jp      (ix)
```

**Loops over tables (strength reduction).** A loop that uses `I` only to compute an address in a table runs on the address itself. When every `I` of an index-in-BC loop appears as `base I CELLS +`, `I CELLS base +`, `base I 2* +`, `base I +` or `I base +`, with the same constant base each time (a `CREATE`, `VARIABLE` or `BUFFER:` address, or a number), then:
- `DO` computes `base + index × s` and `base + limit × s` once (s = 2 for cells, 1 for bytes);
- BC holds the address: `I CELLS T +` costs only a copy of BC, as `I` alone did;
- `LOOP` adds 1 or 2 to BC and compares it with the end address, an immediate when the end is a constant (`cp (v_t+400) & 255`, `cp (v_t+400) >> 8`).

The same loop, before and after:

```forth
CREATE T 200 CELLS ALLOT
: SUMC ( -- n ) 0 200 0 DO T I CELLS + @ + LOOP ;
```
```
; on the index                       ; on the address
w_sumc__0:                           w_sumc__0:
        ld      d, b                         ld      d, b
        ld      e, c                         ld      e, c
        ex      de, hl                       ex      de, hl
        add     hl, hl                       ld      a, (hl)
        push    de                           inc     hl
        ld      de, v_t                      ld      h, (hl)
        add     hl, de                       ld      l, a
        ld      a, (hl)                      add     hl, de
        inc     hl                           inc     bc
        ld      h, (hl)                      inc     bc
        ld      l, a                         ld      a, c
        pop     de                           cp      (v_t+400) & 255
        add     hl, de                       jp      nz, w_sumc__0
        inc     bc                           ld      a, b
        ld      a, c                         cp      (v_t+400) >> 8
        cp      200                          jp      nz, w_sumc__0
        jp      nz, w_sumc__0
        ld      a, b
        or      a
        jp      nz, w_sumc__0
```

The loop body loses `add hl,hl` and the `push de` / `ld de,v_t` / `add hl,de` / `pop de` around the base, about 50 T-states per turn: 22 % less time for this loop, 28–36 % for byte loops and read-modify-write loops.

**Exactly the same number of turns.** Forth's index allows 65536 turns (a plain `DO` with index = limit runs 65536 times); an address moving 2 bytes at a time comes back to its start after 32768. Byte loops are therefore always exact, but cell loops need care:
- With a **constant count**, the compiler decides: 1 to 32768 turns (or 0 with `?DO`) runs on the address, anything else on the index.
- With a **variable count**, the loop is compiled twice, and a test of the count before it chooses (`guard_ptr_loops()`):

  ```forth
  : SUMN ( n -- s ) 0 SWAP 0 DO I CELLS T + @ + LOOP ;
  ```
  ```
  w_sumn:
          ld      d, h            ; n: the count (the index is 0)
          ld      e, l
          dec     hl              ; count - 1
          ld      a, h
          sub     128             ; < 32768 ?
          ld      hl, 0           ; the sum
          push    hl
          jp      nc, w_sumn__2   ; no: the copy that runs on the index
          ...                     ; yes: start and end addresses, the loop on the address
          jp      w_sumn__1
  w_sumn__2:
          ...                     ; the loop on the index, as without this optimisation
  w_sumn__1:
  ```

  The test runs once per loop, not per turn, about 110 T-states. The second copy makes the loop about 60 to 75 bytes longer.
- With **`--size`**, a cell loop with a variable count is not doubled: it runs on the index. Byte loops and constant counts are unchanged, since they cost no extra code.

`tests/loop_pointer.fs` checks the turn counts at these edges (0 with `DO`, 32768, 40000), and the table-loop fuzzer compares the compiled loops with the evaluator.

The base must be a constant: a loop over a table whose address is on the stack (`OVER I CELLS +`) or in a `VALUE` stays on the index. So does a loop that also uses `I` as a number (`T I CELLS + @ I *`), since BC can hold only one of them.

**`>R` values in BC.** A value put on the return stack with `>R`, and used by `R@` and `R>` only through code that has no call and no loop and leaves BC alone, outside a loop whose index is in BC, stays in BC instead of a cell (`choose_rslots()`).

**Static cells.** The cells of a non-recursive word (its return address in the static class, `>R` cells, loop index and limit) are emitted after the code only if the final code names them. Cells replaced by BC or by an immediate limit cost no memory.

## 12.7 BREAK checks

On targets with a BREAK key, a check is compiled on every backward jump: `LOOP`, `+LOOP`, `REPEAT`, `AGAIN`, and the jump back of `UNTIL`. Not on calls, and not on forward jumps, so a program cannot loop without passing one, but straight code pays nothing. On `--target g850` it is `in a,(1Fh)` / `add a,a` / `call c,rt_break`: 6 bytes and 25 T-states per turn when BREAK is not pressed. It changes A and the flags only. `--no-break` removes the checks, and `--target z80` has none ([4.7](04-runtime-model.md#47-break)).

## 12.8 Floating point

A float word compiles to a call of the float runtime's routine (`rt/z80/fmath_*.asm`) with the operands in BCDE and BCDE': 13 bytes inline for `F+` `F-` `F*` `F/`, which saves a call and a return on each operation, and 9 for `FTRUNC` `FLOOR` `FROUND` `D>F` (12 for `F>D`, which tests the carry for -11). The comparisons are one routine (`rt/z80/fcmp.asm`), called with the floats in BCDE and BCDE' too: `F<` is that call (10 bytes inline) and a test of its -1, 0, 1 or 2 ([6.4](06-float.md#64-where-the-code-is)). `FNEGATE` and `FABS` change the sign bit in H. With `--size`, each one is instead a 3-byte call to a shared stub (`rt/z80/fop2.asm`), which does the same. Float words on literal floats were already computed at compile time ([11.5](11-optimisations.md#115-constant-folding)).

The routines are complete IEEE 754 single precision. When both operands are normal numbers (an exponent from 1 to 254), a fast path adds, multiplies or divides the significands with Forth850's loops, then rounds to the nearest, ties to even; zeros, subnormal numbers, infinities and NaNs go to a slower path (`fmath_fspec.asm`). On ordinary operands, `F+` takes about 800 T-states, `F*` 2,500 and `F/` 3,100, plus about 70 for the code around the call.

## 12.9 Runtime routines and linking

**Registers, not stack frames.** The runtime routines take their arguments in registers and keep IX, so calling one needs no stack frame and often no flush:
- `rt_emit`: the character in A; keeps BC, DE and HL.
- `rt_type`: DE = address, BC = length; keeps HL.
- `rt_mul`: HL × DE.
- `rt_umdiv`: HL:BC / DE.
- The machine words follow one convention for up to three arguments in BC, DE and HL ([13.5](13-inside-the-compiler.md#machine-words-internals)).

**Linking by name, routine by routine** (`gen_runtime()`). The code is scanned for `rt_` names. Each module is cut at its labels, and a routine is included only when a name it defines is used, by the program or by a routine already included, until nothing new is needed. A routine that runs into the next one brings that one too. So a program that uses `UM*` but not `M*` gets only `rt_umstar` from `umstar.asm`, and a program that prints but never divides does not get the division. Compared with including whole modules, this saves from about 100 bytes on the kit's Forth applications to about 780 on those that use BASIC's numbers.

## 12.10 Assembly peephole

The last pass works on the assembly text of each word (`peephole_asm()`), and is repeated until nothing changes (at most 20 rounds):

| Pattern | Result |
|---|---|
| `push rr` / `pop rr` | removed |
| `push rr` / `pop ss` (not IX or AF) | two `ld` of the halves |
| `ex de,hl` / `ex de,hl` | removed |
| `jp L` followed by `L:` | the jump is removed |
| `jp cc,L` / `ret` / `L:` | `ret` with the opposite condition (`jp p,L` / `ret` becomes `ret m`) |
| `ld (X),rr` / `ld rr,(X)` | the reload is removed (the pass below also finds the reloads that are not next to the store) |
| `ld b,h` / `ld c,l` / `ld h,b` / `ld l,c` (any two 8-bit registers and back) | the copy back is removed |

**Redundant loads.** Then a pass follows what HL, DE and BC hold through the whole word (`redundant_loads()`): a constant (`ld rr,n`) or the value of a variable (`ld rr,(X)` or `ld (X),rr`). A load of something a register already holds is removed; a load of a variable that another register pair holds becomes a copy (`ld h,d` / `ld l,e`: 8 T-states instead of 16 or 20). What is known goes through labels when every jump to the label, and the code falling into it, agree. In `nqueens`, `BEGIN YY 1 > WHILE -1 +TO YY ... REPEAT YY 1 = UNTIL` loads `YY` once where it loaded it three times:

```
w_bench__2:
        ld      hl, (v_yy)      ; YY 1 >
        ld      a, l
        sub     2
        ld      a, h
        sbc     a, 0
        jp      po, w_bench__k0
        xor     80h
w_bench__k0:                    ; reached from both sides with HL = YY
        jp      m, w_bench__3   ; ... and so is w_bench__3
                                ; ld hl,(v_yy) removed: -1 +TO YY
        dec     hl
        ld      (v_yy), hl
        ...
w_bench__3:
                                ; ld hl,(v_yy) removed: YY 1 =
        ld      a, l
        cp      1
```

`0 A ! 0 B !` loads the 0 once. It is kept safe by forgetting more than needed:
- only plain labels of cells of at least 2 bytes are followed (`VARIABLE`, `VALUE`, a `CREATE` area, the word's static cells), since two of them never overlap; `v_t+2` and the 1-byte areas are not;
- a store through a pointer (`ld (hl),e`, `!` to an address on the stack), a store to any other address, a block instruction (`ldir`), every `call` and every instruction the pass does not know forget all variables;
- a label that is not only the target of this word's jumps (the word's entry, an address taken) starts with nothing known.

On the PC-G850VS this saved 3.6 % of the time of `nqueens` and 9 of its bytes, and 6 bytes of `bubble`, when the pass was added ([10.3.2](platforms/g850-performance.md#1032-time)); there is no option to turn it off, so these figures cannot be measured again.

Then two passes on jumps:
- **`djnz`.** `dec b` / `jp nz,L` becomes `djnz L` when L is certainly within reach: each instruction from L is counted at an upper bound of its size (4 bytes unless it is known to be shorter), and the total must be at most 126 bytes. The Z flag is not needed after the loop, because its exit label is also reached by `LEAVE` and `?DO`.
- **`jr`, with `--size` only.** `jp L` and `jp z/nz/c/nc,L` become `jr` under the same rule: L is a label of the same word, at most 126 bytes back or 127 ahead, with upper-bound sizes. Converting a jump only shrinks the code, so a jump found in reach stays in reach. `jp p/m/pe/po` and jumps to other words stay `jp`.

By default branches use `jp`, because a taken `jr` costs 12 T-states against 10 for `jp`. On the 19 test programs of `tests/run_tests.py` (`--target z80`), `--size` saves 368 bytes out of 24,085 (1.5 %), measured with `python3 pkforth/tests/run_tests.py -v`, then again with `PKFORTH_OPTS=--size`: most of a binary is runtime routines and data, which already use `jr` where it pays.

## 12.11 What is not optimised yet

- Values are not kept in registers across a call: a variable read before a call and after it is loaded twice ([12.10](#1210-assembly-peephole)), even when the called word does not touch it or the register. At labels, at most two values stay in registers (HL and DE).
- A loop body that needs three registers cannot also keep its index in BC: the compiler then keeps the index in memory ([12.6](#126-loops-and-the-return-stack)).
- `UM/MOD`, `*/`, and `/` `MOD` `/MOD` by anything but a constant power of two from 2 to 256, go through the standard form, without a register fast path.
- `n VAR +!` with a constant n outside -3 to 3, or with n in DE or BC, goes through the generic code: `10 V +!` is `push hl` / `ld hl,10` / `push hl` / `ld hl,v_v` / `pop de`, then an add in memory byte by byte, and `pop hl`.
- Loops with `+LOOP`, nested loops, and loops containing calls to Forth words or to runtime routines that use BC (floating point, BASIC's numbers, the ROM) keep their index in memory.
- A table loop runs on the address only when the table's base is a constant and `I` is used for nothing else ([12.6](#126-loops-and-the-return-stack)): not `OVER I CELLS +`, nor a loop that also uses `I` as a number (the sieve benchmark).
- A value read by `R@` or `I` is copied into a register pair even when only its low byte is needed (`I EMIT`).

What the target-independent part does not do yet is in [11.10](11-optimisations.md#1110-what-is-not-optimised-yet).
