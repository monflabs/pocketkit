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
| `HP`, hold area | Part of the system | `HP` is a `VALUE` in the prelude, with its own 40-byte hold area |
| Dictionary | In memory at run time | Not present on the machine; `'` gives code addresses |
| Program size | The whole Forth system plus the dictionary | Only the code that is used |

Behaviour that is kept on purpose:
- `D>S` raises -11 when the double does not fit in -32768 … 65535.
- Division rounds toward zero.
- EMIT's wrapping and control codes are the same.
- `ERROR n` is printed for an uncaught THROW.
- 7D00h is cleaned on exit.
