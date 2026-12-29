# 6. Floating point

How pkforth handles floating-point numbers: the formats it offers, how a float is laid out on the stacks and in memory, where each format's code is, what the compiler computes itself, and what each format costs in speed and size on each processor. The float words themselves are in [5.12](05-words.md#512-floating-point).

## 6.1 The formats

`--float` ([2](02-command-line.md)) chooses one format for the whole program:

| `--float` | Numbers | Digits | Range | Where they are | Computed by |
|---|---|---|---|---|---|
| `f32` (the default) | IEEE 754 single precision (binary32) | about 7 | 1.2E-38 to 3.4E38 (subnormal down to 1.4E-45) | two cells on the data stack | a routine of each processor, in assembly |
| `f32-stack` | the same | | | a float stack, two cells each | the same routines, in place on the float stack |
| `f64` | IEEE 754 double precision (binary64) | about 16 | 2.2E-308 to 1.8E308 (subnormal down to 4.9E-324) | four cells on the data stack | Forth (`lib/float/f64*.fs`), its inner loops in assembly; on the 68000, `F+` `F-` `F*` `F/` and the comparisons in assembly |
| `f64-stack` | the same | | | a float stack, four cells each | the same words, on the float stack |
| `bcd` (`--target g850` and `pc1500` only) | the numbers of the machine's BASIC, in decimal | 10 | 1E-99 to 9.999999999E99 | a float stack, 8 bytes each | the ROM's own routines |

Every program uses the same float words, whatever the format: one that keeps to them (`FDUP` and not `2DUP`, `F@` and not `2@`, `FCONSTANT` and not `2CONSTANT`) compiles with each.

Which to choose:

