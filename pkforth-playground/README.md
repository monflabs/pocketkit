# pkforth playground

pkforth in the browser: write a Forth program, see its assembly, run it on a simulator. It is a static page: the compiler and the simulators are pkforth's own C sources, compiled to WebAssembly.

It is published at https://monflabs.github.io/pocketkit/playground/, next to the documentation, by [`docs.yml`](../.github/workflows/docs.yml). [PLAN.md](PLAN.md) says how it was designed.

```sh
npm ci
npm run wasm       # public/wasm/: needs Python 3, a C compiler and Emscripten (on the PATH, or in $EMSDK)
npm run dev        # the page, on http://localhost:5173/pocketkit/playground/
npm run build      # dist/
npm run site       # _site/: the documentation with the built page in it, as it is published
npm run test:site  # the browser tests on that site
npm test           # the parts and the engine in Node against the native tools, then the built page in three browsers
```

The browser tests use the installed Chrome, and Playwright's own Firefox and WebKit (Safari's engine): `npx playwright install firefox webkit` downloads them once, and `npx playwright test --project chrome` does without them.

| Folder | Holds |
|---|---|
| `src/engine/` | the compiler, the simulators, their two workers, and the rules of a compile and a run |
| `src/app/` | the page: its layout, and `session.ts`, which holds the open snippet, the settings and what a compile and a run change |
| `src/components/` | its parts; `ui/` is shadcn/ui's code |
| `src/lang/` | the colours of Forth and of the eight assembler syntaxes |
| `snippets/` | the library: a folder `NN - Name` for each snippet, with `main.fs`, and optionally `README.md`, other `.fs` files, `snippet.json` (`scripts/manifest.mjs` describes it) and `_expect.txt`, the output that the tests want |
| `scripts/wasm.py` | the WebAssembly build |
| `scripts/licenses.mjs`, `licenses/` | the licences of what is shipped, for the About box |
| `scripts/site.mjs` | the whole site |
| `scripts/manifest.mjs` | the list of the snippets and their copy in `public/`, made by `npm run dev` and `npm run build` |
| `tests/unit/`, `tests/engine/`, `tests/browser/` | the tests |
