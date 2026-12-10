# Examples

To run one in the g800 emulator, from the `Sharp-PC-G850VS/` folder: `python3 tools/play.py NAME` (or without NAME, to choose from a list). In g800, press N if it asks `MEMORY CLEAR O.K.?` (Y erases the program), then type `MON` and `G100`. [The kit's tools](../../docs/g850/tools.md#running-any-example-in-g800-playpy) explains it.

| Folder | What is in it |
|---|---|
| [`asm/`](asm/README.md) | 214 small Z80 programs, one or more for each topic of the [developer guide](../../docs/g850/00-introduction.md): each calls a few routines of the ROM and is tested on the emulator by `tools/runex.py`. |
| [`forth/`](forth/README.md) | 14 applications written in Forth and compiled with [pkforth](../../pkforth/README.md): a date calculator, a memory monitor, statistics, resistor choice, a loan table, a fuel logbook, sunrise and sunset, a pie chart, a Mandelbrot explorer, the Game of Life and a Morse trainer. Each is tested on the emulator by `forth/examples.py`. |
| [`basic/`](basic/README.md) | 17 programs in the machine's own BASIC, with their test lines: maths (primes, a sieve, exact factorials, number bases, equations), graphics and sound (curves, a spiral, the towers of Hanoi, a bouncing ball, a melody), a calendar and games (15 puzzle, Klotski, GIVEUP!, Escape from Alcatraz); 6 of them by other authors, under their open licences. Each is tested on the emulator by `pocket test`, the [pocket command](../../docs/cli/README.md#basic-programs), which also sends BASIC programs to the machine and gets them back. |
