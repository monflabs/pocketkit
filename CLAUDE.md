# PocketPlayground

Three projects for the Sharp PC-G850V / PC-G850VS pocket computer:

- `Sharp-PC-G850VS/`: the developer kit (guide, include files, examples, the rt850 test emulator, tools). Its commands run from that folder.
- `pkforth/`: the Forth-to-Z80 compiler. Its commands run from this folder.
- `pocketkit/`: the `pocket` Node.js command, which packages the kit and pkforth for users' own projects (see `pocketkit/README.md`). Its resources are copied from the kit by `npm run sync`: edit the kit, never `pocketkit/resources/`. Its project templates (`pocketkit/templates/g850/`) hold their own AGENTS.md and skills, written for the `pocket` commands: when a kit skill changes, update them too. Test it with `npm test` in `pocketkit/`.

Before writing, testing or deploying code for the machine, follow the kit's instructions for AI agents, imported here. Their paths are relative to `Sharp-PC-G850VS/`:

@Sharp-PC-G850VS/AGENTS.md

Before reporting a change as done, run `python3 check.py` from this folder: it runs the pkforth checks and the kit's checks (`--quick` for a shorter run).
