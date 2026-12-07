# PocketPlayground

Tools and documentation for programming the Sharp PC-G850VS pocket computer.

| Folder | What is in it |
|---|---|
| [`Sharp-PC-850VS/`](Sharp-PC-850VS/README.md) | The PC-G850VS ROM developer kit: how to call the routines of the ROM from your own Z80 machine code. A developer guide ([`Sharp-PC-850VS/docs/`](Sharp-PC-850VS/docs/00-introduction.md)), include files for z88dk, 193 tested example programs, and tools: `rt850`, a command-line emulator that runs the real ROM, a test runner, and build and transfer scripts. |
| [`pkforth/`](pkforth/README.md) | pkforth (Pocket Forth): a Forth850-compatible compiler that turns a Forth program into native Z80 code, for the PC-G850V(S) (`--target g850`) or a plain Z80 (`--target z80`). Its guide is in [`pkforth/docs/`](pkforth/docs/00-introduction.md). It stands alone: it tests itself on its own Z80 emulator and needs nothing from `Sharp-PC-850VS/`. |

The dependency goes one way: [`Sharp-PC-850VS/forth/`](Sharp-PC-850VS/forth/README.md) uses pkforth, and tests its PC-G850VS target on the kit's emulator against the real Forth850.

Start with [`Sharp-PC-850VS/docs/01-getting-started.md`](Sharp-PC-850VS/docs/01-getting-started.md), which builds a first program and runs it on a real machine and on the emulators. The commands of the kit run from `Sharp-PC-850VS/`; those of pkforth run from this folder.
