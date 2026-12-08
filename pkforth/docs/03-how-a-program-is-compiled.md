# 3. How a program is compiled

## 3.1 Compile time and run time

pkforth reads the source the way a Forth system would, from top to bottom:

- **Inside a definition** (`:` … `;`), words are compiled.
- **Outside a definition**, words are executed immediately by the compiler's evaluator.
  - The evaluator simulates a 64 KB data space.
  - This is where constants are computed, tables are built with `CREATE`, `,`, `C,` and `ALLOT`, `DOES>` words are defined, and your own `IMMEDIATE` words run.

```forth
: FILL-SQUARES 16 0 DO I I * , LOOP ;
CREATE SQUARES FILL-SQUARES          \ runs at compile time: 16 cells of data
1 2 + CONSTANT THREE                 \ computed at compile time
: MAIN SQUARES 5 CELLS + @ . ;       \ only this runs on the machine
```
Prints `25`.

After the whole source has been read, the **entry word** becomes the root of the program. Everything that can be reached from it is compiled to Z80 code:
- words that are called,
- words whose execution token is taken with `'` or `[']`,
- `CREATE`/`VARIABLE`/`VALUE` data that is referenced, including addresses stored inside other data,
- the runtime modules that this code calls.

Anything that cannot be reached is not emitted. That includes the words of the prelude and the compile-time helper words, such as `FILL-SQUARES` above.

The data space built at compile time is copied into the output as `defb` lines, with labels for every word that owns data. Pointers inside it, such as an address stored with `,` or an xt stored in a table, become symbolic references to labels, not fixed numbers, so the program can be placed at any `--org`.

## 3.2 Compile-time-only words

These words need the interpreter or the compile-time data space. They work outside definitions and inside `[ ... ]`. Using them in a word that runs on the machine is a compile error:

- `HERE` `ALLOT` `,` `C,` `ALIGN` `>BODY`, plus the defining words `:` `CREATE` `VARIABLE` `CONSTANT` `VALUE` `DEFER` `BUFFER:` when they are executed rather than compiled.
- `DOES>` and `POSTPONE`, when they appear in a word that is reachable from the entry word. Inside an `IMMEDIATE` word, or a defining word used only at compile time, they work normally.
- Interpreter words, which are rejected everywhere in compiled code:

  `EVALUATE` `INTERPRET` `REPL` `QUIT` `FIND` `FIND-WORD` `WORDS` `NUMBER` `PARSE` `PARSE-NAME` `PARSE-WORD` `WORD` `REFILL` `SOURCE` `>IN` `STATE` `FORGET` `MARKER` `ANEW` `:NONAME` `TEXT` `SKIPS` `NFA,` `CFA,` `CFA:,` `HIDE` `REVEAL` `LASTXT` `SEE` `DUMP` `?COMP` `?SYS` `FENCE` `CONTEXT` `CURRENT` `DEFINITIONS` `VOCABULARY` `FORTH` `UNUSED` `NAME>` `>NAME` `L>NAME` `NAME>STRING` `2,`

  At the moment the compile-time evaluator does not implement them either, so they cannot be used at the top level.

`HERE` can still be used to build a constant address: `[ HERE ] LITERAL`.

The error names the word and the reason. These come from three programs, `: MAIN HERE . ;`, `: MAIN S" 1" EVALUATE ;` and `: MK CREATE , DOES> @ ; : MAIN 5 MK ;`:

```
prog.fs:1:8: error: HERE is only available at compile time (outside definitions)
prog.fs:1:14: error: EVALUATE is an interpreter word: not available in compiled code
prog.fs:1:6: error: MK uses compile-time words (DOES>, POSTPONE, defining words) and cannot run on the machine
```

## 3.3 The prelude

Some Forth850 words are themselves written in Forth. They live in `lib/prelude.fs`, which is compiled before your program. Like everything else, a prelude word reaches the output only if the program uses it.
