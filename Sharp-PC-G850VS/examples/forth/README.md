# Forth example applications

Fourteen small applications for the PC-G850V(S), written in Forth and compiled with [pkforth](../../../pkforth/README.md). Each is a complete program that does a useful job, and each shows a different part of what pkforth can do:
- plain Forth;
- Forth's binary floating point;
- BASIC's decimal numbers and scientific functions;
- the graphics, sound, keyboard and file words of the machine.

The comment at the top of each file says what the program does, how to use it, and what it shows.

| Program | What it does | What it shows |
|---|---|---|
| [`dates.fs`](dates.fs) | Day of the week, day of the year and ISO week of a date; days between two dates; the date of Easter | Integer and double-cell arithmetic (`M*`, `D+`, `UM/MOD`), `>NUMBER`, pictured output, `CASE` |
| [`monitor.fs`](monitor.fs) | A memory monitor: dump, change, search and checksum memory, in hexadecimal | A command line cut into words, `BASE`, `C@` `C!`, `COMPARE` |
| [`stats.fs`](stats.fs) | Two-variable statistics: means, least-squares line, correlation; then predictions (to calibrate a sensor, for example) | Floating point (`F+` `F*` `F/`, `>FLOAT`, `F.`), a square root by Newton's method |
| [`resistor.fs`](resistor.fs) | Standard E24 resistors: the nearest value, the best pair in series and in parallel, the best divider for two voltages | A table of floats, a binary search, a search over pairs |
| [`loan.fs`](loan.fs) | The monthly payment of a loan and its amortization table, exact to the cent | BASIC's decimal numbers as the floats (`--float bcd`: `F+` `F*` `F**` `FLOOR`), `VAL`, BASIC's variables as registers |
| [`fuel.fs`](fuel.fs) | A car's fuel logbook in a file: consumption, cost per 100 km, mean price | The file words (`OPEN-FILE` `READ-LINE` `WRITE-LINE`…), `CATCH`/`THROW`, decimal sums of money |
| [`sun.fs`](sun.fs) | Sunrise, sunset and day length at a place and date, and a graph of the day length over the year | BASIC's trigonometry in degrees (`--float bcd`: `FSIN` `FCOS` `FACOS`), `LINE` and `GPATTERN` |
| [`pie.fs`](pie.fs) | A pie chart of a budget, with its legend | `CIRCLE`, `LINE`, `BOX`, `PAINT` and its patterns, BASIC's arrays (`DIM`, `B!` with an index) |
| [`mandel.fs`](mandel.fs) | A Mandelbrot set explorer: move and zoom with the keys | Fixed-point arithmetic with `M*` and shifts, `PSET`, `BOXF`, `VALUE`/`TO`, a key loop |
| [`life.fs`](life.fs) | Conway's Game of Life on the whole screen: Gosper's glider gun, or a random soup | The screen as data (`DRAW`), 8 cells computed at once with `AND` `OR` `XOR` |
| [`sieve.fs`](sieve.fs) | The primes below 1000, by the sieve of Eratosthenes: [`../basic/sieve.bas`](../basic/sieve.bas) line for line, with the same screens, to compare the two (0.19 s here, 30.6 s in BASIC) | A byte table (`CREATE ALLOT`, `C@` `C!`, `FILL`), nested `DO` loops with `?DO`, `+LOOP` and `J`, `AT-XY` |
| [`sieve-f.fs`](sieve-f.fs) | The same sieve with every number a float (1.1 s) | Floats on the data stack (`2VARIABLE`, `F+` `F*` `F<` `F0=`, `F>S`), a table of floats, `BEGIN` `WHILE` `REPEAT` |
| [`sieve-b.fs`](sieve-b.fs) | The same sieve with BASIC's numbers, variables and array: `sieve.bas` compiled (17.3 s) | BASIC's numbers (`--float bcd`: `F+` `F*` `F/` `FLOOR` `FSQRT` `F<=`), its variables and arrays (`BCLEAR` `DIM` `B@` `B!`) |
| [`morse.fs`](morse.fs) | Sends text in Morse code with the buzzer, and trains you to read it | `SOUND`, timing loops, a table built at compile time, bits |

## Build and run one