- **`f32`**, the default, is the fastest and the smallest, and its floats mix with the data stack's other values: a float is a double's two cells, so `2DUP` and `2@` work on it, as in Forth850.
- **`f32-stack`** gives the floats a stack of their own, as the standard and most Forths do: `1E 2E F+` leaves nothing on the data stack. It costs some speed and about 400 bytes ([6.6](#66-speed)).
- **`f64`** and **`f64-stack`**, for 16 digits, are 6 to 24 times slower than single precision, and a program that uses the main float words takes 3 to 7 KB more; on the 68000, whose arithmetic is in assembly, 1.4 to 2.6 times slower and 1 KB more ([6.6](#66-speed), [6.7](#67-size)).
- **`bcd`** computes as BASIC does, in decimal, with BASIC's functions (`FSQRT` `FSIN` `FLN` `F**`…), and shares BASIC's variables ([8.a-1.10](08a-1-g850-words.md#8a-110-basics-numbers)). It is the slowest: BASIC's routines are about 17 times slower than `f32` ([8.a-2.5](08a-2-g850-performance.md#8a-25-the-sieve-integers-floats-basics-numbers-and-basic)).

## 6.2 IEEE 754

With `f32`, `f32-stack`, `f64` and `f64-stack`, every operation gives the result that IEEE 754 defines:

- **Rounding.** Each result is the exact result rounded to the nearest float, ties to even. The bits are the same on every processor, and in the compiler.
- **The special values.** A result too large is an infinity; one without a value (`0E 0E F/`, infinity minus infinity) is a NaN ("not a number"); one too small is a subnormal number, then 0. Zero has a sign: `0E FNEGATE` is -0, which equals 0.
- **Comparisons.** A NaN is unordered: every comparison with it is false, except `F<>`, which is true. `F0<` is false for -0 and for a NaN.
- **No exceptions.** The float words raise none, except `F>D` and `F>S` (-11) for a float outside their range, an infinity or a NaN. `F.` prints `inf`, `-inf` and `nan`.
- **Conversions.** `>FLOAT` and literals give the float nearest to the decimal number (its first 9 significant digits in single precision, 19 in double precision), and `REPRESENT` and `F.` give the exact digits, rounded to the nearest: both compute with integers as long as they need to.

## 6.3 How a float is laid out

A float's bits are IEEE's: the sign, then the exponent, then the fraction, the highest bit first. pkforth cuts them into pieces of 16 bits:

- **`f32`, on the data stack:** two cells, the high 16 bits on top, sign-extended to the cell's width, the low 16 bits under them. 1.0 (3F800000h) is `0 $3F80`, the high cell on top. With 24-bit or 32-bit cells (the eZ80, the 68000), the cells hold only 16 bits each.
- **`f64`, on the data stack:** four cells of 16 bits each, the highest on top, sign-extended: `x0 x1 x2 x3`, x0 the lowest 16 bits.
- **In memory** (`F!` `F@` `F,` `FVARIABLE`): the same cells as `2!` stores a double, the highest first, each in the processor's byte order. A float takes two cells: 4 bytes with 16-bit cells, 6 on the eZ80, 8 on the 68000. On the Z80, 1.0 is the bytes `80 3F 00 00`, neither a big-endian nor a little-endian float; on the LH5801 and the 6809 `3F 80 00 00`; on the 6502, the 8086 and the HD61700 `80 3F 00 00`, as on the Z80; on the eZ80 `80 3F 00 00 00 00`; on the 68000 `00 00 3F 80 00 00 00 00`. A float's memory is to be read with `F@`.
- **On a float stack** (`f32-stack`, `f64-stack`): the same cells, laid out as they would be on the data stack, in a buffer of their own that grows down. A cell `(FSP)` holds the address of the top float.
- **`bcd`:** BASIC's 8 bytes, 12 BCD digits with the exponent and the sign ([8.a-1.10](08a-1-g850-words.md#8a-110-basics-numbers), [8.h.8](08h-pc1500.md#8h8-basics-numbers)), on a stack of their own: below the return stack on the PC-G850VS ([8.a](08a-g850.md)), after the program's data on the PC-1500.

## 6.4 Where the code is

### Single precision: a routine of each processor

`F+` `F-` `F*` `F/` `FTRUNC` `FLOOR` `FROUND` `D>F` `F>D` and the comparisons are primitives: each compiles to a call to a routine in assembly, in `rt/CPU/`. The processors give the same bits:

| Processor | Files | How |
|---|---|---|
| Z80 | `rt/z80/fmath_*.asm` (the arithmetic, rounding and packing, the special values), `fop_*.asm` (the words' entries), `fcmp.asm`, `fscale.asm`, `fstack.asm` | the operands in BCDE and BCDE′, with 16-bit additions and shifts; the multiplication by shift and add ([10.a](10a-z80.md)) |
| eZ80 | `rt/ez80/`: the Z80's code in ADL mode, `fop.asm` for the entries | the 16-bit operations take the `.sil` suffix ([8.c](08c-ez80.md)) |
| 68000 | `rt/m68k/fadd.asm` `fmul.asm` `fdiv.asm` `fint.asm` `fconv.asm` `fcmp.asm` `fmath.asm`… | the float in one register; `MULU` and `DIVU` for the significands |
| LH5801 | `rt/lh5801/fadd.asm` `fmul.asm` `fdiv.asm` `fint.asm` `fconv.asm` `fcmp.asm` `fmath.asm`… | the floats in scratch memory, a byte at a time ([8.g](08g-lh5801.md)) |
| 6502 | `rt/6502/fadd.asm` `fmul.asm` `fdiv.asm` `fint.asm` `fconv.asm` `fcmp.asm` `fmath.asm`… | the floats in the zero page, a byte at a time, X indexing the operand ([4.e](04e-6502.md)) |
| 6809 | `rt/6809/fadd.asm` `fmul.asm` `fdiv.asm` `fint.asm` `fconv.asm` `fcmp.asm` `fmath.asm`… | the floats in the direct page, two bytes at a time in D; the multiplication by `MUL`, the division by shift and subtract ([4.h](04h-6809.md)) |
| 8086 | `rt/8086/fadd.asm` `fmul.asm` `fdiv.asm` `fint.asm` `fconv.asm` `fcmp.asm` `fmath.asm`… | the floats in pairs of registers (DX:AX, BX:CX); `MUL` and `DIV` for the significands ([4.f](04f-8086.md)) |
| HD61700 | `rt/hd61700/fadd.asm` `fmul.asm` `fdiv.asm` `fint.asm` `fconv.asm` `fcmp.asm` `fmath.asm`… | the floats in registers, up to 8 bytes at a time; the multiplication and the division by shift and add, or subtract ([4.g](04g-hd61700.md)) |

The comparisons have one routine of their own (`fcmp.asm`): `(FCMP)` `( r1 r2 -- n )` gives -1, 0 or 1 as r1 is below, equal to or above r2, and 2 when one of them is a NaN. `F=` is `(FCMP) 0=`, `F<` is `(FCMP) -1 =`, `F<=` is `(FCMP) 1+ 2 U<`, and so on.

`FNEGATE` and `FABS` are a few instructions inline, which flip or clear the sign bit. `F.SCALE` (`fscale.asm`) scales a float by a power of ten, the core of `REPRESENT` and `F.`. The other float words are Forth, the same on every processor, in the prelude (`lib/prelude.fs`): `>FLOAT`, `REPRESENT`, `F.`, `FMAX`, `FMIN`, `F0=`, `F0<`, `S>F`, `F>S`…

A program includes only the routines it uses ([3](03-how-a-program-is-compiled.md)).

### Double precision: Forth, with its loops in assembly

Three files redefine every float word for `f64`, in Forth: `lib/float/f64.fs` (the pieces below), `f64-ops.fs` (`F+` `F-` `F*` `F/` and `(CMP)`) and `f64-words.fs` (the others). A float is taken apart into a record: its significand as four limbs (pieces of 16 bits, each in a cell, whatever the cell's width), its exponent, its sign and its kind (zero, finite, infinite or NaN). The words compute on the records, round and pack the result.

The loops over the limbs are primitives, a routine of each processor (`rt/CPU/f64limb.asm`): `(N+)` `(N-)` add and subtract numbers of several limbs, `(N*S)` `(N*+)` `(N*-)` multiply them by one limb, `(N/S)` divides them by one, `(NSHL)` `(NSHR)` shift them, `(NCMP)` compares them, `(CLZ)` counts the zeros above a limb's top bit ([5.15](05-words.md#515-internal-names)). The 68000 multiplies and divides with `MULU` and `DIVU`, the eZ80 with `MLT`, the 8086 with `MUL` and `DIV`, the 6809 multiplies with `MUL`; the Z80, the LH5801, the 6502 and the HD61700, which cannot multiply, by shift and add. `(N/S)` divides a byte at a time when the divisor is below 256, as when printing in decimal.

The comparisons of `f64` are Forth too: `(CMP)` `( r1 r2 -- n )` gives -1, 0, 1 or 2, like `(FCMP)`.

**On the 68000**, `F+` `F-` `F*` `F/` and `(CMP)` are routines in assembly (`rt/m68k/f64.asm`), in place of `f64-ops.fs`: the primitives `(F64+)` `(F64-)` `(F64*)` `(F64/)` `(F64CMP)`, which the compiler names `F+` `F-` `F*` `F/` `(CMP)` on that processor (`f64_native` in `src/cpu.c`). A double is in two 32-bit registers: its significand is added with `ADD`/`ADDX`, multiplied with 16 `MULU`, and divided bit by bit, 56 bits of quotient for the 53 kept and the rounding. The other words of `f64-words.fs` (`F.`, `>FLOAT`, `FROUND`, `F>D`…) stay Forth and call them. The results are the same bits as the Forth's.

### The float stack

`lib/float/float-stack.fs` gives the float stack of `f32-stack` and `f64-stack`: the buffer, of `--fstack` floats (16 by default, 1 to 1,000), `(FSP)`, and the words that move floats (`FDUP` `FDROP` `FSWAP` `FOVER` `FROT` `FNIP` `FTUCK` `FDEPTH` `F@` `F!`), which work on the floats where they are. Nothing checks the stack's depth at run time.

Then:

- **`f32-stack`** (`lib/float/float-stack-f32.fs`): `F+` `F-` `F*` `F/` `FTRUNC` `FLOOR` `FROUND` compute in place on the float stack. `F+` is `(FSP) (FS+)`: a routine of each processor (`rt/CPU/fstack.asm`) reads the two top floats where they lie, calls the same routine as `f32`'s `F+`, writes the result in their place and moves `(FSP)`. The comparisons read the two floats there (`(FSCMP)`, `rt/CPU/fcmp.asm`). `FNEGATE` and `FABS` change the sign bit where it is. The other words take the floats off the float stack, run `f32`'s words, and put the result back.
- **`f64-stack`** (`lib/float/float-stack-f64.fs`): each word takes its floats off the float stack, runs `f64`'s word on them, and puts the result back. Its time is in the arithmetic: the moves add 2 to 8%, and 13 to 110% on the 68000, whose arithmetic is quicker.

### BASIC's numbers

With `bcd`, `F+` `F-` `F*` `F/` `FNEGATE` `FABS` `FLOOR`, the comparisons, BASIC's functions, `S>F` and the float stack's words are BASIC's routines in the ROM, called through `rt/z80/targets/g850/bcd.asm` ([8.a](08a-g850.md)) and `rt/lh5801/targets/pc1500/bcd.asm` ([8.h.8](08h-pc1500.md#8h8-basics-numbers)). Each copies its numbers between the float stack and the ROM's registers. The other float words are Forth, the same on both machines, in `lib/float/bcd.fs`; what depends on the machine is in `lib/targets/<name>/bcd.fs`. The PC-1500's comparisons are pkforth's own, and its `FMOD`, `FFACT`, `FCUR` and hyperbolic functions are Forth: its ROM has none.

## 6.5 At compile time

The compiler computes floats as the machine would, with the same bits:

- **Literals** (`1E`, `1.5E3`, `-2.5e-3`) are converted while compiling, by the compiler's own IEEE arithmetic (`src/fmath.c`, in C): a literal costs a push at run time. `1.5` without an `E` is a double, not a float ([5.13](05-words.md#513-number-syntax)).
- **Float words on literals** are computed too: with `f32` and `f32-stack`, `1E 3E F/` compiles to its result, in a definition or outside one (`1E 3E F/ FCONSTANT THIRD`). The evaluator ([11.7](11-inside-the-compiler.md#117-the-compile-time-evaluator)) runs the float primitives with `src/fmath.c` ([11.8](11-inside-the-compiler.md#118-floating-point-at-compile-time)), and the optimiser folds them ([9.5](09-optimisations.md#95-constant-folding)).
- **With `f64` and `f64-stack`**, the float words on literals are computed outside a definition, by the evaluator running `lib/float/f64*.fs` as the machine does; on the 68000, its `F+` `F-` `F*` `F/` and comparisons with `src/fmath.c` (`f64_add()`…), which give the same bits as its routines.
- **With `bcd`**, only literals, `FCONSTANT` and the float stack's words are computed while compiling.

## 6.6 Speed

The time of each word, in each format, on each processor's simulator ([8](08-platforms.md#84-simulators)): T-states on the Z80 (8 MHz on the PC-G850VS: 8,000 T-states take 1 ms), cycles on the others. Each is the time of the word alone, the operands already on the stack, with pkforth's default options.

| Word | Format | Z80 | eZ80 | 68000 | LH5801 | 6502 | 6809 | 8086 | HD61700 |
|---|---|---|---|---|---|---|---|---|---|
| `F+` | `f32` | 621 | 263 | 1,122 | 4,719 | 827 | 547 | 1,136 | 1,702 |
| | `f32-stack` | 1,005 | 320 | 1,280 | 4,856 | 1,037 | 603 | 1,235 | 1,883 |
| | `f64` | 13,528 | 5,345 | 1,824 | 26,502 | 13,566 | 4,419 | 7,602 | 13,836 |
| | `f64-stack` | 14,389 | 5,659 | 2,496 | 28,531 | 14,488 | 4,649 | 8,279 | 14,734 |
| `F*` | `f32` | 1,962 | 470 | 1,088 | 8,933 | 2,119 | 729 | 1,280 | 3,574 |
| | `f32-stack` | 2,346 | 527 | 1,246 | 9,070 | 2,370 | 784 | 1,379 | 3,755 |
| | `f64` | 36,476 | 11,214 | 2,770 | 102,029 | 22,388 | 7,635 | 11,427 | 37,205 |
| | `f64-stack` | 37,337 | 11,528 | 3,442 | 104,058 | 23,116 | 7,865 | 12,104 | 38,103 |
| `F/` | `f32` | 3,048 | 848 | 2,332 | 18,639 | 3,662 | 2,095 | 1,558 | 5,609 |
| | `f32-stack` | 3,432 | 905 | 2,490 | 18,776 | 3,839 | 2,151 | 1,657 | 5,781 |
| | `f64` | 53,221 | 17,105 | 5,774 | 147,219 | 34,373 | 12,546 | 15,857 | 54,197 |
| | `f64-stack` | 54,082 | 17,419 | 6,446 | 149,248 | 35,272 | 12,776 | 16,534 | 55,095 |
| `F<` | `f32` | 452 | 192 | 292 | 777 | 462 | 161 | 332 | 550 |
| | `f32-stack` | 679 | 193 | 270 | 824 | 588 | 160 | 256 | 522 |
| | `f64` | 2,590 | 1,933 | 404 | 4,388 | 1,704 | 684 | 1,664 | 2,612 |
| | `f64-stack` | 3,157 | 2,099 | 792 | 5,741 | 2,299 | 846 | 1,973 | 3,049 |
| `FSWAP` | `f32` | 92 | 59 | 88 | 329 | 86 | 58 | 137 | 0 |
| | `f32-stack` | 442 | 191 | 328 | 1,141 | 482 | 114 | 339 | 360 |

- **The float stack** costs most where the data stack is fastest: on the Z80, whose data stack is its hardware stack, `F+` takes 60% longer on a float stack; on the 6502 25%, on the eZ80 22%, on the 68000 14%, on the HD61700 11%, on the 8086 9%, on the 6809 10%, the LH5801 3%. Moving floats (`FSWAP` `FDUP` `FOVER`) costs 2.5 to 6 times more there than on the data stack; on the HD61700, `FSWAP` on the data stack is a change of registers, and often costs nothing.
- **Double precision** is 4 to 24 times slower than single precision on the Z80, the eZ80, the LH5801, the 6502, the 6809, the 8086 and the HD61700: the most on the Z80 and the eZ80, whose single-precision routines are quick; the least on the LH5801, whose single precision is already slow. On the 68000, whose double-precision arithmetic is in assembly, it is 1.4 to 2.6 times slower.
- **Printing.** On the Z80, `F.` takes about 160,000 T-states (20 ms) in double precision, and `>FLOAT` about 225,000 for 17 digits.
- **BASIC's numbers**, on the PC-G850VS: `F+` takes 4,700 to 9,000 T-states ([8.a-1.10](08a-1-g850-words.md#8a-110-basics-numbers)). On the PC-1500, `F+` takes about 2,400 cycles, less than in `f32` ([8.h.8](08h-pc1500.md#8h8-basics-numbers)).

## 6.7 Size

A program includes only the routines it uses. On the Z80:

| | `f32` | `f64` |
|---|---|---|
| `F+` and `F-` | about 600 bytes | about 2,200 |
| the four operations | 1,300 | 4,000 |
| a program that prints with `F.` | 2,400 | 4,700 |
| every float word | | 9,900 |

- `>FLOAT`, whose exact conversion is in Forth, adds about 3,000 bytes.
- By default, each float word is inline: 9 to 20 bytes around the call to its routine. With `--size`, on the Z80 platforms, it is a 3-byte call ([10.a](10a-z80.md)).
- `f32-stack` adds the float stack's words, about 400 bytes for a program that uses most of them; `f64-stack` about 300.
- On each processor, a program that uses `F+` `F-` `F*` `F/` `F<` and `F=`, without printing, takes 1,350 bytes on the Z80, 1,600 on the eZ80, 1,130 on the 68000, 2,090 on the LH5801 and 1,770 on the 6502 with `f32`; 4,350, 6,520, 1,780, 7,410 and 9,300 with `f64`. The HD61700's takes 10 % less than the Z80's with `f32`, 4 % less with `f64`. The 8086's code is the shortest of the 16-bit processors': 13 % smaller than the Z80's on a program of these operations, with both formats.

## 6.8 How the floats are tested

Every format is checked against IEEE 754 on each processor, by programs of `pkforth/tests/` ([12](12-testing-the-compiler.md)):

- **`fops.py`** runs random operands through `F+` `F-` `F*` `F/` `FTRUNC` `FLOOR` `FROUND` `F>D` `D>F`, the comparisons, `FMAX` and `FMIN`, compiled for a machine, and compares each result, bit for bit, with Python's IEEE arithmetic (`--stack` through the float stack of `f32-stack`).
- **`f64ops.py`** does the same for `f64` and `f64-stack`, the 68000's routines among them; `f64limb.fs` checks the limb primitives.
- **`ffuzz.py`** compares the machine's results with the compiler's evaluator on random expressions, and `fmath/fmath_check.py` the compiler's own arithmetic (`src/fmath.c`) with the host's.
- The test files (`tests/*.fs`) run with each `--float`, on every target, with `--size` and `--no-opt`, and on the PC-G850VS's real ROM in rt850 ([8.a](08a-g850.md)); `forth/bfuzz.py`, in the kit, checks `bcd` against BASIC's own `EVAL`, and `pc1500.py` does so on the PC-1500's ROMs ([8.h.7](08h-pc1500.md#8h7-testing)).
