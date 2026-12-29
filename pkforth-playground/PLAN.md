# Plan: the pkforth playground

Status, 2026-12-29: the six milestones are done; the 6809 joined the seven first targets on 2026-12-29. The first publication happens when `pkforth-v2` is merged into `main`. Figures marked *(estimate)* are not measured.

Measured on an Apple silicon Mac in Chrome: pkforth is 380 KB compressed, the 68000's simulator 53 KB and the others 11 to 14 KB each; a small program compiles in about 5 ms (20 ms the first time). Running the Queens benchmark, the simulators do from 340 million (68000) to 1,900 million (Z80) cycles a second, about the speed of the native ones. The page itself is 315 KB of JavaScript and 8 KB of CSS, compressed.

## 1. Summary

- A React page, built by Vite and published at `/pocketkit/playground/`, next to the docs. The site serves static files; everything runs in the browser.
- pkforth and the eight simulators are compiled to WebAssembly from the same C sources as the native tools.
- Two web workers: one compiles, one runs. Each compile and each run gets a fresh WebAssembly instance, so nothing is left over from the one before.
- The simulators get a small interface that runs a slice of cycles and says why it stopped. This gives live output, input and Stop, with no threads and no special HTTP headers.
- `--playground`, a new compiler option, adds `KEY`, `KEY?` and `ACCEPT` to the plain targets. Without it, pkforth generates exactly the code it does today.
- The first milestone is one program with a `KEY`, on the Z80, from end to end in a browser. It proves the riskiest parts first.

## 2. Architecture

```
page (React)
  |-- compile worker: pkforth.wasm       sources + target + options -> assembly, binary, errors
  '-- run worker:     <cpu>sim.wasm      binary -> output, state, cycles;  <- keys
```

### Messages

| To the compile worker | From it |
|---|---|
| `compile {id, target, options, files}` | `compiled {id, ok, asm, bin, messages, ms}` |

| To the run worker | From it |
|---|---|
| `run {id, target, bin}` | `output {id, bytes}` |
| `keys {id, bytes}` | `waiting {id, cycles}` |
| `stop {id}` | `progress {id, cycles}` |
| `ack {id}`: an output was taken, so that endless output cannot flood the page | `ended {id, how, message, cycles, ms}` |

Every message has the `id` of its compile or run. The page ignores any `id` that is not the current one: that is how a replaced run stays silent, as in GaltaJS's `ExecutionController`.

### A compile

`idle -> scheduled (500 ms after an edit; at once for a target or an option) -> compiling -> ok | failed`

- Two steps, each in its own instance: `main.fs` to `main.asm`, then `main.asm` to `main.bin` (pkforth can already assemble a file). The page gets both, and the program's size, from the same assembly.
- A newer compile replaces one in progress by terminating the worker. So does Stop: a program can loop at compile time.
- When it fails, the Assembly tab shows the errors in place of the assembly; a click on one goes to its place. Once the program compiles again, the assembly is back where it was scrolled.

### A run

`starting -> running <-> waiting for input -> returned | stopped | error`

- The worker runs slices of about 10 ms, adjusting the number of cycles to the speed it measures. Between slices it handles messages and sends output. It yields with a `MessageChannel`, because browsers slow down repeated `setTimeout`.
- **No cycle limit.** Stop takes effect at the next slice. If the worker has not answered after 500 ms, the page terminates it.
- The worker sends output at most once per slice. The console keeps the last 200,000 characters.
- When a run starts by itself, the focus stays in the editor. The console takes the keys when it is clicked, or after Execute.

## 3. C interfaces

### 3.1 The compiler

No new interface: the page calls pkforth's `main()` with arguments, on files in memory, and reads the output files and `stderr`. The errors already have the form `file:line:col: error: message`. The changes:

