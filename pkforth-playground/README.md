# pkforth playground

pkforth in the browser: write a Forth program, see its assembly, run it on a simulator. It is a static page: the compiler and the simulators are pkforth's own C sources, compiled to WebAssembly.

It is being built in steps ([PLAN.md](PLAN.md)). The page and its 25 snippets are there; the publication is to come.

```sh
npm ci
npm run wasm       # public/wasm/: needs Python 3, a C compiler and Emscripten (on the PATH, or in $EMSDK)
npm run dev        # the page, on http://localhost:5173/pocketkit/playground/
npm run build      # dist/
npm test           # the parts and the engine in Node against the native tools, then the built page in Chrome
```

| Folder | Holds |
|---|---|
| `src/engine/` | the compiler, the simulators, their two workers, and the rules of a compile and a run |
| `src/app/` | the page: its layout, and `session.ts`, which holds the open snippet, the settings and what a compile and a run change |
| `src/components/` | its parts; `ui/` is shadcn/ui's code |
| `src/lang/` | the colours of Forth and of the seven assembler syntaxes |
| `snippets/` | the library: a folder `NN - Name` for each snippet, with `main.fs`, and optionally `README.md`, other `.fs` files, `snippet.json` (`scripts/manifest.mjs` describes it) and `_expect.txt`, the output that the tests want |
| `scripts/wasm.py` | the WebAssembly build |
| `scripts/manifest.mjs` | the list of the snippets and their copy in `public/`, made by `npm run dev` and `npm run build` |
| `tests/unit/`, `tests/engine/`, `tests/browser/` | the tests |
