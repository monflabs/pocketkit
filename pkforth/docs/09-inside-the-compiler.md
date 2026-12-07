# 9. Inside the compiler

```
source ──► front end ──► IR ──► analyser / optimiser ──► back end ──► .asm
           lexer           per-word     reachability            virtual stack
           dictionary      op list      recursion (Tarjan)      instruction selection
           control flow                 inlining, folding       word classes
           evaluator                    peepholes, dead code    asm peephole, runtime linking
```

- **Front end** (`src/front/`):
  - The lexer handles source files, `INCLUDE` and Forth850 number syntax.
  - The compiler handles the dictionary, compile state, the control-flow stack, defining words, `>R` slot assignment and loop numbering.
  - The evaluator runs IR on the host, with a simulated 64 KB memory. Addresses in it carry symbols, so data can be relocated.
  - Every word, built-in or user-defined, compiles to the same IR.
- **IR** (`src/ir/`):
  - A list of operations per word: `LIT` `PRIM` `CALL` `LABEL` `BRANCH` `0BRANCH` `DO` `LOOP` `+LOOP` `LEAVE` `UNLOOP` `I/J/K` `>R` `R>` `R@` `SLIT` `EXIT` `BREAK` and others.
  - The primitives are defined once, in the X-macro table `prims.h`, with their stack effects. The front end, the evaluator and the back end all use this table.
- **Analyser** (`src/analyze/`):
  - Reachability, data areas and recursion detection (Tarjan's algorithm, with indirect edges for EXECUTE, CATCH and DEFER).
  - The optimiser of [7.3](07-optimisations.md#73-ir-optimisations-target-independent).
  - It runs as: analyse → optimise → analyse again on the optimised IR.
- **Back end** (`src/z80/z80_gen.c`, behind the `Target` interface in `src/target.h`):
  - A new processor needs a new back end and runtime folder. The front end and analyser stay the same.
- **Platform** (`src/platform.c`, `src/platform.h`):
  - The machine a Z80 program runs on: start-up and exit code, the BREAK test, `PAD` and `TIB`, the include file, and the machine's runtime modules in `rt/<name>/` ([4.8](04-runtime-model.md#48-platforms)). A new Z80 machine needs only a new entry and its modules.
