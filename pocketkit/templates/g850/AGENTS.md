# Instructions for AI agents: a PC-G850V(S) project

This project makes programs for the Sharp PC-G850V / PC-G850VS pocket computer (Z80 at 8 MHz, 32 KB RAM, a 144 × 48 LCD), in Z80 assembly, in Forth compiled by pkforth, or in the machine's own BASIC. The `pocket` command (the pocketkit package) builds, tests, emulates and deploys them. Before writing code, read the skill that matches the task and follow it:

| Task | Skill |
|---|---|
| Z80 assembly: machine code that calls the ROM's routines | [`.claude/skills/g850-assembly/SKILL.md`](.claude/skills/g850-assembly/SKILL.md) |
| Forth, compiled with pkforth | [`.claude/skills/g850-pkforth/SKILL.md`](.claude/skills/g850-pkforth/SKILL.md) |

For BASIC (`.bas`, numbered lines; lines starting with `'` are comments and test lines such as `' @type 12` and `' @expect text 3 20 "144."`), read the BASIC section of `.pocket/docs/cli/README.md` and the examples in `pocket examples list --basic`.

## Rules

- **Where to run.** Run `pocket` commands anywhere inside the project (the folder with `pocket.json`).
- **Test before reporting.** A program is tested when `pocket test FILE` prints `ok`. It runs the program on rt850, an emulator that runs the real ROM image. Write the test into the source as expect lines that check what the program is for.
- **Untested is untested.** Report as untested anything rt850 cannot show: g800's window (`pocket run`), real hardware (`pocket deploy`, `pocket receive`), the serial cable, the printer.
- **Never guess.** Don't guess ROM addresses, key codes or word names:
  - addresses: `pocket ref NAME`, `inc/g850.inc`, and the guide in `.pocket/docs/g850/` (the macros of `inc/g850mac.inc`: `.pocket/docs/g850/macros.md`);
  - key codes: `pocket keys "TEXT"`;
  - pkforth's words: `.pocket/docs/pkforth/05-words.md`, and the machine's own in `.pocket/docs/pkforth/platforms/g850-words.md`.
- **The ROM image.** `pocket setup` asks the user whether they own a PC-G850V or PC-G850VS before it downloads the ROM image: that answer is the user's. Ask them; never answer the question or pass `--own-machine` for them.
- **Missing `.pocket/`?** It is git-ignored: `pocket refresh` restores the guide and the docs. `pocket doctor` checks the tools, the ROM image and the snapshots.

## Commands

| Command | What it does |
|---|---|
| `pocket test [FILE…] [-v] [-a] [--user END]` | build and run on rt850, check the expect lines (`-v` screen and registers, `-a` the LCD as dots, `--user` another USER area); with no FILE, `main` and every source with test lines |
| `pocket watch [FILE…]` | test again whenever a source changes |
| `pocket build [FILE] [--org ADDR]` | write `build/NAME.bin`, `.hex`, `.txt`; print the size and the `USER` command |
| `pocket run [FILE]` | open the program in g800 (a window for the user; you can't see it) |
| `pocket deploy [FILE] [--port P]` | the steps for a real machine; with `--port`, send the program over a serial cable (the user's hardware) |
| `pocket receive FILE.bas [--port P]` | the steps for sending the machine's BASIC program; with `--port`, receive it (the user's hardware) |
| `pocket ports` | list the serial ports |
| `pocket add NAME [--asm\|--forth\|--basic]` | a new source file in `src/` from the template, with test lines (not an example: `pocket examples add NAME` copies those) |
| `pocket examples list` / `add NAME…` / `add --all` | the kit's tested examples, copied into `examples/`; a name in two languages (`sieve`: `.fs` and `.bas`) copies both, unless `--forth`, `--basic` or an extension picks one |
| `pocket keys "TEXT"` | key codes for test lines |
| `pocket ref NAME\|ADDR` | a ROM routine, RAM variable or macro: its definition and its entry in the guide |
| `pocket pkforth -- ARGS` | run the pkforth compiler itself (`--run FILE` runs a program's logic on the PC) |
| `pocket setup` / `doctor` / `refresh` / `clean` | one-time setup / check everything / update `inc/`, docs and skills / remove `build/` |

FILE is a path or a name in `src/` or `examples/`. With no FILE, `build`, `run` and `deploy` use `main` in `pocket.json`. `pocket --help` lists every option.
