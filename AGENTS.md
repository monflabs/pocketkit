# Instructions for AI agents: the pocketkit repository

The documentation and the projects for the Sharp PC-G850V / PC-G850VS pocket computer:

- `docs/`: the documentation, published as it is on GitHub Pages with docsify (https://monflabs.github.io/pocketkit/): the introduction, `cli/` (the `pocket` command), `g850/` (the kit's ROM developer guide), `pkforth/` (pkforth's guide), `platforms/` (a page for each machine: memory, ROM routines, sources, emulators) and `processors/` (a page for each processor).
  - `platforms/` and `processors/` are under this repository's MIT licence: state facts from other sites in your own words, link to them, and name their licence. Copy no text or code from a source whose licence does not allow it.
  - Pages serves `docs/` only: link to the repository's other files by their GitHub URL.
  - A new page needs a line in `docs/_sidebar.md`; `python3 docs/check.py` checks the sidebar and every link.
  - Generated files say so in their first line (`g850/00-introduction.md`, `g850/B-iocs-reference.md`, made by the kit's `research/tools/mkguide.py`): change the generator or its sources instead.
- `Sharp-PC-G850VS/`: the developer kit (include files, examples, the rt850 test emulator, tools; its guide is in `docs/g850/`). Its commands run from that folder.
- `pkforth/`: the Forth-to-Z80 compiler (its guide is in `docs/pkforth/`). Its commands run from this folder.
- `pocketkit/`: the `pocket` Node.js command, which packages the kit and pkforth for users' own projects (user documentation in `docs/cli/`, development and release notes in `pocketkit/AGENTS.md`).
  - Its resources are copied from the kit and `docs/` by `npm run sync`: edit those, never `pocketkit/resources/`.
  - Its project templates (`pocketkit/templates/g850/`) hold their own AGENTS.md and skills, written for the `pocket` commands: when a kit skill changes, update them too.
  - Test it with `npm test` in `pocketkit/`.

- `pkforth-playground/`: pkforth and its simulators in the browser, a static page published next to the docs (its README has the commands, `PLAN.md` the plan and what is done).
  - The WebAssembly files and the built page are never committed: `npm run wasm` and `npm run build` make them.
  - `.github/workflows/docs.yml` builds, tests and publishes it with `docs/`, as one site (`npm run site` makes the same one): from `main` only; on `pkforth-v2` it does not publish.
  - `pkforth/tools/simapi.h` is what the page calls in a simulator: run the playground's `npm test` after a change to a simulator, `simapi.h` or `--playground`.

Before writing, testing or deploying code for the machine, read and follow the kit's instructions for AI agents, [`Sharp-PC-G850VS/AGENTS.md`](Sharp-PC-G850VS/AGENTS.md). Its paths are relative to `Sharp-PC-G850VS/`.

Before reporting a change as done, run `python3 check.py` from this folder: it checks the docs' links, then runs the pkforth checks and the kit's checks (`--quick` for a shorter run).
