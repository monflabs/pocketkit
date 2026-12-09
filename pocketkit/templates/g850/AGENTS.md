# Instructions for AI agents: a PC-G850V(S) project

This project makes programs for the Sharp PC-G850V / PC-G850VS pocket computer (Z80 at 8 MHz, 32 KB RAM, a 144 × 48 LCD), in Z80 assembly or in Forth compiled by pkforth. The `pocket` command (the pocketkit package) builds, tests, emulates and deploys them. Before writing code, read the skill that matches the task and follow it:

| Task | Skill |
|---|---|
| Z80 assembly: machine code that calls the ROM's routines | [`.claude/skills/g850-assembly/SKILL.md`](.claude/skills/g850-assembly/SKILL.md) |
| Forth, compiled with pkforth | [`.claude/skills/g850-pkforth/SKILL.md`](.claude/skills/g850-pkforth/SKILL.md) |

## Rules

- **Where to run.** Run `pocket` commands anywhere inside the project (the folder with `pocket.json`).
- **Test before reporting.** A program is tested when `pocket test FILE` prints `ok`. It runs the program on rt850, an emulator that runs the real ROM image. Write the test into the source as expect lines that check what the program is for.
- **Untested is untested.** Report as untested anything rt850 cannot show: g800's window (`pocket run`), real hardware (`pocket deploy`), the serial port, the printer.
- **Never guess.** Don't guess ROM addresses, key codes or word names:
  - addresses: `pocket ref NAME`, `inc/g850.inc`, and the guide in `.pocket/Sharp-PC-G850VS/docs/`;
  - key codes: `pocket keys "TEXT"`;
  - pkforth's words: `.pocket/pkforth/docs/05-words.md` and `05.1-g850-words.md`.
- **Missing `.pocket/`?** It is git-ignored: `pocket refresh` restores the guide and the docs. `pocket doctor` checks the tools, the ROM image and the snapshots.

## Commands

| Command | What it does |
|---|---|
| `pocket test [FILE…] [-v] [-a]` | build and run on rt850, check the expect lines (`-v` screen and registers, `-a` the LCD as dots) |
| `pocket build [FILE]` | write `build/NAME.bin`, `.hex`, `.txt`; print the size and the `USER` command |
| `pocket run [FILE]` | open the program in g800 (a window for the user; you can't see it) |
| `pocket deploy [FILE] --port P` | send the program to a real machine over a serial cable (the user's hardware) |
| `pocket add NAME [--asm\|--forth]` | a new source file in `src/`, with test lines |
| `pocket examples list` / `add NAME` | the kit's tested examples, copied into `examples/` |
| `pocket keys "TEXT"` | key codes for test lines |
| `pocket ref NAME` | where a ROM routine or RAM variable is, and its entry in the guide |
| `pocket setup` / `doctor` / `refresh` | one-time setup / check everything / update `inc/`, docs and skills |

With no FILE, `test`, `build`, `run` and `deploy` use `main` in `pocket.json`.
