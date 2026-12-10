# Instructions for AI agents: the PC-G850VS kit

This folder is a developer kit for the Sharp PC-G850V / PC-G850VS pocket computer (Z80 at 8 MHz, 32 KB RAM, a 144 × 48 LCD). Before writing code for the machine, read the skill that matches the task and follow it:

| Task | Skill |
|---|---|
| Z80 assembly: machine code that calls the ROM's routines | [`skills/g850-assembly/SKILL.md`](skills/g850-assembly/SKILL.md) |
| Forth, compiled with pkforth (`../pkforth/`) | [`skills/g850-pkforth/SKILL.md`](skills/g850-pkforth/SKILL.md) |

Each skill covers the whole path: set up, write, test on the real ROM, run in the g800 emulator, and deploy to a machine. It lists the facts about the machine that matter and the mistakes to avoid.

## Rules that apply to both

- **Where to run.** Run the kit's commands from this folder (`Sharp-PC-G850VS/`).
- **Test before reporting.** A program is tested when `python3 tools/g850test.py FILE` prints `ok` on rt850, the emulator that runs the real ROM image. Write the test into the source as expect lines that check what the program is for.
- **Untested is untested.** Report as untested anything rt850 cannot show: g800's window, real hardware, the serial port, the printer.
- **Never guess.** Don't guess ROM addresses, key codes or word names:
  - addresses: `inc/g850.inc` and `../docs/g850/` (the macros of `inc/g850mac.inc`: `../docs/g850/macros.md`);
  - key codes: `python3 research/tools/keys.py "TEXT"`;
  - pkforth's words: `../docs/pkforth/05-words.md`, and the machine's own in `../docs/pkforth/platforms/g850-words.md`.
- **The ROM image** is Sharp's firmware; never commit it. `roms/fetch.py` (and `check.py`) downloads it after asking whether the user owns a PC-G850V or PC-G850VS: that answer is the user's. Ask them; never answer it or pass `--own-machine` for them.
- **What not to edit.** Generated files say so in their first line (`../docs/g850/00-introduction.md`, `../docs/g850/B-iocs-reference.md`, `examples/asm/README.md`): change `research/tools/mkguide.py` or its sources instead.
- **The checks:**
  - `python3 check.py --quick` (the assembly examples, pkforth's test files and the Forth applications, on rt850);
  - `python3 check.py` (everything);
  - from the repository root, `python3 check.py` covers pkforth too.

## The tools

| Command | Does |
|---|---|
| `python3 tools/g850test.py FILE.asm\|FILE.fs... [-v] [-a] [--user END]` | build, run on rt850, check the expect lines; `-v` screen, `-a` LCD dots, `--user` a larger USER area for Forth (default 3FFF) |
| `python3 tools/g850build.py FILE.asm [--org ADDR]` or `FILE.fs [PKFORTH-OPTIONS]` | `build/NAME.bin`, `.hex`, `.txt` for a machine, and the `USER` area it needs |
| `python3 tools/play.py [NAME\|FILE] [--list] [--g800 PATH] [--no-run]` | open a program in the g800 emulator for a person to use; `--no-run` only prepares `build/play/` |
| `python3 tools/sendhex.py PORT build/NAME.hex [--baud N] [--noflow]` | send a program to a real machine over a serial cable (macOS, Linux) |
| `python3 tools/runex.py [PREFIX...] [-v]` / `python3 forth/examples.py [NAME] [-v]` | the kit's own examples |
| `tools/rt850/rt850 roms` | the emulator's command line (commands in `tools/rt850/README.md`) |
| `python3 research/tools/keys.py "TEXT"` | the key codes that type TEXT (add `28` for RETURN) |

Outside this repository, in a project made with `pocket new` (`../pocketkit/`), the same tools are `pocket test`, `pocket build`, `pocket run`, `pocket deploy` and `pocket keys`; that project's own AGENTS.md describes them.
