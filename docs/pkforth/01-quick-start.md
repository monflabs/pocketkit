# 1. Quick start

The `pocket` command is the way to use pkforth. It needs only Node.js 18 or later: pkforth, the assembler and the emulators come prebuilt for macOS, Linux and Windows, so there is nothing to compile or install by hand. (To build pkforth from source, or to call it from another toolchain, see [appendix A](A-pkforth-on-its-own.md).)

`pocket`'s projects are for the PC-G850V(S), and this chapter is about that platform. For another platform, `pocket pkforth -- --target NAME prog.fs -o FILE` compiles a program with the same pkforth ([chapter 2](02-command-line.md)); [chapter 8](08-platforms.md) has the `--target` names and how each platform loads, runs and tests a program.

To try pkforth without installing anything, use the [playground](https://monflabs.github.io/pocketkit/playground/), in the browser: it is for the seven plain processors, with 25 programs to start from.

## 1.1 A project

```sh
npx @pocketkit/cli new squares        # a project for the PC-G850VS, in Forth
cd squares
npx @pocketkit/cli setup              # once per computer: the ROM image and the emulator
```

`npm install -g @pocketkit/cli` installs the command instead, so that `pocket build` works anywhere; the rest of this chapter writes `pocket`. The project's files are described in [the pocket command](../cli/README.md).

## 1.2 A program

Save this as `src/squares.fs`. Code outside the colon definitions runs while compiling; the program on the machine starts at `MAIN`. The two `\ expect` lines say what it should show ([chapter 7](07-testing-programs.md)):

```forth
\ squares.fs
\ expect text 0 "1 4 9 16 25 36 49 64 81"
\ expect text 1 "SUM 285"
VARIABLE TOTAL
: SQUARE ( n -- n*n ) DUP * ;
: MAIN  0 TOTAL !
        10 1 DO  I SQUARE DUP .  TOTAL +!  LOOP
        CR ." SUM " TOTAL @ . ;
```

## 1.3 Compile, test, run

```sh
pocket build src/squares.fs
```

`pocket build` compiles the file with pkforth, assembles it, and prints the size and the `USER` command the program needs:

```text
squares: 847 bytes, 0100h-044Eh
wrote build/squares.bin, build/squares.hex, build/squares.txt, build/squares.asm
on the machine: MON, then USER05FF (or larger), then load, then G100
(this includes 386 bytes for pkforth's stacks; a program that uses files, CIRCLE or PAINT also needs BASIC's free memory above the USER area)
```

The assembly pkforth wrote is `build/squares.asm` ([3.4](03-how-a-program-is-compiled.md#34-reading-the-output)): each line of Forth appears as a comment above its code.

- `pocket test src/squares.fs` runs the program on rt850, an emulator that runs the PC-G850VS's real ROM, and checks the `\ expect` lines: `ok`, or what differs. `-v` shows the screen.
- `pocket run src/squares.fs` opens it in g800, an emulator with a window and a keyboard; type `MON`, then `G100`.
- `pocket pkforth -- --run src/squares.fs` runs `MAIN` in pkforth's own evaluator, with no emulator, and prints `1 4 9 16 25 36 49 64 81` and `SUM 285`.

pkforth's options ([chapter 2](02-command-line.md)) go in the project's `pocket.json`, for example `"pkforth": ["--dstack", "512"]`.

## 1.4 On the machine

In the monitor (`MON`), reserve the user area with the `USER` command that `pocket build` printed, load the program (`pocket deploy src/squares.fs --port PORT` over a serial cable, after `R` on the machine), and start it with `G100`. [8.a](08a-g850.md) has the details: the stacks in the user area, loading without a cable, starting from BASIC, and how the program ends.

For complete programs, see the [example applications](https://github.com/monflabs/pocketkit/blob/main/Sharp-PC-G850VS/examples/forth/README.md) of the kit: each does a real job and shows a part of pkforth.

[My first Sharp PC-G850VS project](../cli/first-project.md) goes through every step in more detail, with a larger program.
