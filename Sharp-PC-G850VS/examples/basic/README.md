# BASIC examples

17 programs for the PC-G850V(S)'s own BASIC, tested on the real ROM with `pocket test` (rt850): the ROM
tokenises the lines, as TEXT > Basic does on the machine, then BASIC runs them after `RUN`.

| File | What it does | Shows | Tested by |
|---|---|---|---|
| `primes.bas` | the primes below 100, by trial division | `FOR`, `STR$` | the screen |
| `sieve.bas` | the 168 primes below 1000, by the sieve of Eratosthenes (about 30 s on the machine; [`../forth/sieve.fs`](../forth/sieve.fs), `sieve-f.fs` and `sieve-b.fs` are the same program in Forth with integers, floats and BASIC's numbers, to compare) | a two-dimensional array (an index stops at 255) | the screen |
| `factorial.bas` | N! with all its digits, up to 100! (158 digits) | long arithmetic in an array | `@type 30`, the screen |
| `base.bas` | a number in hexadecimal and in binary | `HEX$`, `DIM B$(0)*40` (a plain string holds 16 characters) | `@type`, the screen |
| `quadratic.bas` | the roots of AX²+BX+C: real, double or complex | `INPUT`, `SQR` | three equations typed, the screen |
| `total.bas` | adds the numbers typed until 0 | `INPUT` | `@type`, the screen |
| `sine.bas` | SIN and COS from 0 to 360 degrees | `DEGREE`, `PSET`, `INKEY$` | pixels |
| `lines.bas` | a box, its diagonals and a circle | `LINE ...,B`, `CIRCLE` | pixels |
| `hanoi.bas` | the towers of Hanoi, 4 disks moved on the screen (about 100 s) | `LINE ...,BF`, `LOCATE`, a stack instead of recursion | pixels, the screen |
| `bounce.bas` | a ball bouncing in a box | `PSET`, `PRESET`, `BEEP`, `INKEY$` | pixels, beeps |
| `melody.bas` | the start of Beethoven's Ode to Joy | `BEEP` with a tone and a duration, `READ`/`DATA` | beeps, the screen |
| `calendar.bas` | a month's calendar | `PRINT USING`, `MOD` | `@type 2026, 12`, the screen |
| `spiral.bas` | an Archimedean spiral | `RADIAN`, `PSET` | pixels |
| `giveup.bas` | GIVEUP!: steer a growing line and never cross it | `POINT`, `INKEY$`, `RND` | the game ending, pixels |
| `puzzle15.bas` | the 15 puzzle, with drawn tiles | `GPRINT`, `GCURSOR`, `ON GOSUB` | the board after its shuffle |
| `klotski.bas` | Klotski, the sliding-block puzzle | `GPRINT`, `LINE ...,BF` | the board |
| `alcatraz.bas` | Escape from Alcatraz: catch a prisoner who learns from his escapes | string arrays as memory, `GPRINT`, labels (`*C`) | the board |

The games and graphics run until a key is pressed; their tests look at the screen after `@max` T-states. `RND` gives the same numbers at each run unless the program calls `RANDOMIZE`, and so do the tests: rt850 runs the same way each time.

## Programs by other authors

Six programs are by other authors, published under open licences, and kept as they published them except where their header says so. Their licences are in [`LICENSES/`](LICENSES/), and each file names its author, its source and its licence at the top.

| File | Author | Licence | Source |
|---|---|---|---|
| `calendar.bas`, `giveup.bas`, `puzzle15.bas`, `klotski.bas` | BALLOON \| FU-SEN | MIT ([LICENSES/fu-sen.txt](LICENSES/fu-sen.txt)) | GitHub gists, <https://gist.github.com/fu-sen> (see also <https://poke-com.jimdofree.com/>) |
| `spiral.bas` (`ARCHI.BAS`) | Mike Hogsett | MIT ([LICENSES/mcgrude.txt](LICENSES/mcgrude.txt)) | <https://github.com/McGrude/sharp-pc-g850v-programs> |
| `alcatraz.bas` | Robert A. van Engelen | BSD 3-Clause ([LICENSES/van-engelen.txt](LICENSES/van-engelen.txt)) | <https://github.com/Robert-van-Engelen/PocketAI> |

The changes: in `calendar.bas`, the prompts YEAR and MONTH, which were in half-width katakana (a pocket source holds ASCII only); in `spiral.bas`, line 40, `PI = 3.141593`, a syntax error since `PI` is BASIC's own, became `RADIAN`, the angle mode its `SIN` and `COS` need. Each program got a header of `'` lines (its description, credits and tests), which pocket keeps for itself: they never reach the machine.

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
