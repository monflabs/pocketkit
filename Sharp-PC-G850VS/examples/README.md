# Examples

To run one in the g800 emulator, from the `Sharp-PC-G850VS/` folder: `python3 tools/play.py NAME` (or without NAME, to choose from a list). In g800, press N if it asks `MEMORY CLEAR O.K.?` (Y erases the program), then type `MON` and `G100`. [Getting started, section 1.7](../docs/01-getting-started.md#17-run-any-example-in-g800-with-playpy) explains it.

| Folder | What is in it |
|---|---|
| [`asm/`](asm/README.md) | 193 small Z80 programs, one or more for each topic of the [developer guide](../docs/00-introduction.md): each calls a few routines of the ROM and is tested on the emulator by `tools/runex.py`. |
| [`forth/`](forth/README.md) | 11 applications written in Forth and compiled with [pkforth](../../pkforth/README.md): a date calculator, a memory monitor, statistics, resistor choice, a loan table, a fuel logbook, sunrise and sunset, a pie chart, a Mandelbrot explorer, the Game of Life and a Morse trainer. Each is tested on the emulator by `forth/examples.py`. |
