# 2. Command line

```
pkforth [options] prog.fs [-o out.asm]
```

Options and the file name can come in any order. With no file, or with an option it does not know, `pkforth` prints its list of options and stops. That list is the table below.

| Option | Meaning |
|---|---|
| `-o FILE` | Output file. The default is the source's name with `.asm` instead of its extension, in the same folder: `pkforth src/prog.fs` writes `src/prog.asm`. |
| `--entry WORD` | The word to run. The default is `MAIN`; without a `MAIN`, the last colon definition of the program (not of the prelude). The entry word must be a colon definition. |
| `--target NAME` | The machine to compile for (see [4.8](04-runtime-model.md#48-platforms)). `g850` (the default) is the PC-G850V and PC-G850VS; `z80` is a plain Z80 with a console on I/O port 1, the machine of pkforth's own tests. Upper or lower case. `--target help` lists the targets. |
| `--org ADDR` | Load address. The default is the target's, `0100h` for both `g850` and `z80`. |
| `--dstack N` | Bytes reserved for the data stack. The default is 256. |
| `--rstack N` | Bytes for the memory return stack, used only by recursive words and CATCH. The default is 128. |
| `--bstack N` | Numbers on the B-stack of BASIC's numbers, 8 bytes each ([5.1.10](05.1-g850-words.md#5110-basics-numbers), `--target g850`). The default is 16 (128 bytes). Only a program that uses BASIC's numbers has a B-stack. |
| `--no-break` | Leave out the BREAK-key checks (see [4.7](04-runtime-model.md#47-break)). `--target z80` never has them. |
| `--size` | Smaller code, slightly slower: a `jp` becomes `jr` where its target is certainly in reach ([7.1.10](07.1-z80-optimisations.md#7110-assembly-peephole)), the floating-point words `F+` `F-` `F*` `F/` and the conversions are calls to shared routines instead of inline code ([7.1.8](07.1-z80-optimisations.md#718-floating-point)), and a loop over a table of cells with a variable count is not compiled twice ([7.1.6](07.1-z80-optimisations.md#716-loops-and-the-return-stack)). The effect on the benchmarks is in [7.2](07.2-g850-performance.md). |
| `--comments MODE` | How much Forth source goes into the asm as comments: `none`, `lines` (the default: each source line once) or `code` (also the exact Forth words above each piece of code they generate). See [8.1](08-reading-the-output.md#81-source-comments). |
| `--no-opt` | Turn off the IR optimiser: no inlining, folding or IR peepholes. The back end still uses its virtual stack. |
| `-I DIR` | Add a folder to the `INCLUDE` search path. May be repeated. |
| `--dump-ir` | Print the IR of every compiled word on stderr: after the optimiser, or before it with `--no-opt`. |
| `--run` | Do not generate code. Instead, run the entry word in the compiler's own evaluator and print its output on stdout. Useful for checking a program on the PC. Machine words ([4.8](04-runtime-model.md#machine-words)) cannot run there. |
| `--dump ADDR LEN` | With `--run`: afterwards, print LEN bytes of the simulated memory from ADDR, in hex, on one line. Without `--run` it does nothing. |
| `--version` | Print the version of pkforth (`pkforth 0.8.0`) and stop. The version is also in the first line of every generated file. |

**Numbers** (ADDR, N, LEN) are decimal, or hexadecimal written `0x7B00`, `7B00h` or `$7B00`. A hexadecimal number without one of these marks is read as decimal, as far as it goes: `--dump 7B00 8` reads from address 7.

**`INCLUDE name`** looks for the file in this order:
1. `name` as given, relative to the current folder;
2. each `-I` folder, in the order given;
3. the folder of the main source file.

**Output from code that runs at compile time** (`.`, `EMIT` or `.(` outside definitions) goes to stderr. With `--run`, the entry word's output goes to stdout, followed by a new line.

**Errors** are reported on stderr as `file:line:col: error: ...`. The compiler stops after 20 errors. The exit status is:

| Status | When |
|---|---|
| 0 | the file was written (or, with `--run`, the entry word ran) |
| 1 | a compile error, a source file that cannot be read, or an uncaught THROW during `--run` |
| 2 | a usage error: no source file, an unknown option or `--comments` mode, an unknown target |

For example, with `prog.fs` holding `: MAIN 6 7 * . ;`, from the repository root:

```sh
pkforth/pkforth --run prog.fs                          # prints 42
pkforth/pkforth --target z80 prog.fs                   # writes prog.asm
pkforth/pkforth --size --comments code prog.fs -o small.asm
```
