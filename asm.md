# Inline assembly in pkforth: `ASM … END-ASM` and `CODE … END-CODE`

Status: **proposal, for review**. Nothing here is implemented.

## 1. Goal

Let a program write machine code where Forth has no word for the job: a ROM or OS call that no word covers, an I/O port or hardware register, a special instruction, an inner loop the compiler does not get right. The code must cost no more than the same instructions written by hand around compiled Forth, on every processor pkforth supports (Z80, eZ80, 68000, LH5801, 6502).

What the programmer has to know must be as little as possible: no register conventions of pkforth's, no list of the registers the code changes.

## 2. Two forms

| Form | Where | The body sees | Best for |
|---|---|---|---|
| `ASM ( effect ) … END-ASM` | inside a colon definition | named items, placed by the compiler | short code inlined among Forth words: ports, ROM calls, special instructions |
| `CODE name ( effect ) … END-CODE` | a definition of its own | the data stack in memory, the classic Forth way | whole routines, code ported from other Forths |

`ASM` is the efficient form on every processor. `CODE` is the familiar one, cheap on the Z80 and costlier elsewhere (§7).

## 3. `ASM … END-ASM`

```forth
: PORT@ ( port -- byte )
  ASM ( port:bc -- byte:a )
    in   a, (c)
  END-ASM ;
```

### 3.1 The header

The header is a stack effect, `( inputs -- outputs )`, required. It tells the compiler how many items the block takes and leaves; the compiler handles the stack around the block, so the body never moves the data stack (§3.4 has the one exception).

Each item has a name. An item may have a constraint after a colon:

| Constraint | Meaning |
|---|---|
| none | the compiler chooses the place (§4) |
| a register: `:hl`, `:bc`, `:a`, `:d0`… | the item is delivered in (input) or taken from (output) that register; for an output in an 8-bit register, the compiler fills the high byte(s) with 0 |
| `:sp` | Z80 only: the item stays on the data stack in memory, at SP; the body pops it (input) or pushes it (output) |

**An output named like an input is the same place.** In `( a b -- a )` the result replaces `a` where it is, with no copy. An output with a new name gets a place of its own, so the body can write it before it has read every input.

Constraints are needed mostly for ROM calls, where the routine fixes the registers. When an instruction fixes a register (`add hl, de` on the Z80), the compiler finds it by itself (§4).

### 3.2 The body

The body is assembly in the processor's own syntax, the one pkforth writes and assembles ([chapter 13](docs/pkforth/13-the-assembler.md)), one instruction per line, with these substitutions:

| Text | Becomes |
|---|---|
| `{x}` | the place of item `x`: a register, a zero-page address, an indexed operand |
| `{x.lo}`, `{x.hi}` | the low and high byte of `x`, on the 8-bit processors: `l` / `h` for HL, `zr0` / `zr0+1` on the 6502 |
| `{@name}` | a label local to this copy of the block, so that a word holding it can be inlined any number of times |

The body is assembled by pkforth's own assembler for the target. A mistake is reported at compile time, at the Forth file and line of the instruction, like any other error.

### 3.3 What the compiler works out from the body

The programmer declares nothing but the header. Assembling the body, the compiler records, for each instruction, what it writes:
- **registers and flags.** The compiler saves only those of its own values that are live and that the body overwrites. There is no clobber list to write, and none to get wrong.
- **memory.** A store anywhere in the body makes the compiler reload, after the block, the values it had kept in registers from memory. A body with no store keeps them.
- **calls.** A `call`, `jsr`, `rst`, `trap` or other jump out of the block counts as overwriting every register and memory, as a call to a Forth word does. ROM calls need no annotation.
- **the data stack's register.** If the body changes the register that holds pkforth's data stack, the compiler saves it before the block and restores it after: X on the 6502, IX on the eZ80, A6 on the 68000, U on the LH5801. On the Z80 the data stack is SP itself, hence §3.4.

This needs a table, for each processor, of what each instruction writes. An instruction the table does not know is taken to write everything: a gap in a table costs speed, never correctness.

### 3.4 The rules for the programmer

