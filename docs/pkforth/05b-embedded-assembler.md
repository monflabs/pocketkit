# 5.b Embedded assembler

`CODE` … `END-CODE` puts assembly into a program. The lines between them are the processor's own assembly, in the syntax that pkforth writes and assembles ([chapter 13](13-the-assembler.md)), and they go into the program as they are written: there is no Forth-style assembler with its operands first. pkforth changes none of them; its optimiser works around them.

- **In a definition**, a block is code that runs there, between the words around it ([5.b.1](#5b1-a-block-in-a-definition)). When it starts, the data stack is in a form fixed for each processor: the top item in a register, the others in memory ([5.b.3](#5b3-registers-and-stacks-for-each-processor)). The block leaves it in the same form.
- **Outside definitions**, a block is global code: routines and tables, placed once in the program, that blocks in definitions reach by their labels ([5.b.2](#5b2-global-code)).

| Word | Stack | Description |
|---|---|---|
| <a href="#code"><code>CODE</code></a> | `( -- )` | In a definition, with its stack effect on its line: assembly lines, up to `END-CODE`, run there. Outside definitions: global assembly. |
| <a href="#end-code"><code>END-CODE</code></a> | `( -- )` | End the block; the Forth source goes on after it, on the same line. |

The examples of this page compile with `--target z80`, and the checker of the guide runs each one that says what it prints. The other processors' examples are those of `pkforth/tests/code.fs`, which runs them on each processor's simulator.

## 5.b.1 A block in a definition

<a id="code"></a>
### `CODE` `( -- )`

`CODE` takes the rest of its line for Forth comments, then every following line as assembly, up to the line whose first word is `END-CODE`. In a definition, its line must hold the block's stack effect, `( before -- after )`: the compiler needs to know how many items the block takes and how many it leaves. Only the number of items counts, not their names. A comment for the float stack or the return stack, `( F: r -- r )`, may follow it; it is not counted.

```forth
: ADD4 ( a b c d -- sum )
  CODE ( a b c d -- sum )
        pop     de              ; c
        add     hl, de          ; d is in HL
        pop     de              ; b
        add     hl, de
        pop     de              ; a
        add     hl, de
  END-CODE ;
: MAIN  1 2 3 4 ADD4 . ;
```
Prints `10`.

<a id="end-code"></a>
### `END-CODE` `( -- )`

The first word of the line that ends a block. What follows it on its line is Forth again, so a word whose body is one block ends with `END-CODE ;`.

### The rules

A block in a definition is entered, and must be left, the way a word is called and returns, without the call:

1. **The stack, when the block starts:** the top item is in the processor's top-of-stack register (HL on the Z80) and the others are in memory, where [5.b.3](#5b3-registers-and-stacks-for-each-processor) says, for each processor. The compiler puts the stack in that form before the block, as it does before calling a word.
2. **The stack, when the block ends:** in the same form, with as many items as the stack effect says. A block that takes an item and leaves none must load the next one into the top-of-stack register (`pop hl` on the Z80): that register always holds the top item.
3. **Registers:** the block may change the free registers of its processor, and the flags. It must give back the others as it found them, apart from the stack's own pointer, which moves by the items taken and left.
4. **The way out is the end.** The block runs to its last line: no `ret` and no jump out of it, although it may call routines, its own (global code) or the machine's. The other instructions are the processor's, with no limit: I/O ports, interrupts, loops of its own.
5. **Labels.** A block may define labels and constants (`equ`), for its own jumps, a table or a ROM address. They are the program's: each name may be defined once in it. Give yours a prefix of your own, in lowercase, such as `my_`: pkforth's names begin with `w_`, `rt_`, `forth_`, `s_` and `v_` (and `f_` and `z` on the 6502, `z` on the 6809), and its runtime defines the ROM routines it calls under their names in capitals, such as `PUTCHR` on the PC-G850V(S), when the program uses them. A word whose block defines a label is never inlined, so that the block appears once.

After the block, the compiler knows only that the top item is in its register, as after a call; the words that follow take it from there. A block in a small word is inlined like any small word, so a word that is one short block costs no call.

```forth
: SUM-TO ( n -- 1+2+...+n )  CODE ( n -- sum )
        ld      b, l            ; n, 1 to 255
        ld      hl, 0
        ld      d, 0
sum_to_loop:
        ld      e, b
        add     hl, de
        djnz    sum_to_loop
  END-CODE ;
: MAIN  10 SUM-TO .  100 SUM-TO . ;
```
Prints `55 5050`.

**Addresses.** A block reaches a variable, a buffer or any of the program's data through its address on the stack, as Forth words do: the address is a value like any other.

```forth
VARIABLE HITS
: HIT ( -- )  HITS CODE ( addr -- )
        inc     (hl)            ; the low byte; the high byte when it wraps
        jr      nz, hit_done
        inc     hl
        inc     (hl)
hit_done:
        pop     hl              ; the next item is the top now
  END-CODE ;
: MAIN  HIT HIT HIT  HITS @ . ;
```
Prints `3`.

**The machine.** A block can do what no word does. On `--target z80`, pkforth's test machine, the console is I/O port 1:

```forth
: PUTC ( c -- )  CODE ( c -- )
        ld      a, l
        out     (1), a
        pop     hl
  END-CODE ;
: MAIN  72 PUTC 73 PUTC ;
```
Prints `HI`.

**What it cannot do.** A block runs only on the machine: a word that holds one cannot run at compile time, outside definitions, nor with `--run`, which say so. `CODE` between `[` and `]` is an error.

**Errors.** pkforth assembles its output itself, and an error in a block is given at its line of the Forth source: `prog.fs:12: error: bad operands for LDD`.

**In the output** ([3.4](03-how-a-program-is-compiled.md#34-reading-the-output)), each block is between the comments `; CODE prog.fs:LINE` and `; END-CODE`.

## 5.b.2 Global code

`CODE` outside definitions takes no stack effect: its lines are global code, routines and data that the blocks in definitions call or read by their labels. pkforth puts them once, after the program's data, under `; ======== CODE outside definitions`, in the order of the source, and keeps them whether a block uses them or not. A routine is called with the processor's call (`call`, `jsr`, `SJP`) and returns with its return; while it runs, the stack is as the block that called it left it, except on the Z80, where the call puts its return address on SP, on top of the second item.

```forth
CODE
double_hl:                      ; HL = 2 x HL
        add     hl, hl
        ret
squares:
        defw    0, 1, 4, 9, 16, 25
END-CODE

: TWICE ( n -- 2n )  CODE ( n -- 2n )
        call    double_hl
  END-CODE ;
: SQUARE ( i -- i*i )  CODE ( i -- n )
        call    double_hl       ; 2 bytes a cell
        ld      de, squares
        add     hl, de
        ld      a, (hl)
        inc     hl
        ld      h, (hl)
        ld      l, a
  END-CODE ;
: MAIN  21 TWICE .  4 SQUARE . ;
```
Prints `42 16`.

## 5.b.3 Registers and stacks for each processor

When a block starts and when it ends:

| Processor | Top item | The others | Push the top | Pop into the top | Free | Keep |
|---|---|---|---|---|---|---|
| Z80 | HL | at SP: the second item at (SP) | `push hl` | `pop hl` | AF, BC, DE, IY, the alternate registers | IX; SP moved only by the items |
| eZ80 | HL (24 bits) | at IX, growing down: the second at `(ix+0)`, the third at `(ix+3)` | `lea ix, ix-3` / `ld (ix+0), hl` | `ld hl, (ix+0)` / `lea ix, ix+3` | AF, BC, DE, IY | SP; IX moved only by the items |
| 68000 | D7 (32 bits) | at A6, growing down: the second at `(a6)`, the third at `4(a6)` | `move.l d7,-(a6)` | `move.l (a6)+,d7` | D0–D6, A0–A4 | A5, A7; A6 moved only by the items |
| LH5801 | Y | at U, growing up: U points past the second item, its high byte at U−2, its low byte at U−1 | `LDA YH` / `SIN U` / `LDA YL` / `SIN U` | `DEC U` / `LDE U` / `STA YL` / `LDA (U)` / `STA YH` | A, X | S; U moved only by the items |
| 6502 | `zr0` (low byte), `zr0+1` | two arrays indexed by X: the second item's bytes at `rt_dlo,x` and `rt_dhi,x`, the third's at `rt_dlo+1,x` and `rt_dhi+1,x` | `dex` / `lda zr0` / `sta rt_dlo,x` / `lda zr0+1` / `sta rt_dhi,x` | `lda rt_dlo,x` / `sta zr0` / `lda rt_dhi,x` / `sta zr0+1` / `inx` | A, Y, `zr1`–`zr5`, `zw` (8 bytes), `zt` (16 bytes) | S; pkforth's other zero-page bytes; X moved only by the items |
| 6809 | D (A the high byte, B the low one) | at U, growing down: the second item at `,u`, the third at `2,u` | `pshu d` | `pulu d` | X, Y, `zw` (2 bytes at 0010h) | S, DP; U moved only by the items |
| 8086 | BX | at SI, growing down: the second at `[si]`, the third at `[si+2]` | `dec si` / `dec si` / `mov [si],bx` | `mov bx,[si]` / `inc si` / `inc si` | AX, CX, DX, DI, BP, ES | SP, DS, SS, the direction flag (clear); SI moved only by the items |
| HD61700 | `$0` (low byte), `$1` | at US, growing down | `PHUW $1` | `PPUW $0` | `$2`–`$19`, IX, IY, IZ | `$20`–`$31`, SS, SX, SY, SZ, UA; US moved only by the items |

The cells are 16 bits on the Z80, the LH5801, the 6502, the 6809, the 8086 and the HD61700, 24 on the eZ80 and 32 on the 68000; in memory, low byte first, except on the 68000, the LH5801 and the 6809, high byte first ([4.2](04-runtime-model.md#42-cells-and-addresses)). [Chapter 4](04-runtime-model.md) has each processor's registers in full. The return addresses are on SP on the Z80, under the data, which is why a block keeps IX: in a word that calls others, IX holds that word's own return address ([4.a.3](04a-z80.md#4a3-how-calls-are-compiled)). The others keep them apart (SP, A7, S), so a block only gives back what it pushes there. On the 8086, data that a block puts in the code is read through CS (`mov ax,[cs:bx+my_table]`), since the data may be in another segment ([4.f.2](04f-8086.md#4f2-segments-and-addresses)).

The same `ADD4 ( a b c d -- sum )` on each of the others:

```asm
; eZ80
        ld      de, (ix+0)
        add     hl, de
        ld      de, (ix+3)
        add     hl, de
        ld      de, (ix+6)
        add     hl, de
        lea     ix, ix+9

; 68000
        add.l   (a6)+,d7
        add.l   (a6)+,d7
        add.l   (a6)+,d7

; LH5801, three times
        DEC     U
        LDE     U
        REC
        ADC     YL
        STA     YL
        LDA     (U)
        ADC     YH
        STA     YH

; 6502, three times
        clc
        lda     zr0
        adc     rt_dlo,x
        sta     zr0
        lda     zr0+1
        adc     rt_dhi,x
        sta     zr0+1
        inx

; 6809, three times
        addd    ,u++

; 8086, three times
        lodsw
        add     bx,ax

; HD61700, three times
        PPUW    $2
        ADW     $0,$2
```

And a word that leaves one item more, `( -- 7 )`, pushes the top first:

```asm
; Z80                   ; 68000                 ; 6502
        push    hl              move.l  d7,-(a6)        dex
        ld      hl, 7           moveq   #7,d7           lda     zr0
                                                        sta     rt_dlo,x
                                                        lda     zr0+1
                                                        sta     rt_dhi,x
                                                        lda     #7
                                                        sta     zr0
                                                        lda     #0
                                                        sta     zr0+1
```

## 5.b.4 Floats

Where a float is depends on `--float` ([6.3](06-float.md#63-how-a-float-is-laid-out)):

- **`f32` and `f64`, on the data stack:** a float is two cells (`f32`) or four (`f64`) of 16 bits each, sign-extended to the cell's width, the highest on top. With `f32`, the top item holds the sign, the exponent and the top 7 bits of the significand: on the Z80, the sign is bit 7 of H.
- **`f32-stack` and `f64-stack`, on a float stack:** the same cells, laid out as on the data stack, in a buffer of their own that grows down. The cell `(FSP)` holds the address of the top float: pass it to the block on the data stack, as any address. With `f32`, the top float's highest cell is at that address, then its lower one.
- **`bcd`** (the PC-G850V(S)): BASIC's numbers, 8 bytes each, on a stack of their own that grows up; `rt_bp` holds the address of the top number ([8.a-1.10](08a-1-g850-words.md#8a-110-basics-numbers)). On the PC-1500, `rt_bp` (high byte first) holds the address after the top number ([8.h.8](08h-pc1500.md#8h8-basics-numbers)).

On the data stack, a block that changes a float's sign changes a bit of the top item. Its stack effect counts cells: here, the float's two.

```forth
: FLIP ( r -- -r )  CODE ( lo hi -- lo hi' )
        ld      a, h
        xor     80h
        ld      h, a
  END-CODE ;
: MAIN  1.5E FLIP F. ;
```
Prints `-1.5`.

On the float stack, the block takes the address of `(FSP)` from the data stack, and gives the data stack its next item back:

```forth
\ pkforth --float f32-stack
: FLIP ( F: r -- -r )  (FSP) CODE ( fsp -- )
        ld      e, (hl)         ; DE: the top float
        inc     hl
        ld      d, (hl)
        ex      de, hl
        inc     hl              ; its high cell's high byte
        ld      a, (hl)
        xor     80h
        ld      (hl), a
        pop     hl
  END-CODE ;
: MAIN  2.5E FLIP F. DEPTH . ;
```
Prints `-2.5 0`.

## 5.b.5 One source for several processors

Each processor has its own assembly, so a program for several of them gives a block for each, chosen by [conditional compilation](05a-conditional-compilation.md):

```forth
CPU-Z80 [IF]
: TWICE ( n -- 2n )  CODE ( n -- 2n )
        add     hl, hl
  END-CODE ;
[THEN]
CPU-6502 [IF]
: TWICE ( n -- 2n )  CODE ( n -- 2n )
        asl     zr0
        rol     zr0+1
  END-CODE ;
[THEN]
CPU-8086 [IF]
: TWICE ( n -- 2n )  CODE ( n -- 2n )
        shl     bx, 1
  END-CODE ;
[THEN]
[UNDEFINED] TWICE [IF] : TWICE ( n -- 2n )  2* ; [THEN]
: MAIN  21 TWICE . ;
```
Prints `42`.

The last line gives the processors that have no block the same word in Forth.
