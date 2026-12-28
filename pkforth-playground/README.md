# pkforth playground

pkforth in the browser: write a Forth program, see its assembly, run it on a simulator. It is a static page: the compiler and the simulators are pkforth's own C sources, compiled to WebAssembly.

It is being built in steps ([PLAN.md](PLAN.md)). Today it is a bare page, for the seven plain targets.

```sh
npm ci
npm run wasm       # public/wasm/: needs Python 3, a C compiler and Emscripten (on the PATH, or in $EMSDK)
npm run dev        # the page, on http://localhost:5173/pocketkit/playground/
npm run build      # dist/
npm test           # the engine in Node against the native tools, then the built page in Chrome
```

| Folder | Holds |
|---|---|
| `src/engine/` | the compiler, the simulators, their two workers, and the rules of a compile and a run |
| `src/main.ts`, `index.html` | the page |
| `scripts/wasm.py` | the WebAssembly build |
| `tests/engine/`, `tests/browser/` | the tests |
