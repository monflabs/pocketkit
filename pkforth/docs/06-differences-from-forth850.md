# 6. Differences from Forth850

| Area | Forth850 | pkforth |
|---|---|---|
| Interpreter | Interactive, with words compiled at run time | Ahead of time. Top-level code runs on the PC; see [3.2](03-how-a-program-is-compiled.md#32-compile-time-only-words) for the words that are compile-time only |
| Return stack | Return addresses and `>R` share one stack | `>R` must balance within a word; return addresses use IX, static cells or `rt_rp` ([4.3](04-runtime-model.md#43-how-calls-are-compiled)) |
| BREAK | Checked by the inner interpreter | Checked on backward branches; `--no-break` turns it off |
| `FM/MOD` | Corrects the result whenever the quotient is negative, so an exact division (`-1 S>D 1 FM/MOD` gives -2 1) and a quotient that rounds to 0 (`-1 S>D 2 FM/MOD` gives 0 -1) are wrong | Follows the standard (floored division: -1 0 and -1 1) |
| `M+` | Adds n as an unsigned number: wrong for negative n | Sign-extends n, as the standard says |
| `DU<` | When the high cells compare greater, goes on to compare the low cells: `0 1 1. DU<` is true | Follows the standard |
| `R@` inside `DO … LOOP` | Returns loop data: the index and limit are on the return stack | Returns the value pushed with `>R` before the loop. The standard leaves this undefined; don't rely on either |
| `0<>`, `0>`, `D2*`, `D2/`, `ALIGN`, `ALIGNED` | Not present | Present |
| Graphics, sound, files, serial port, printer, `WAITSEC`, `BATTERY?`, `POWER-OFF`, `PIN!` `PIN@` | Not present | Machine words of the PC-G850VS ([chapter 5.1](05.1-g850-words.md)): BASIC's graphics engine with BASIC's names, the Forth 2012 File-Access words on the RAM disk |
| BASIC's numbers, variables and strings (`B+` `BSQR` `B.` `B@ AB` `DIM` `MID$` `S+`…) | Not present | BASIC's 10-digit decimal numbers, computed by the ROM, on a B-stack, BASIC's variables and arrays, and its string functions on Forth strings ([5.1.10](05.1-g850-words.md#5110-basics-numbers), [5.1.11](05.1-g850-words.md#5111-basics-strings)) |
| `GETKEY`, `KEY` | GETCHR shows the ROM's blinking cursor at BASIC's print position, which can be far from Forth's cursor | GETCHR runs with the ROM's cursor blink off (7965h bit 2); `KEY` shows Forth's cursor with `REVERSE`, as in Forth850 |
| `TIB` | Holds the line typed at the prompt | Free for the program, but `CIRCLE` and `PAINT` use its first 112 bytes |
| `HP`, hold area | Part of the system | `HP` is a `VALUE` in the prelude, with its own 40-byte hold area |
| `F.` | Writes the digits at `HERE` | Writes them in a 32-byte buffer of its own, so it uses `PRECISION` between 1 and 32 |
| Dictionary | In memory at run time | Not present on the machine; `'` gives code addresses |
| Program size | The whole Forth system plus the dictionary | Only the code that is used |

Behaviour that is kept on purpose:
- `D>S` raises -11 when the double does not fit in -32768 … 65535.
- Floating point is computed by Forth850's own library (`mathr.asm`), so the results are the same to the bit. This includes `>FLOAT` and `REPRESENT`, the rounding of `FROUND` (halves go up), the floats on the data stack, and a literal read as a double before a float (`1.5` is a double).
- Division rounds toward zero.
- EMIT's wrapping and control codes are the same.
- The keyboard and screen words `KEY` `GETKEY` `INKEY` `KEY?` `KEY-CLEAR` `BEEP` `DRAW` `VIEW` `REVERSE`, and the line editor `EDIT` and `ACCEPT`, ported from Forth850: the same programs with the same keys give the same screen (`Sharp-PC-G850VS/forth/machinecheck.py`).
- `ERROR n` is printed for an uncaught THROW.
- 7D00h is cleaned on exit.
