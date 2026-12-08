# PocketPlayground

Two projects for the Sharp PC-G850V / PC-G850VS pocket computer:

- `Sharp-PC-G850VS/`: the developer kit (guide, include files, examples, the rt850 test emulator, tools). Its commands run from that folder.
- `pkforth/`: the Forth-to-Z80 compiler. Its commands run from this folder.

Before writing, testing or deploying code for the machine, follow the kit's instructions for AI agents, imported here. Their paths are relative to `Sharp-PC-G850VS/`:

@Sharp-PC-G850VS/AGENTS.md

Before reporting a change as done, run `python3 check.py` from this folder: it runs the pkforth checks and the kit's checks (`--quick` for a shorter run).
