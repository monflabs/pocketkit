# 7. Differences from Forth850

The rows marked *tested* were run both ways: in the real Forth850 on the rt850 emulator (`python3 Sharp-PC-G850VS/forth/f850.py FILE -v`), and in pkforth on z80sim or rt850. The others are read from the code of both.

| Area | Forth850 | pkforth |
|---|---|---|
| Interpreter | Interactive, with words compiled at run time | Ahead of time. Top-level code runs on the PC; see [3.2](03-how-a-program-is-compiled.md#32-compile-time-only-words) for the words that are compile-time only |
| Return stack | Return addresses and `>R` share one stack | `>R` must balance within a word; return addresses stay on the data stack, or go in IX, a static cell or `rt_rp` ([4.3](04-runtime-model.md#43-how-calls-are-compiled)) |
| BREAK | Stops any code: a chain of 10,000 calls with no loop in it is stopped part way (*tested*) | Checked only on backward branches, so the same chain runs to its end (*tested*); `--no-break` turns the checks off ([4.7](04-runtime-model.md#47-break)) |
| `FM/MOD` | Corrects the result whenever the quotient is negative, so an exact division (`-1 S>D 1 FM/MOD` gives -2 1) and a quotient that rounds to 0 (`-1 S>D 2 FM/MOD` gives 0 -1) are wrong (*tested*) | Follows the standard (floored division: -1 0 and -1 1) (*tested*) |
| `M+` | Adds n as an unsigned number: wrong for negative n (`1. -1 M+ D.` prints 65536) (*tested*) | Sign-extends n, as the standard says (prints 0) (*tested*) |
| `DU<` | When the high cells compare greater, goes on to compare the low cells: `0 1 1. DU<` is true (*tested*) | Follows the standard: false (*tested*) |
| `R@` inside `DO … LOOP` | Returns loop data: the index and limit are on the return stack (`7 >R 5 0 DO R@ . LEAVE LOOP R> DROP` prints 32763) (*tested*) | Returns the value pushed with `>R` before the loop (prints 7) (*tested*). The standard leaves this undefined; don't rely on either |
| `0<>`, `0>`, `D2*`, `D2/`, `ALIGN`, `ALIGNED` | Not present: `<ERR-13>`, an undefined word (*tested*) | Present (*tested*) |
| Graphics, sound, files, serial port, printer, `WAITSEC`, `BATTERY?`, `POWER-OFF`, `PIN!` `PIN@` | Not present | Machine words of the PC-G850VS ([chapter 10.2](platforms/g850-words.md)): BASIC's graphics engine with BASIC's names, the Forth 2012 File-Access words on the RAM disk |
| BASIC's numbers, variables and strings (`FSQRT` `STR$` `B@ AB` `DIM` `MID$` `S+`…) | Not present | With `--float bcd`, the floats are BASIC's 10-digit decimal numbers, computed by the ROM, on a float stack; BASIC's variables and arrays, and its string functions on Forth strings ([10.2.10](platforms/g850-words.md#10210-basics-numbers), [10.2.11](platforms/g850-words.md#10211-basics-strings)) |
| `GETKEY`, `KEY` | GETCHR shows the ROM's blinking cursor at BASIC's print position, which can be far from Forth's cursor | GETCHR runs with the ROM's cursor blink off (7965h bit 2); `KEY` shows Forth's cursor with `REVERSE`, as in Forth850 |
| `TIB` | Holds the line typed at the prompt | Free for the program, but `CIRCLE` and `PAINT` use its first 112 bytes |
| `HP`, hold area | Part of the system | `HP` is a `VALUE` in the prelude, with its own 40-byte hold area |
| Floating point | IEEE 754 single precision without infinities, NaNs, -0 or subnormal numbers: an overflow raises -43, a division by zero -42, and a result below 1.2E-38 is 0. `FROUND` rounds halves up. Its library (`mathr.asm`, run on z80sim) gives `F+` and `F-` 1 unit of the last place off in about 1 case in 5 on ordinary operands, and fails near the ends of the range (`-2.237E-14 -9.0E24 F/` gives 2.878077E38) | Complete IEEE 754 single precision ([5.12](05-words.md#512-floating-point)): every result rounded to the nearest, with infinities, NaN, -0 and subnormal numbers, and no exception but -11 from `F>D` and `F>S`. `FROUND` rounds halves to even. `REPRESENT`, `F.` and `>FLOAT` are exact, with at most 9 significant digits (Forth850's `REPRESENT` gives up to 12) |
| `F.` | Writes the digits at `HERE` | Writes them in a 32-byte buffer of its own, so it uses `PRECISION` between 1 and 32 |
| Uncaught exception | The prompt shows `<ERR-n>`, or `<BRK>` for -28; nothing for -1, -2 and -56 (*tested* with Forth850's `ERROR`) | Prints `ERROR n` and a new line, and leaves the program; nothing for -1, -2 and -56 ([4.5](04-runtime-model.md#45-execution-tokens-defer-catch)) |
| Dictionary | In memory at run time | Not present on the machine; `'` gives code addresses |
| Program size | The whole Forth system plus the dictionary | Only the code that is used |

Behaviour that is kept on purpose:
- `D>S` raises -11 when the double does not fit in -32768 … 65535 (*tested*: `70000. D>S`).
- By default (`--float f32`), the floats are IEEE 754 single precision, on the data stack, and a literal is read as a double before a float (`1.5` is a double). `--float f32-stack` puts them on a float stack of their own, `--float f64` and `f64-stack` make them IEEE 754 double precision, and `--float bcd` makes them BASIC's numbers ([5.12](05-words.md#512-floating-point)).
- Division rounds toward zero: `-7 2 /` is -3 in both (*tested*).
- EMIT's wrapping and control codes are the same.
- The keyboard and screen words `KEY` `GETKEY` `INKEY` `KEY?` `KEY-CLEAR` `BEEP` `DRAW` `VIEW` `REVERSE`, and the line editor `EDIT` and `ACCEPT`, ported from Forth850: the same programs with the same keys give the same screen (`Sharp-PC-G850VS/forth/machinecheck.py`).
- 7D00h–7DFFh is filled with 0Dh on exit (read from pkforth's code, which follows Forth850's).
