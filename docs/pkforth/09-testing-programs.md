# 9. Testing your programs

A program can say in its own source what it should do: what it prints, what it leaves in memory, which dots it draws. These lines are **directives**, Forth comments that the test runners read and check after running the program. They change nothing in the compiled code.

```forth
\ The smallest program.
\ expect text 0 "HELLO"
: MAIN ." HELLO" ;
```

## 9.1 Running the tests

In a project, `pocket test` runs every program of `src/`, or the files named, on rt850, an emulator of the PC-G850VS that runs the real ROM, and checks their directives. It prints `ok` or `FAIL` and the reasons for each file. `-v` shows the final screen, and `-a` the LCD as dots.

In this repository, the kit's `tools/g850test.py` ([appendix A](A-pkforth-on-its-own.md#a3-for-the-pc-g850vs-with-the-kits-tools)) and pkforth's own `tests/run_tests.py`, on z80sim ([chapter 14](14-testing-the-compiler.md)), read the same directives.

## 9.2 Directives

A directive is a `\` comment at the start of a line: `\`, a space, a keyword, then its arguments.

| Directive | Checks |
|---|---|
| `\ expect text ROW "TEXT"` | output line ROW (from 0) is TEXT, trailing spaces ignored. On a machine with a screen, ROW is a screen row |
| `\ expect text ROW COL "TEXT"` | the same, from column COL (for a screen row that also holds graphics) |
| `\ expect mem ADDR BYTES` | memory at ADDR (hexadecimal, no `h`) holds BYTES (hexadecimal) after the run: `\ expect mem FB00 0300` |
| `\ expect pixel X Y V` | LCD dot (X, Y) is V, 0 or 1 (machines with an LCD: rt850) |
| `\ expect out PORT` | I/O port PORT (hexadecimal) was written (machines that count port writes: rt850) |
| `\ expect beeps` | the speaker sounded (rt850) |
| `\ expect halt` | the program ends in HALT instead of returning (`POWER-OFF`) |
| `\ expect size-max N` | the program is at most N bytes (decimal) |
| `\ pkforth OPTIONS` | extra compiler options: `\ pkforth --no-break` |
| `\ error` | the file must NOT compile |
| `\ error MESSAGE` | the same, and the compiler's errors must contain MESSAGE; may be repeated |
| `\ floats` | the program needs floating point: skipped on a back end without it (every back end has it now) |
| `\ floats FORMAT...` | the same, and it is written for these float formats (`--float`: `f32`, `f32-stack`, `f64`, `f64-stack`, `bcd`): skipped when compiled with another, for example `\ floats f64 f64-stack` |
| `\ setup COMMAND` | a command for the machine, run before the program is loaded: on rt850, any of its commands (`\ setup brk 1` holds BREAK, `\ setup keys 2C 28` types keys); z80sim has none and fails the test |

Without an `expect halt`, the program must also return.

With `\ setup brk 1`, the BREAK key is held from the start, so this program checks that BREAK stops a loop ([4.7](04-runtime-model.md#47-break)):

```forth
\ setup brk 1
\ expect text 0 "STOPPED"
: SPIN  BEGIN AGAIN ;
: MAIN  ['] SPIN CATCH  -28 = IF ." STOPPED" THEN ;
```

## 9.3 Without an emulator

`pkforth --run prog.fs` runs the entry word in the compiler's own evaluator and prints its output ([2](02-command-line.md)). Compare it with what the machine shows: a difference is a bug in pkforth. Machine words (the cursor, keyboard, screen and graphics words of the PC-G850VS) cannot run there.
