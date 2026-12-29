# 5.a Conditional compilation

One source can serve several machines, or several float formats, and keep only what applies to each: `[IF]` compiles a part of the source or skips it, by a flag known at compile time. The flag usually comes from a constant that pkforth defines from its command line, such as `CPU-Z80` or `TARGET-C64` ([5.a.2](#5a2-what-the-program-is-compiled-for)), or from `[DEFINED]`, which tells whether a word exists. The words are listed with the others in [chapter 5](05-words.md#510-compiler-words); this page has their details.

| Word | Stack | Description |
|---|---|---|
| <a href="#lbracket-if-rbracket"><code>[IF]</code></a> | `( flag -- )` | Compile what follows only if flag is true, up to `[ELSE]` or `[THEN]`. |
| <a href="#lbracket-else-rbracket"><code>[ELSE]</code></a> | `( -- )` | Begin the part of `[IF]` that is compiled when its flag is false. |
| <a href="#lbracket-then-rbracket"><code>[THEN]</code></a> | `( -- )` | End an `[IF]`. |
| <a href="#lbracket-defined-rbracket"><code>[DEFINED]</code></a> | `( "name" -- flag )` | True if the word exists on this target. |
| <a href="#lbracket-undefined-rbracket"><code>[UNDEFINED]</code></a> | `( "name" -- flag )` | True if the word does not exist on this target. |
| [`CPU-Z80`](#cpu-flags) … | `( -- flag )` | True for the processor compiled for: `CPU-Z80`, `CPU-EZ80`, `CPU-68000`, `CPU-LH5801`, `CPU-6502`, `CPU-6809`, `CPU-8086`, `CPU-80186`, `CPU-HD61700`. |
| [`TARGET-G850`](#target-flags) … | `( -- flag )` | True for the platform compiled for: one for each `--target`. |
| [`/CELL`](#slash-cell) | `( -- n )` | The size of a cell in bytes. |
| [`BIG-ENDIAN`](#big-endian) | `( -- flag )` | True if cells are stored high byte first. |
| [`/FLOAT`](#slash-float) | `( -- n )` | The size of a float in bytes. |
| [`FLOAT-F32`](#float-flags) [`FLOAT-F64`](#float-flags) [`FLOAT-BCD`](#float-flags) [`FLOAT-STACK`](#float-flags) | `( -- flag )` | The float format and stack of `--float`. |
| [`PKFORTH`](#pkforth) | `( -- n )` | pkforth's version; defined only by pkforth. |

## 5.a.1 The words

`[IF]` compiles a part of the source or skips it, by a flag known at compile time: what the program is compiled for (the constants of [5.a.2](#5a2-what-the-program-is-compiled-for)), or whether a word exists. Outside definitions, the flag is any compile-time expression; inside a definition, compute it between `[` and `]`, or with `[DEFINED]`. The words a skipped part holds are not read: they may be undefined, or another platform's. A skipped part may hold other `[IF]`s, matched with their own `[THEN]`s, and comments, `\` and `( )`, whose words do not count. The names are found in any case (`[if]`). An `[IF]` with no `[THEN]` before the end of the program, and an `[ELSE]` or `[THEN]` with no `[IF]`, are errors.

<a id="lbracket-if-rbracket"></a>
### `[IF]` `( flag -- )`

If flag is true (not zero), go on; if false, skip the source up to the `[ELSE]` or the `[THEN]` that matches.

```forth
CPU-Z80 [IF]
: WHO ." a Z80" ;
[ELSE]
: WHO ." another processor" ;
[THEN]
: MAIN  WHO ;
```
Prints `a Z80`.

Inside a definition:

```forth
: MAIN  [ /CELL 2 = ] [IF] ." 16-bit cells" [ELSE] ." wider cells" [THEN] ;
```
Prints `16-bit cells`.

<a id="lbracket-else-rbracket"></a>
### `[ELSE]` `( -- )`

End the part that `[IF]` compiles when its flag is true, and begin the one it compiles when false: reached after the true part, it skips up to the `[THEN]` that matches.

<a id="lbracket-then-rbracket"></a>
### `[THEN]` `( -- )`

End an `[IF]`, or its `[ELSE]` part.

<a id="lbracket-defined-rbracket"></a>
### `[DEFINED]` `( "name" -- flag )`

True if the next word exists: a word of the program, of pkforth, or of the platform. A machine word ([8.3](08-platforms.md#83-machine-words)) counts only on a platform that has it, so `[DEFINED]` tells a program whether it can use one. It acts at once, even inside a definition, so `[IF]` can follow it there.

```forth
[DEFINED] PSET [IF]
: DOT  10 10 PSET ;
[ELSE]
: DOT  ." no graphics" ;
[THEN]
: MAIN  DOT ;
```
Prints `no graphics` (with `--target z80`; the PC-G850VS draws a dot).

<a id="lbracket-undefined-rbracket"></a>
### `[UNDEFINED]` `( "name" -- flag )`

True if the next word does not exist, as `[DEFINED]` sees it: the usual way to define a word only where the platform or pkforth lacks it.

```forth
[UNDEFINED] SQUARE [IF] : SQUARE  DUP * ; [THEN]
: MAIN  7 SQUARE . ;
```
Prints `49`.

## 5.a.2 What the program is compiled for

pkforth defines these constants before the prelude, from the command line: the processor and the platform of `--target`, the cell size, the byte order, the floats of `--float`. Each is an ordinary constant, so a program can also test them at run time, which costs nothing either: the test is folded away. A flag is true (−1) or false (0); all of them exist on every target, so a misspelt name is an error rather than a silent false: test them with `[IF]`, not `[DEFINED]`.

<a id="cpu-flags"></a>
### `CPU-Z80` `CPU-EZ80` `CPU-68000` `CPU-LH5801` `CPU-6502` `CPU-6809` `CPU-8086` `CPU-80186` `CPU-HD61700` `( -- flag )`

True for the processor that the program is compiled for, false for the others. `CPU-8086` is true for the whole 8086 family, and `CPU-80186` too when the program is compiled for the 80186's level ([4.f](04f-8086.md)). In the evaluator with `--cpu eval24` or `eval32` ([chapter 2](02-command-line.md)), all are false.

```forth
: MAIN  CPU-Z80 . CPU-6502 . ;
```
Prints `-1 0`.

<a id="target-flags"></a>
### `TARGET-G850` … `( -- flag )`

True for the platform of `--target`, false for the others: `TARGET-G850`, `TARGET-Z80`, `TARGET-EZ80`, `TARGET-TI84CE`, `TARGET-M68K`, `TARGET-TI92P`, `TARGET-LH5801`, `TARGET-PC1500`, `TARGET-6502`, `TARGET-C64`, `TARGET-6809`, `TARGET-8086`, `TARGET-DOS`, `TARGET-FX890P`, `TARGET-Z1GR`, `TARGET-HD61700`, `TARGET-FX870P`, `TARGET-VX4`, one for each platform of [chapter 8](08-platforms.md), its `--target` name in capitals.

```forth
: MAIN  TARGET-Z80 . TARGET-G850 . ;
```
Prints `-1 0`.

<a id="slash-cell"></a>
### `/CELL` `( -- n )`

The size of a cell in bytes: 2 on the Z80, the LH5801, the 6502, the 6809, the 8086 and the HD61700, 3 on the eZ80, 4 on the 68000. The same as `1 CELLS`.

```forth
: MAIN  /CELL . ;
```
Prints `2`.

<a id="big-endian"></a>
### `BIG-ENDIAN` `( -- flag )`

True if a cell is stored high byte first in memory (the 68000, the LH5801 and the 6809), false if low byte first (the Z80, the eZ80, the 6502, the 8086, the HD61700). It tells which address `C@` must read for a cell's low byte.

```forth
: MAIN  BIG-ENDIAN . ;
```
Prints `0`.

<a id="slash-float"></a>
### `/FLOAT` `( -- n )`

The size of a float in bytes, with the floats of `--float` ([chapter 6](06-float.md)): two cells with `f32` and `f32-stack`, four with `f64` and `f64-stack`, 8 bytes with `bcd`. The same as `1 FLOATS`.

```forth
: MAIN  /FLOAT . ;
```
Prints `4`.

<a id="float-flags"></a>
### `FLOAT-STACK` `FLOAT-F32` `FLOAT-F64` `FLOAT-BCD` `( -- flag )`

What `--float` chose. One of `FLOAT-F32`, `FLOAT-F64` and `FLOAT-BCD` is true, by the format: `FLOAT-F32` for IEEE single precision (`f32`, the default, and `f32-stack`), `FLOAT-F64` for double precision (`f64`, `f64-stack`), `FLOAT-BCD` for BASIC's decimal numbers (`bcd`, on the PC-G850V(S)). `FLOAT-STACK` is true if floats have a stack of their own (`f32-stack`, `f64-stack` and `bcd`), so that a float word leaves the data stack alone.

```forth
: MAIN  FLOAT-STACK . FLOAT-F32 . FLOAT-F64 . FLOAT-BCD . ;
```
Prints `0 -1 0 0`.

<a id="pkforth"></a>
### `PKFORTH` `( -- n )`

pkforth's version, 100 × major + minor: 9 for 0.9. Other Forths do not define it, so `[DEFINED] PKFORTH` tells a source shared with them which one compiles it.

```forth
[DEFINED] PKFORTH [IF] : WHO ." pkforth" ; [ELSE] : WHO ." another Forth" ; [THEN]
: MAIN  WHO ;
```
Prints `pkforth`.

## 5.a.3 At run time

The constants are ordinary constants, so they also work in compiled code, with `IF`: the compiler folds the test, and only the branch that applies is in the program. `[IF]` is needed where the other branch would not compile: a word that does not exist there, or a definition that must not exist. Otherwise, a plain `IF` reads as the rest of the program does:

```forth
\ the low byte of the cell at addr, whatever the byte order and the cell size
: LOW-BYTE ( addr -- c )  BIG-ENDIAN IF /CELL 1- + THEN C@ ;
VARIABLE V
: MAIN  258 V !  V LOW-BYTE . ;
```
Prints `2`.
