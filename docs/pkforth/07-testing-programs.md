# 7. Testing your programs

A program can say in its own source what it should do: what it prints, what it leaves in memory, which dots it draws. These lines are **directives**, Forth comments that the test runners read and check after running the program. They change nothing in the compiled code.

```forth
\ The smallest program.
\ expect text 0 "HELLO"
: MAIN ." HELLO" ;
```

## 7.1 Running the tests

In a project, `pocket test` runs every program of `src/`, or the files named, on rt850, an emulator of the PC-G850VS that runs the real ROM, and checks their directives. It prints `ok` or `FAIL` and the reasons for each file. `-v` shows the final screen, and `-a` the LCD as dots. `pocket`'s projects are for the PC-G850V(S) only.

In this repository, the kit's `tools/g850test.py` ([appendix A](A-pkforth-on-its-own.md#a3-for-the-pc-g850vs-with-the-kits-tools)) reads the same directives, and so does pkforth's own `tests/run_tests.py` ([chapter 12](12-testing-the-compiler.md)), which runs a program on the simulator of another platform: `--target z80` (the default), `ez80`, `ti84ce`, `m68k`, `ti92p`, `lh5801`, `pc1500`, `6502`, `c64`, `8086`, `dos`, `hd61700`, or `fx890p`, `z1gr`, `fx870p` and `vx4` under the machine's own ROM image ([8.m.8](08m-fx890p.md#8m8-testing), [8.o.8](08o-fx870p.md#8o8-testing)). The simulators are built from source ([appendix A](A-pkforth-on-its-own.md#a1-building-pkforth)) and described in [8.4](08-platforms.md#84-simulators).

## 7.2 Directives

A directive is a `\` comment at the start of a line: `\`, a space, a keyword, then its arguments.

| Directive | Checks |
|---|---|
| `\ expect text ROW "TEXT"` | output line ROW (from 0) is TEXT, trailing spaces ignored. On a machine with a screen, ROW is a screen row |
| `\ expect text ROW COL "TEXT"` | the same, from column COL (for a screen row that also holds graphics) |
| `\ expect mem ADDR BYTES` | memory at ADDR (hexadecimal, no `h`) holds BYTES (hexadecimal) after the run: `\ expect mem FB00 0300` (an address of `--target z80`) |
| `\ expect pixel X Y V` | LCD dot (X, Y) is V, 0 or 1 (machines with an LCD: rt850, z1sim) |
| `\ expect out PORT` | I/O port PORT (hexadecimal) was written (machines that count port writes: rt850) |
| `\ expect beeps` | the speaker sounded (rt850) |
| `\ expect halt` | the program ends in HALT instead of returning (`POWER-OFF`) |
| `\ expect size-max N` | the program is at most N bytes (decimal) |
| `\ pkforth OPTIONS` | extra compiler options: `\ pkforth --no-break` |
| `\ error` | the file must NOT compile |
| `\ error MESSAGE` | the same, and the compiler's errors must contain MESSAGE; may be repeated |
| `\ floats` | the program needs floating point: skipped on a back end without it (every back end has it) |
| `\ floats FORMAT...` | the same, and it is written for these float formats (`--float`: `f32`, `f32-stack`, `f64`, `f64-stack`, `bcd`): skipped when compiled with another, for example `\ floats f64 f64-stack` |
| `\ setup COMMAND` | a command for the machine, run before the program is loaded: on rt850, any of its commands (`\ setup brk 1` holds BREAK, `\ setup keys 2C 28` types keys). On `dos`, the console's input; on `fx890p` and `z1gr`, a command of z1sim, given while the program runs (`\ setup key a ret`); on `fx870p` and `vx4`, one of vxsim (`\ setup key a exe`). pkforth's other simulators have none and fail the test |

Without an `expect halt`, the program must also return.

**Programs for several processors.** Output that depends on the cell width, the byte order or the code can be checked on each processor (`run_tests.py`, and the kit's tools):

| Directive | Checks |
|---|---|
| `\ expect cells=24,32 ...` | an expectation only for these cell widths (16, 24, 32). A qualified `expect text` line replaces the plain one of the same row, which is written for 16-bit cells: `32767 1+ .` prints `-32768` with 16-bit cells, `32768` wider |
| `\ expect endian=big ...` | an expectation only for that byte order (`big` or `little`) |
| `\ expect cpu=z80,lh5801 ...` | an expectation only for these processors, for a size that depends on the code: `\ expect cpu=z80 size-max 900` |
| `\ family 8086` | the whole test is only for this family of processors: skipped on the others |
| `\ cells 16` | the whole test is only for these cell widths (several separated by commas): skipped on the others |
| `\ machine only: REASON` | the test checks what only compiled code does (an uncaught `THROW`, memory past the data space): not run in the evaluator (`run_tests.py --cpu`) |

Several qualifiers may be given on one line.

On the PC-G850V(S), with `\ setup brk 1`, the BREAK key is held from the start, so this program checks that BREAK stops a loop ([4.7](04-runtime-model.md#47-break); of the other platforms, `c64`, `fx890p`, `z1gr`, `fx870p` and `vx4` have a BREAK check):

```forth
\ setup brk 1
\ expect text 0 "STOPPED"
: SPIN  BEGIN AGAIN ;
: MAIN  ['] SPIN CATCH  -28 = IF ." STOPPED" THEN ;
```

## 7.3 Without an emulator

`pkforth --run prog.fs` runs the entry word in the compiler's own evaluator and prints its output ([2](02-command-line.md)), for any platform. Compare it with what the machine shows: a difference is a bug in pkforth. Machine words ([8.3](08-platforms.md#83-machine-words)) cannot run there.