**With the `pocket` command**, in a project: `pocket examples add loan` copies the program into `examples/`, then `pocket test loan` runs its test, `pocket run loan` opens it in g800 and `pocket build loan` makes the files for the machine ([the pocket command](../../../docs/cli/README.md)).

**In this repository**, from the `Sharp-PC-G850VS/` folder, like the kit's other commands:

```sh
python3 tools/g850build.py examples/forth/loan.fs     # build/loan.bin, .hex and .txt
```

`g850build.py` compiles a `.fs` file with pkforth (`--target g850`), building pkforth first if needed, then assembles it. It prints the smallest USER area for the program and its stacks (`USER11FF` for loan); `USER3FFF`, below, fits every example. pkforth's options go after the file name, for example `python3 tools/g850build.py examples/forth/fuel.fs --size`.

To run it on the machine:
1. In the monitor (`MON`), reserve the user area with **`USER3FFF`**. That is enough for any of these programs and their stacks: the largest is under 9 KB, and pkforth's stacks take about 512 bytes more at the end of the area. The memory above `3FFF` stays free for BASIC and the RAM disk: `fuel.fs` needs it for its file, and `pie.fs` for `CIRCLE`, `PAINT` and its array `A()`.
2. Load the `.hex` file, or type in the `.txt` listing.
3. Start the program with `G100`, or with `CALL &H100` from BASIC.

**On the g800 emulator, in one step:** `python3 tools/play.py loan` compiles the program and starts g800 with it already in memory, `USER3FFF` done. Answer N if it asks `MEMORY CLEAR O.K.?` (Y erases the program), then type `MON` and `G100`. Without a name, it lists the examples and asks which one. g800 must be installed first ([The kit's tools](../../../docs/g850/tools.md#g800-the-emulator-with-a-window)), which also [explains `play.py`](../../../docs/g850/tools.md#running-any-example-in-g800-playpy).

The program returns to the monitor (or BASIC) when it ends. [Chapter 1](../../../docs/g850/01-running-programs.md) of the guide has the details of loading a program on the machine.

## Tests

Each file ends its header with the test it passes. The `\ setup keys` lines give the keys typed, as rt850 key codes, and the `\ expect` lines give the screen rows, LCD dots and sound that must result.

`python3 forth/examples.py` compiles every program with `--target g850` and runs it on the real ROM in the `rt850` emulator, in a machine prepared with `MON USER3FFF`. Add a name to run one program, and `-v` to see its final screen:

```sh
python3 forth/examples.py loan -v
```

The expected results were checked against other computations: the loan against Python's exact decimal arithmetic, the statistics and the resistor pairs against a search in Python, and the Game of Life against a Python simulation of all 6912 cells.

Time on the machine (8 MHz) for the test's run, as measured on rt850:

| Program | Bytes | Test run | Note |
|---|---|---|---|
| `dates.fs` | 4,085 | 1.6 s | |
| `monitor.fs` | 3,790 | 3.6 s | |
| `stats.fs` | 5,408 | 2.5 s | |
| `resistor.fs` | 7,403 | 1.5 s | |
| `loan.fs` | 3,692 | 4.8 s | 240 months |
| `fuel.fs` | 5,910 | 3.5 s | |
| `sun.fs` | 4,633 | 13 s | the graph: 73 days, 4 trigonometric functions each |
| `pie.fs` | 4,903 | 9.5 s | |
| `mandel.fs` | 2,534 | 20 s | two views of 10 s each |
| `life.fs` | 6,376 | 19 s | 60 generations: about 0.3 s each |
| `morse.fs` | 3,074 | 3.2 s | most of it is the sound |

The times include the keys typed, which the emulator presses at once.

## The sieve four times

`sieve.fs`, `sieve-f.fs`, `sieve-b.fs` and [`../basic/sieve.bas`](../basic/sieve.bas) are the same program, to compare on the machine what the language and the kind of number cost. The sieve alone (no screen output) takes 0.069 s with integers, 1.0 s with floats, 17.2 s with BASIC's numbers compiled, and 30.4 s in BASIC: the measurements, and where the time goes, are in [the pkforth guide, 10.3.5](../../../docs/pkforth/platforms/g850-performance.md#1035-the-sieve-integers-floats-basics-numbers-and-basic).
