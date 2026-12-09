# Forth 2012 test suite (the files pkforth runs)

Six files of the Forth 2012 test suite, unchanged, used by `pkforth/tests/suite.py` and by `Sharp-PC-G850VS/forth/` (in pkforth and in Forth850):

| File | Word set |
|---|---|
| `core.fr` | Core |
| `coreplustest.fth` | further Core tests |
| `coreexttest.fth` | Core extensions |
| `doubletest.fth` | Double-number |
| `exceptiontest.fth` | Exception (CATCH/THROW) |
| `stringtest.fth` | String |

- **Source:** <https://github.com/gerryjackson/forth2012-test-suite>, folder `src/`, commit `4c87e5659c5b79bd7a6664daa56603df080c6f9b`. The suite was started and maintained by Gerry Jackson and is now maintained by the Forth 200x committee.
- **The suite's other files** are not copied, because pkforth does not run them: `prelimtest.fth` is built on the text interpreter (`>IN`, `SOURCE`), and the other word sets (block, file, locals, memory, search order, facility, tools, floating point) are not in Forth850. pkforth uses its own harness, `../../suite/tester.fs`, in place of the suite's `tester.fr`.
- **Licence:** each file keeps its own notice.
  - `core.fr` is John Hayes' original: "(C) 1995 Johns Hopkins University / Applied Physics Laboratory. May be distributed freely as long as this copyright notice remains."
  - The other files are by Gerry Jackson and others: "in the public domain - it can be distributed and/or modified in any way but please retain this notice."

To update, copy the same files from a newer checkout and change the commit above. Then run `make check`: the result tables in `docs/pkforth/13-testing-the-compiler.md` and `Sharp-PC-G850VS/forth/README.md` may change.
