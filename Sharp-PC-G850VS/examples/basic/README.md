# BASIC examples

Programs for the PC-G850V(S)'s own BASIC, tested on the real ROM with `pocket test` (rt850): the ROM
tokenises the lines, as TEXT > Basic does on the machine, then BASIC runs them after `RUN`.

| File | What it does | Tested by |
|---|---|---|
| `primes.bas` | the primes below 100, by trial division | the screen |
| `total.bas` | adds the numbers typed at `INPUT` until 0 | `@type` answers, the screen |
| `lines.bas` | a box, its diagonals and a circle (`LINE`, `CIRCLE`), then loops | pixels, after `@max` T-states |

A `.bas` file is the program as text, one numbered line per line. Lines that start with `'` are
pocket's (comments and test lines) and never reach the machine:

- `' @expect text ROW [COL] "TEXT"`, `' @expect pixel X Y 0|1`, `' @expect beeps`, `' @expect mem ADDR BYTES`:
  what must be true once the program has ended or waits for a key;
- `' @type TEXT`: typed when the program waits for input, then RETURN; `' @keys CODES`: key codes
  (`pocket keys`);
- `' @max N`: the program may still be running after N T-states (hex), and is checked then;
- `' @setup CMD`: an rt850 command before the run.

`pocket deploy FILE` sends one to the machine over the serial cable (TEXT > Sio > Load, then
TEXT > Basic > Basic<-text), `pocket receive FILE` gets one back (Text<-basic, then Sio > Save), and
`pocket run FILE` opens it in g800 (see the pocket CLI's documentation).