1. **Declare the stack effect** in the header, with constraints where a register is fixed by something outside the block (a ROM routine's inputs and outputs).
2. **Name the items with `{x}`**, `{x.lo}` and `{x.hi}` where a byte is needed.
3. **Leave the stack pointer as the header says.** Each `:sp` input is popped once, each `:sp` output pushed once, and every other `push` has its `pop`. When the body has no branch, the compiler counts and reports a mismatch.

### 3.5 Several processors

`ASM` with no name is assembled for the target. A word may hold one body per processor:

```forth
: PORT@ ( port -- byte )
  ASM z80 ( port:bc -- byte:a )   in a, (c)   END-ASM
  ASM 6502 ( port -- byte )       …           END-ASM ;
```

Only the target's body is used. A target with no body gives an error where the word is used, as a machine word does on a platform that lacks it; a word that is never called is not checked. A body cannot run in the compile-time evaluator: at compile time and under `--run`, it is an error, as for machine words.

## 4. How the compiler places the items

Substituting a fixed kind of place does not work: an item's place must suit every instruction that uses it. Some examples of what would break:
- Z80: `add {a}, de`, `jp ({a})` and `ld sp, {a}` take only HL (or IX, IY); arithmetic needs a register, and `add a, (addr)` does not exist.
- 6502: an item in the stack's arrays would be `rt_dlo+1,x`, which `cpx`, `cpy`, `stx`, `ldx`, `jmp` and the NMOS `bit` cannot take; `lda ({p}),y` needs `p` in the zero page.
- Silently wrong code: a body that writes E while `b` is in DE, or that changes X while items are at `rt_dlo+n,x`.

So the compiler chooses each item's place from its uses. For each item:
1. **Where it already is**, if every instruction that uses it encodes with that place and the body does not break the place (writing X rules out `rt_dlo+n,x`; writing E before the last read of `b` rules out DE for `b`). Nothing is copied.
2. **Otherwise the cheapest place that works**, with a copy before the block: a free register on the Z80 (HL for `add {a}, de`), the zero page on the 6502.
3. **Else an error**, naming the item and the instruction, at its line.

The compiler asks the assembler whether an instruction encodes with a place; a block has a few items and a processor a few kinds of place, so the search is small. Outputs are placed the same way; the compiler then records where each output is, and the code after the block uses it from there.

Errors that stay the programmer's: a 16-bit item in an 8-bit instruction (`ld a, {x}`: "x is 16 bits: {x.lo}?"), and uses that no place satisfies. Both are reported at compile time.

## 5. Examples

### 5.1 `+` (Z80)

```forth
: MY+ ( a b -- a+b )
  ASM ( a b -- a )
    add  {a}, {b}
  END-ASM ;
```

`add` takes only HL as its destination, so the compiler places `a` in HL and `b` in DE or BC. When the two top items are already in HL and DE, which is where the compiler usually keeps them, nothing is added around `add hl, de`. Writing `( a:hl b:de -- a )` gives the same code.

### 5.2 `+` (6502)

```forth
: MY+ ( a b -- a+b )
  ASM ( a b -- b )
    clc
    lda  {b.lo}
    adc  {a.lo}
    sta  {b.lo}
    lda  {b.hi}
    adc  {a.hi}
    sta  {b.hi}
  END-ASM ;
```

The result builds up in `b`, the top of the stack, in `zr0`; `a` is read where it is (`rt_dlo,x` if it is in the stack's arrays). After the block, the compiler drops `a` with an `inx`. Building the result in `a` instead would cost a copy to `zr0`.

### 5.3 `ADD4 ( a b c d -- a+b+c+d )`

Z80: four 16-bit items do not fit in the free registers. The lower three stay on the stack:

```forth
: ADD4 ( a b c d -- a+b+c+d )
  ASM ( a:sp b:sp c:sp d:hl -- d )
    pop  de        ; c
    add  hl, de
    pop  de        ; b
    add  hl, de
    pop  de        ; a
    add  hl, de
  END-ASM ;
```

6502: every item has a place; the result builds up in `d`, the top:

```forth
: ADD4 ( a b c d -- a+b+c+d )
  ASM ( a b c d -- d )
    clc
    lda  {d.lo}
    adc  {c.lo}
    sta  {d.lo}
    lda  {d.hi}
    adc  {c.hi}
    sta  {d.hi}
    clc
    lda  {d.lo}
    adc  {b.lo}
    sta  {d.lo}
    lda  {d.hi}
    adc  {b.hi}
    sta  {d.hi}
    clc
    lda  {d.lo}
    adc  {a.lo}
    sta  {d.lo}
    lda  {d.hi}
    adc  {a.hi}
    sta  {d.hi}
  END-ASM ;
```

With the items where they arrive, `{c.lo}` becomes `rt_dlo,x`, `{b.lo}` `rt_dlo+1,x`, `{a.lo}` `rt_dlo+2,x`, `{d.lo}` `zr0`, and three `inx` after the block drop `a`, `b` and `c`.

In both cases, `: ADD4 + + + ;` compiles to the same code, and folds constants besides: arithmetic is better written in Forth. These examples show the syntax; `ASM` is for what Forth cannot say.

### 5.4 A ROM call (Z80, PC-G850V(S))

```forth
: CHAR-AT ( x y -- c )
  ASM ( x:e y:d -- c:a )
    call  ROUTINE        ; a ROM routine taking E and D, returning A
  END-ASM ;
```

The constraints come from the routine. The `call` makes the compiler treat every register and memory as changed (§3.3). (`ROUTINE` stands for an address from `inc/g850.inc`; the example's routine is illustrative.)

## 6. Why not only `CODE … END-CODE`

A `CODE` word finds its arguments where a calling convention puts them. pkforth has none to offer:
- inside a word, items move between registers as the code needs; at each call to a `CODE` word the compiler would put the stack into one canonical layout and reload from it, the cost the virtual stack exists to avoid;
- a convention that programs depend on can never change, on any of the five processors; `{x}` stays true whatever the compiler does;
- each use of a `CODE` word is a call; an `ASM` block is inline, and `PORT@` is one `in a, (c)` when its operand is in place.

And only `ASM` lets the compiler save exactly what is live, and sit inside an `IF` or a `DO` among Forth words.

## 7. `CODE … END-CODE`

```forth
CODE ADD4 ( a b c d -- a+b+c+d )
  pop  hl        ; d
  pop  de        ; c
  add  hl, de
  pop  de        ; b
  add  hl, de
  pop  de        ; a
  add  hl, de
  push hl
END-CODE
```

The body sees the whole data stack in memory, in the classic Forth way, with no item in a register: before the body the compiler stores its stack registers to memory (`push hl` on the Z80), and after it loads the top back (`pop hl`). The stack effect is still required: after the body, the compiler must know how deep the stack is, which it cannot deduce from assembly with branches. The rules of §3.3 (what the body writes) and the per-processor bodies of §3.5 apply as for `ASM`.

**Cost.** On the Z80 the peephole optimiser already removes a `push X` followed by `pop X` and turns `push hl` / `pop de` into two `ld`: the example above compiles to the same code as `ASM` with `:sp` (§5.3). Elsewhere the stack is memory behind an index or a pointer (`rt_dlo,x`, `(ix+n)`, `(a6)`, `(u)`), and no pair of neighbouring lines cancels out: the 6502's `+` is 17 instructions in this form, against 7 with `ASM`. The compiler would also store every stack register it holds, not only the block's inputs.

**The promise it makes.** `CODE` fixes where the data stack is, in memory, for each processor (the tables of [chapter 4](docs/pkforth/04-runtime-model.md)): SP on the Z80, IX on the eZ80, A6 on the 68000, U on the LH5801, `rt_dlo`/`rt_dhi` indexed by X on the 6502. That layout becomes a public interface. `ASM` makes no such promise.

## 8. Per processor

| | Data stack in memory | Item halves | Notes |
|---|---|---|---|
| Z80 | SP | `{x.lo}` `{x.hi}`: `l` `h`, `e` `d`, `c` `b` | three free pairs (HL, DE, BC); `:sp` for more items; the alternate registers are the float code's |
| eZ80 | IX | `{x.lo}` `{x.hi}`; the upper byte of a 24-bit register is not addressable on its own | 24-bit cells, ADL mode |
| 68000 | A6 | none needed: sizes are in the instruction (`.b`, `.w`, `.l`) | D0–D6 and A0–A4 free; A5 is the machine's |
| LH5801 | U, growing up | `{x.lo}` `{x.hi}`: `yl` `yh`, `xl` `xh` | the top in Y, X and A free; cells high byte first |
| 6502 | `rt_dlo`/`rt_dhi` indexed by X | `{x.lo}` `{x.hi}`: `zr0` `zr0+1`, `rt_dlo+n,x` `rt_dhi+n,x` | items in the zero page or the arrays; A and Y free |

## 9. Open questions

1. **Immediate operands.** `5 +` compiles to `adc #5` with the built-in `+`; an `ASM` block gets the 5 in a place first. A constraint such as `:imm` would let a constant through as an immediate operand. Left out until a use needs it.
2. **The eZ80's upper byte.** Whether `{x.up}` should exist, and what it becomes for an item in a register.
3. **`CODE` inlined or called.** A small `CODE` word could be inlined like any small word; whether the size rules of the inliner apply unchanged.
4. **Branches out of the block.** Whether a body may jump to a label outside it (a Forth word's code, a runtime routine), and what the compiler then assumes.
5. **Mixing with `:sp` on other processors.** Whether `:sp` (an item left on the stack in memory, read by the body) is worth having on the eZ80, 68000 and LH5801, whose stacks are indexed.
6. **Order of the work.** Proposed: the Z80 and the 6502 first (they have byte halves and the most irregular operands), then the eZ80, the LH5801 and the 68000.