- `--playground` (3.3).
- In the WebAssembly build only, `INCLUDE` of a URL is an error: `reading a URL is not possible in the playground`. The code that starts `curl` is left out.
- Build flags: `setjmp`/`longjmp` support, in JavaScript (Emscripten's other way uses exception instructions that browsers are replacing), a stack larger than Emscripten's default, and growing memory with a limit of 256 MB, so an endless compile cannot take all the computer's memory.

### 3.2 The simulators

`tools/simapi.h`, implemented by each of the eight simulators:

```c
enum { SIM_SLICE, SIM_INPUT, SIM_OUTPUT, SIM_RETURNED, SIM_ERROR };

int         sim_load(const unsigned char *program, int size);  /* at the target's address; 0 if it fits */
int         sim_run(double cycles);      /* run about that many, and say why it stopped */
int         sim_key(int byte);        /* add a byte to the input; 0 if it is full */
int         sim_output_size(void);    /* bytes printed since the last sim_output */
const unsigned char *sim_output(void);  /* these bytes */
double      sim_cycles(void);         /* since the start */
const char *sim_message(void);        /* for SIM_ERROR: "illegal opcode 02h at 0812h" */
```

- `SIM_OUTPUT` means that the output buffer (64 KB) is full: empty it and go on. A program that prints without end is therefore safe.
- Each simulator's `main()` is split into load, run and report. The command keeps its options, messages, exit status and cycle counts; it runs with its `--max` as before. `SIM_LIBRARY` leaves out `main()` for the WebAssembly build.
- **Why not Asyncify:** it would let the present loop pause in the middle of a call, but it makes the code larger and slower, and it still needs slices for Stop.

### 3.3 `--playground` in pkforth

- **What it adds:** `KEY`, `KEY?`, `GETKEY`, `INKEY`, `KEY-CLEAR` and `ACCEPT`, on the eight plain targets.
- **How:** two new embedded folders, used only with the option:
  - `rt/<cpu>/playground/keys.asm`, one per processor: `rt_keyq`, `rt_getkey`, `rt_inkey`, `rt_keyclear`;
  - `lib/playground/prelude.fs`: `KEY` and `ACCEPT`, the same Forth as DOS's.
- **On a machine** (`g850`, `dos`...): an error, `--playground is for the plain targets`. Those that have a keyboard have these words already.
- **Without the option:** `KEY` stays an error. The message gets one more hint, `or with --playground`, on the plain targets only.
- **The words:** `KEY` and `GETKEY` wait and give a byte, without echo. `INKEY` gives 0 if no key has been typed. `ACCEPT` echoes, erases with Backspace (8) and ends with Return (13). Arrows and function keys are not sent.

### 3.4 The console protocol

The data register is today's, unchanged. Two registers are new, and exist only when the simulator is given `--keys TEXT` (the native command) or built for the page. Without them, every existing program and test sees the machine it sees now.

| Target | Data (exists) | Status | Wait |
|---|---|---|---|
| `z80`, `ez80`, `8086` | port 1 | port 2 | port 3 |
| `m68k` | FFFF01h | FFFF03h | FFFF05h |
| `lh5801` (ME1) | F001h | F002h | F003h |
| `6809` | FF00h | FF01h | FF02h |
| `6502`, `hd61700` | FFF0h | FFF1h | FFF2h |

- **Status** reads 1 if a byte is ready, else 0.
- **Wait** reads the same, but if no byte is ready the simulator also stops after that instruction, with `SIM_INPUT`.

So `KEY` is a loop: read Wait until it is not 0, then read Data. When the page sends a key, the run goes on and the loop finds it. No instruction has to be undone or restarted, which would need a different trick in each processor core.

In the native command, waiting with no text left ends the run with `waiting for input at XXXXh` and exit status 1. A test can therefore never hang.

### 3.5 Reading a number

pkforth has what is needed: `ACCEPT`, then `>NUMBER` or `>FLOAT`. A snippet defines `INPUT# ( -- n flag )` in a few lines, with the minus sign. I compiled and ran its conversion part on all seven simulators, and it gives the right results. No new word in pkforth.

## 4. Files

### New: `pkforth-playground/`

```
package.json, vite.config.ts, tsconfig.json, index.html, README.md
scripts/wasm.py          builds the WebAssembly files into public/wasm/
scripts/manifest.mjs     builds public/snippets.json
snippets/                the library (section 5)
src/app/                 layout, toolbar, settings, URL
src/components/          SnippetTree, Editor, Console, Assembly, Readme, ui/ (shadcn)
src/engine/              compile.worker.ts, run.worker.ts, controller.ts, messages.ts
src/lang/                forth.ts, asm.ts (one tokenizer, a table per processor)
tests/                   unit/, engine/ (snippets, native against WebAssembly), browser/
```

Not committed: `node_modules/`, `dist/` and `public/` (the WebAssembly files, `snippets.json` and the copy of `snippets/` that is served).

### A snippet

A folder `NN - Name` with `main.fs`, and optionally `README.md`, other `.fs` files and `snippet.json`. A name that starts with `_` or `.` is hidden, as in GaltaJS.

```json
{ "name": "Which key?", "targets": ["z80"], "options": ["--float", "f64"], "testKeys": "Bob\r" }
```

`name` is for the names that Windows does not take for a folder. `_expect.txt` holds the output that the tests want, and `_expect.TARGET.txt` that of a target whose output differs.

### The manifest

```json
{ "version": 1, "nodes": [
  { "name": "Input", "url": "input", "path": "05 - Input", "readme": true, "children": [
    { "name": "Hello, you", "url": "hello-you", "path": "05 - Input/01 - Hello, you",
      "files": ["main.fs"], "readme": true, "targets": ["z80", "ez80"] } ] } ] }
```

The page's address is `?snippet=hello-you&target=6502`. The script refuses two snippets with the same `url`. The page reads a snippet's files at `snippets/URL/`, so that no address holds the spaces and commas of the folders' names.

### Existing files that change

| File | Change |
|---|---|
| `pkforth/src/main.c`, `platform.c/.h`, `gen/runtime.c`, `front/compile.c` | `--playground`: its modules, its prelude, the messages |
| `pkforth/src/front/source.c` | no `curl` in the WebAssembly build |
| `pkforth/build.py`, `Makefile` | embed the two new folders |
| `pkforth/tools/*sim.c`, `lh5801sim.cpp`, new `simapi.h` | the sliced interface, `--keys` |
| `pkforth/tests/`, `check.py` | the tests of section 7 |
| `docs/pkforth/` 02, 05, 07, 08, 08b, 08c, 08e, 08g, 08i, 08k, 08n | the option, the words, the registers, `--keys` |
| `docs/_sidebar.md`, `docs/README.md` | a link to the playground |
| `.github/workflows/docs.yml`, `.gitignore`, `AGENTS.md` | the build (section 6), and the new folder |

## 5. Snippets

25 to start with. All run on the eight targets unless the last column says otherwise.

| Folder | Snippets | Targets |
|---|---|---|
| 01 - Hello, world | (a snippet itself) | |
| 02 - Basics | The stack; Arithmetic; Words; Conditions; Loops; Recursion | |
| 03 - Data | Variables and arrays; Strings; `CREATE DOES>`; Double numbers | |
| 04 - Beyond the basics | Floats; `CATCH` and `THROW`; `INCLUDE` (three files); One source, several processors (`[IF]`) | |
| 05 - Input | Hello, you (`ACCEPT`); Guess the number (`INPUT#`); Which key? (`KEY`); Press a key to stop (`KEY?`) | |
| 06 - Assembler | A `CODE` word for the Z80; the same word for each processor, with `[IF]` | the first: `z80` |
| 07 - Benchmarks | Fibonacci; Sieve; Bubble sort; Queens | |

Fibonacci, Sieve and Bubble sort come from `pkforth/tests/bench/`; Queens is new, and counts the 92 solutions. The other snippets are new and short, written from the examples in `docs/pkforth/05-words.md`. The kit's applications in `Sharp-PC-G850VS/examples/forth/` are not used as they are: none of them builds on a plain target today, because they need that machine's screen or keyboard words.

**A snippet for some targets only:** the others are greyed in the Target menu, with the reason. If the current target is one of them, the snippet opens on its first target with a short notice, and the visitor's own choice comes back at the next snippet.

## 6. The page, its build and its publication

### Libraries

Versions and licences were read from npm today. Download sizes are estimates, compressed, to be measured in milestone 3.

| Need | Choice | Licence | Size | Why |
|---|---|---|---|---|
| UI | React 19, TypeScript 7 | MIT, Apache-2.0 | 60 KB | asked for |
| Bundler | Vite 8 | MIT | - | handles workers and WebAssembly files; output is plain static files |
| Style | Tailwind CSS 4, shadcn/ui on Radix | MIT | 40 KB | asked for; shadcn's code is copied into the project |
| Editor | CodeMirror 6 | MIT | 130 KB | see below |
| Markdown | react-markdown | MIT | 35 KB | does not render raw HTML, so there is nothing to sanitise; `marked` would need DOMPurify too |
| Dividers | react-resizable-panels | MIT | 10 KB | the one shadcn uses |
| Icons | lucide-react | ISC | a few KB | the one shadcn uses |
| Tests | Vitest, Playwright | MIT, Apache-2.0 | - | not shipped |

**CodeMirror rather than Monaco:** Monaco is many times larger, works poorly on phones, and its strengths (IntelliSense, a diff view) have no use here. Neither knows Forth or our assembler syntaxes, so both need our own colouring.

The snippet tree and the console are small components of our own. A terminal library such as xterm.js would be more than pkforth's console needs: text, a new line, Backspace and a cleared page.

### Toolbar options

- **Shown:** Execute, Stop, Auto Execute, Target; Clear, Word Wrap, Preserve Console, Documentation; the theme.
- **In an Options menu:** Optimise for speed / for size (`--size`) / not at all (`--no-opt`); Forth source in the assembly (`--comments`); Floats (`--float`, without `bcd`).
- The settings, the dividers, the last snippet and the scratchpad are kept in the browser's local storage.

### Commands

```sh
cd pkforth-playground
npm ci
npm run wasm       # needs Emscripten and a C compiler
npm run dev        # the page, reloaded at each change
npm run build      # dist/
npm test           # everything in section 7
```

`scripts/wasm.py` uses `pkforth/build.py` for the generated sources, then runs `emcc` for the compiler and each simulator. It rebuilds only what changed.

### GitHub Pages

`docs.yml` becomes the workflow of the whole site:

1. Check the docs, as now.
2. Install Emscripten at a fixed version, from its own repository, and cache it.
3. Build the WebAssembly files and the page, and run its tests.
4. Make `_site/` from `docs/`, plus `dist/` as `_site/playground/`, and publish that.

- Every address of the docs stays the same, since `docs/` is still the root.
- It also runs when `pkforth/` or `pkforth-playground/` changes.
- **A failure in the playground stops the whole publication**, and the site stays as it was. Publishing the docs without the playground would remove the playground from the site.
- **Before the merge:** on `pkforth-v2`, the workflow builds and tests but does not publish, and keeps `_site/` as a file to download. The first publication happens when `pkforth-v2` is merged into `main`, which also publishes all the documentation of version 2.

### Licences shown on the page

An "About" dialog lists pkforth (MIT, with parts of Forth850, BSD-3-Clause), Musashi (MIT) and MAME's LH5801 core (BSD-3-Clause, by Peter Trauner), and links to the full texts, in two files made by the build: the programs, with SoftFloat, Emscripten, its C library and the styles; and the npm packages.

## 7. Tests

| What | How |
|---|---|
| No regression | `python3 check.py`; and the assembly of every test and benchmark without `--playground` is identical, byte for byte, before and after |
| The simulators' refactoring | the existing tests, and the same cycles whether a program runs in one slice or in slices of 1, 100 and 10,000 cycles |
| `--playground` | new `tests/playground_keys.py` on the eight targets with `--keys`: each word, Backspace, a full buffer, no input left |
| Native against WebAssembly | every snippet, on every target it supports: same assembly, output, cycles and size. The input is given before the start, so that the cycles can be compared |
| Runs | input while running, Stop, an endless loop, an endless compile, endless output, a run replaced by another |
| The page | Playwright, in Chromium, Firefox and WebKit: open, edit, compile error on its line, change target, type a key, Stop, scratchpad kept, warning before losing an edit, shared address, narrow screen |

The engine tests run in Node, with no browser. The browser tests run against the built page under `/pocketkit/playground/`, to catch wrong paths.

## 8. Milestones

Each one ends with a commit and with something to look at.

| # | Content | Done when |
|---|---|---|
| 1 | **End to end on the Z80.** Emscripten; pkforth in WebAssembly; `z80sim` in slices; `--playground` for the Z80; a bare page with a text box | in a browser, a program asks for a key and prints it; Stop ends an endless loop; download size, compile time and speed are measured |
| 2 | **All the targets.** The other simulators and `keys.asm`; `--keys`; tests; docs of pkforth | `check.py` passes, and the comparison of the assembly shows no change |
| 3 | **The page.** Layout, toolbar, tree, editor with colouring, errors on their lines, assembly tab, console, scratchpad, themes | the behaviour of the specification, with three snippets |
| 4 | **The snippets**, their READMEs, the manifest | every snippet passes on every target it supports, native and WebAssembly |
| 5 | **Quality.** Browser tests, narrow screen, keyboard use, licences | `npm test` passes in the three browsers |
| 6 | **Publication.** The workflow, the links from the docs | the workflow on `pkforth-v2` produces a site that works when it is served locally |

Milestone 1 changes the least code that can prove the approach. If it fails, the rest of the plan changes before any interface is built.

## 9. Risks

| Risk | Found out in | Fallback |
|---|---|---|
| **pkforth is slow or large in WebAssembly.** The native program is 1.4 MB, 450 KB compressed, most of it embedded text; I expect 300 to 500 KB compressed *(estimate)*. It compiles a small program in a few ms natively | 1 | load it in the background; embed only the seven processors' files |
| **The simulators are slow.** `bubble` takes about 10 ms or less on each native simulator; even ten times slower would be fine | 1, 2 | longer slices, more optimisation in the build |
| **Memory.** `ez80` and `m68k` need 16 MB each, and a run gets a new instance | 2 | clear and use the same instance again |
| **The refactoring changes a cycle count** | 2 | the tests by slices, simulator by simulator, with a commit for each |
| **Musashi runs whole blocks of cycles**, and must stop at a read of the Wait register | 2 | `m68k_end_timeslice()` ends a block early, and `m68ksim` uses it already when a program returns |
| **A browser stops a page in the background**, so a long run pauses | 3 | say so in the status line; nothing is lost |
| **Emscripten changes** | 6 | its version is fixed |
| **The site breaks when it is published** | 6 | the same `_site/` is tested before; the previous version stays if the build fails |

## 10. Decisions for you

1. **Installing Emscripten on this Mac.** Milestone 1 needs it. I recommend its own SDK, in a folder outside the repository, at the version CI will use; Homebrew would change the version by itself. May I install it?
2. **Sharing the scratchpad.** An address can name a snippet, but not carry the visitor's own code. I recommend leaving this for later: it is easy to add, and nothing depends on it.
3. **A failure in the playground blocks the docs too.** I recommend it, for the reason in section 6. The alternative is a second repository or branch for the playground, with its own address.
4. **The name of the simulators' option.** I propose `--keys TEXT`, for input that a program can wait for, beside `--in TEXT`, which keeps its present behaviour.
